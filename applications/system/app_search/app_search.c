#include "app_search_rank.h"
#include <applications.h>
#include <furi.h>
#include <flipper_application/flipper_application.h>
#include <gui/gui.h>
#include <gui/modules/submenu.h>
#include <gui/modules/text_box.h>
#include <gui/modules/text_input.h>
#include <gui/view_dispatcher.h>
#include <loader/loader.h>
#include <momentum/recents.h>
#include <toolbox/dir_walk.h>

typedef enum {
    SearchKeyboard,
    SearchProgress,
    SearchList,
    SearchDetails,
} SearchView;

typedef struct {
    ViewDispatcher* dispatcher;
    TextInput* keyboard;
    Submenu* progress;
    Submenu* list;
    TextBox* details;
    Storage* storage;
    DirWalk* walk;
    FuriString* path;
    FuriString* name;
    char query[33];
    SearchResults results;
    struct {
        uint32_t hash;
        uint32_t score;
    } history[RECENTS_MAX];
    size_t history_count;
    unsigned scanned;
    SearchView view;
} AppSearch;

// A hash is sufficient for tie-breaking. Always launch the exact path from the current scan.
static uint32_t search_hash(const char* path) {
    uint32_t value = 5381;
    while(*path)
        value = value * 33 + (unsigned char)*path++;
    return value;
}

static bool search_recent(const char* path, uint32_t score, void* context) {
    AppSearch* app = context;
    const char* ext = strrchr(path, '.');
    if(ext && !strcasecmp(ext, ".fap")) {
        app->history[app->history_count].hash = search_hash(path);
        app->history[app->history_count++].score = score;
    }
    return app->history_count < RECENTS_MAX;
}

static uint32_t search_popularity(AppSearch* app, const char* path) {
    uint32_t hash = search_hash(path);
    for(size_t i = 0; i < app->history_count; ++i)
        if(app->history[i].hash == hash) return app->history[i].score;
    return 0;
}

static void search_show(AppSearch* app, SearchView view) {
    app->view = view;
    view_dispatcher_switch_to_view(app->dispatcher, view);
}

static bool search_back(void* context) {
    AppSearch* app = context;
    if(app->view == SearchKeyboard) return false;
    if(app->view == SearchDetails) {
        search_show(app, SearchList);
        text_box_reset(app->details);
        return true;
    }
    if(app->view == SearchProgress) dir_walk_close(app->walk);
    search_show(app, SearchKeyboard);
    submenu_reset(app->list);
    search_clear(&app->results);
    return true;
}

static void search_select(void* context, uint32_t index) {
    AppSearch* app = context;
    if(index >= app->results.count) {
        search_back(app);
        return;
    }
    const char* target = app->results.hits[index].target;
    if(target[0] == '/') {
        if(!storage_file_exists(app->storage, target)) {
            submenu_set_header(app->list, "App moved or missing");
            return;
        }
        recents_add(target);
    }
    Loader* loader = furi_record_open(RECORD_LOADER);
    loader_enqueue_launch(loader, target, NULL, LoaderDeferredLaunchFlagGui);
    furi_record_close(RECORD_LOADER);
    view_dispatcher_stop(app->dispatcher);
}

static void search_result(void* context, InputType type, uint32_t index) {
    AppSearch* app = context;
    if(type == InputTypeShort) {
        search_select(app, index);
    } else if(type == InputTypeLong && index < app->results.count) {
        const SearchHit* hit = &app->results.hits[index];
        furi_string_printf(app->name, "%s\n%s", hit->name, hit->target);
        text_box_set_text(app->details, furi_string_get_cstr(app->name));
        search_show(app, SearchDetails);
    }
}

static void search_finish(AppSearch* app, bool complete) {
    dir_walk_close(app->walk);
    submenu_reset(app->list);
    SearchResults* results = &app->results;
    FuriString* text = app->name;
    if(!complete) {
        furi_string_set(text, "Check SD / apps");
    } else if(results->total > SEARCH_LIMIT) {
        furi_string_printf(text, "Top %u of %u", SEARCH_LIMIT, (unsigned)results->total);
    } else if(!results->total) {
        furi_string_set(text, "No matches");
    } else {
        furi_string_printf(text, "%u found", (unsigned)results->total);
    }
    submenu_set_header(app->list, furi_string_get_cstr(text));
    for(size_t i = 0; i < results->count; ++i) {
        SearchHit* hit = &results->hits[i];
        furi_string_set(text, hit->name);
        for(size_t j = 0; j < results->count; ++j) {
            if(i != j && !strcasecmp(hit->name, results->hits[j].name)) {
                const char* path = hit->target;
                if(!strncmp(path, "/ext/apps/", 10)) path += 10;
                furi_string_cat_printf(text, " (%s)", path);
                break;
            }
        }
        submenu_add_item_ex(app->list, furi_string_get_cstr(text), i, search_result, app);
    }
    submenu_add_item(app->list, "Edit search", SEARCH_LIMIT, search_select, app);
    search_show(app, SearchList);
}

// Settings and main menu tools are themselves FAPs on F7. Use their menu labels
// at the registered paths so each installed tool only occupies one result.
static const char* search_menu_name(const char* path) {
    for(size_t i = 0; i < FLIPPER_EXTERNAL_APPS_COUNT; ++i)
        if(!strcasecmp(path, FLIPPER_EXTERNAL_APPS[i].path)) return FLIPPER_EXTERNAL_APPS[i].name;
    for(size_t i = 0; i < FLIPPER_SETTINGS_APPS_COUNT; ++i)
        if(!strcasecmp(path, FLIPPER_SETTINGS_APPS[i].path)) return FLIPPER_SETTINGS_APPS[i].name;
    return NULL;
}

// Process small batches on the dispatcher thread so Back can interrupt a cold scan.
static void search_tick(void* context) {
    AppSearch* app = context;
    if(app->view != SearchProgress) return;
    for(unsigned step = 0; step < 8; ++step) {
        FileInfo info;
        DirWalkResult status = dir_walk_read(app->walk, app->path, &info);
        if(status != DirWalkOK) {
            search_finish(app, status == DirWalkLast);
            return;
        }
        if(file_info_is_dir(&info)) continue;
        const char* path = furi_string_get_cstr(app->path);
        const char* ext = strrchr(path, '.');
        if(!ext || strcasecmp(ext, ".fap")) continue;
        if(!strcasecmp(path, EXT_PATH("apps/assets/app_search.fap"))) continue; // this app
        app->scanned++;
        const char* name = search_menu_name(path);
        if(!name) {
            uint8_t icon[FAP_MANIFEST_MAX_ICON_SIZE];
            uint8_t* buffer = icon;
            if(!flipper_application_load_name_and_icon(app->path, app->storage, &buffer, app->name))
                continue;
            name = furi_string_get_cstr(app->name);
        }
        search_offer(&app->results, app->query, name, path, search_popularity(app, path));
    }
    furi_string_printf(app->name, "Scanned %u apps", app->scanned);
    submenu_set_header(app->progress, furi_string_get_cstr(app->name));
}

static void search_submit(void* context) {
    AppSearch* app = context;
    app->scanned = 0;
    submenu_set_header(app->progress, "Reading apps...");
    search_show(app, SearchProgress);
    for(size_t i = 0; i < FLIPPER_APPS_COUNT; ++i) {
        const char* name = FLIPPER_APPS[i].name;
        search_offer(&app->results, app->query, name, name, 0);
    }
    if(!dir_walk_open(app->walk, EXT_PATH("apps"))) search_finish(app, false);
}

int32_t app_search_main(void* argument) {
    UNUSED(argument);
    AppSearch* app = calloc(1, sizeof(AppSearch));
    app->storage = furi_record_open(RECORD_STORAGE);
    app->walk = dir_walk_alloc(app->storage);
    app->path = furi_string_alloc();
    app->name = furi_string_alloc();
    recents_foreach(search_recent, app);
    app->dispatcher = view_dispatcher_alloc();
    app->keyboard = text_input_alloc();
    app->list = submenu_alloc();
    app->details = text_box_alloc();
    app->progress = submenu_alloc();
    submenu_add_item(app->progress, "Cancel", SEARCH_LIMIT, search_select, app);
    text_input_set_header_text(app->keyboard, "Search apps by name");
    text_input_set_result_callback(
        app->keyboard, search_submit, app, app->query, sizeof(app->query), false);
    view_dispatcher_set_event_callback_context(app->dispatcher, app);
    view_dispatcher_set_navigation_event_callback(app->dispatcher, search_back);
    view_dispatcher_set_tick_event_callback(app->dispatcher, search_tick, 20);
    view_dispatcher_add_view(app->dispatcher, SearchKeyboard, text_input_get_view(app->keyboard));
    view_dispatcher_add_view(app->dispatcher, SearchList, submenu_get_view(app->list));
    view_dispatcher_add_view(app->dispatcher, SearchProgress, submenu_get_view(app->progress));
    view_dispatcher_add_view(app->dispatcher, SearchDetails, text_box_get_view(app->details));
    view_dispatcher_attach_to_gui(
        app->dispatcher, furi_record_open(RECORD_GUI), ViewDispatcherTypeFullscreen);
    search_show(app, SearchKeyboard);
    view_dispatcher_run(app->dispatcher);
    view_dispatcher_remove_view(app->dispatcher, SearchKeyboard);
    view_dispatcher_remove_view(app->dispatcher, SearchList);
    view_dispatcher_remove_view(app->dispatcher, SearchProgress);
    view_dispatcher_remove_view(app->dispatcher, SearchDetails);
    text_box_free(app->details);
    submenu_free(app->progress);
    text_input_free(app->keyboard);
    submenu_free(app->list);
    view_dispatcher_free(app->dispatcher);
    furi_record_close(RECORD_GUI);
    search_clear(&app->results);
    furi_string_free(app->path);
    furi_string_free(app->name);
    dir_walk_free(app->walk);
    furi_record_close(RECORD_STORAGE);
    free(app);
    return 0;
}
