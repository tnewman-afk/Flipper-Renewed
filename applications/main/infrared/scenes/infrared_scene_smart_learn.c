#include "../infrared_app_i.h"
#include "../infrared_match.h"
#include <flipper_format/flipper_format.h>
#include <stdatomic.h>
#include <dolphin/dolphin.h>

typedef enum {
    SmartListen,
    SmartSearch,
    SmartReview,
    SmartName,
} SmartPage;

typedef struct InfraredSmartLearn {
    SmartPage page;
    InfraredMessage seed;
    InfraredMatch result;
    char source[24];
    atomic_bool cancel;
} InfraredSmartLearn;

static void
    smart_finish_group(InfraredSmartLearn* smart, InfraredMatch* candidate, const char* filename) {
    if(!candidate->count) return;
    infrared_match_finish(candidate);
    if(candidate->count > smart->result.count) {
        smart->result = *candidate;
        strlcpy(smart->source, filename, sizeof(smart->source));
    }
    memset(candidate, 0, sizeof(*candidate));
}

static void smart_scan_file(InfraredApp* app, const char* path, const char* filename) {
    InfraredSmartLearn* smart = app->smart;
    FlipperFormat* file = flipper_format_buffered_file_alloc(app->storage);
    FuriString* name = furi_string_alloc();
    uint32_t version;
    if(flipper_format_buffered_file_open_existing(file, path) &&
       flipper_format_read_header(file, name, &version) && version == 1 &&
       (furi_string_equal_str(name, "IR signals file") ||
        furi_string_equal_str(name, "IR library file"))) {
        InfraredMatch* candidate = calloc(1, sizeof(InfraredMatch));
        InfraredSignal* signal = infrared_signal_alloc();
        while(!atomic_load(&smart->cancel) &&
              !INFRARED_ERROR_PRESENT(infrared_signal_read_name(file, name))) {
            // The same address is reused in unrelated sets in a single universal library.
            // Only combine adjacent entries with this protocol and address.
            if(!INFRARED_ERROR_PRESENT(infrared_signal_read_body(signal, file)) &&
               !infrared_signal_is_raw(signal) && infrared_signal_is_valid(signal)) {
                const InfraredMessage* message = infrared_signal_get_message(signal);
                if(message->protocol == smart->seed.protocol &&
                   message->address == smart->seed.address) {
                    infrared_match_add(
                        candidate,
                        furi_string_get_cstr(name),
                        message->command,
                        smart->seed.command);
                    continue;
                }
            }
            smart_finish_group(smart, candidate, filename);
        }
        smart_finish_group(smart, candidate, filename);
        infrared_signal_free(signal);
        free(candidate);
    }
    furi_string_free(name);
    flipper_format_free(file);
}

static int32_t smart_search(void* context) {
    InfraredApp* app = context;
    static const char* const folders[] = {INFRARED_APP_FOLDER, INFRARED_APP_FOLDER "/assets"};
    File* dir = storage_file_alloc(app->storage);
    FileInfo info;
    FuriString* path = furi_string_alloc();
    char name[128];
    for(size_t i = 0; i < COUNT_OF(folders) && !atomic_load(&app->smart->cancel); ++i) {
        if(!storage_dir_open(dir, folders[i])) {
            storage_dir_close(dir);
            continue;
        }
        while(!atomic_load(&app->smart->cancel) &&
              storage_dir_read(dir, &info, name, sizeof(name))) {
            if(file_info_is_dir(&info) || name[0] == '.') continue;
            furi_string_printf(path, "%s/%s", folders[i], name);
            if(furi_string_end_withi(path, INFRARED_APP_EXTENSION))
                smart_scan_file(app, furi_string_get_cstr(path), name);
        }
        storage_dir_close(dir);
    }
    furi_string_free(path);
    storage_file_free(dir);
    return 0;
}

static void smart_select(void* context, uint32_t index) {
    InfraredApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void smart_preview(InfraredApp* app) {
    InfraredSmartLearn* smart = app->smart;
    smart->page = SmartReview;
    submenu_reset(app->submenu);
    infrared_text_store_set(app, 0, "Test / %.15s", smart->source);
    submenu_set_header(app->submenu, app->text_store[0]);
    for(size_t i = 0; i < smart->result.count; ++i)
        submenu_add_item(app->submenu, smart->result.buttons[i].name, i, smart_select, app);
    submenu_add_item(app->submenu, "Save remote", IR_MATCH_MAX, smart_select, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewSubmenu);
}

static void smart_set_button(InfraredApp* app, size_t index) {
    InfraredMessage message = app->smart->seed;
    message.repeat = false;
    message.command = app->smart->result.buttons[index].command;
    infrared_signal_set_message(app->current_signal, &message);
}

static void smart_save(InfraredApp* app) {
    const char* name = app->text_store[1];
    if(!*name || name[0] == '.' || name[strcspn(name, "/\\:*?\"<>|")]) {
        infrared_show_error_message(app, "Invalid file name");
        return;
    }
    furi_string_printf(app->file_path, "%s/%s.ir", INFRARED_APP_FOLDER, name);
    const char* path = furi_string_get_cstr(app->file_path);
    FlipperFormat* file = flipper_format_file_alloc(app->storage);
    const bool created = flipper_format_file_open_new(file, path);
    bool ok = created && flipper_format_write_header_cstr(file, "IR signals file", 1);
    for(size_t i = 0; ok && i < app->smart->result.count; ++i) {
        smart_set_button(app, i);
        ok = !INFRARED_ERROR_PRESENT(
            infrared_signal_save(app->current_signal, file, app->smart->result.buttons[i].name));
    }
    if(created) ok = flipper_format_file_close(file) && ok;
    flipper_format_free(file);
    if(!ok) {
        if(created) storage_common_remove(app->storage, path);
        infrared_show_error_message(app, "Try another name\nor check the SD card.");
        return;
    }
    dolphin_deed(DolphinDeedIrSave);
    if(INFRARED_ERROR_PRESENT(infrared_remote_load(app->remote, path))) {
        infrared_show_error_message(app, "Saved but could\nnot reopen remote.");
        scene_manager_previous_scene(app->scene_manager);
        return;
    }
    scene_manager_next_scene(app->scene_manager, InfraredSceneRemote);
}

static void smart_stop_listening(InfraredApp* app) {
    infrared_worker_rx_set_received_signal_callback(app->worker, NULL, NULL);
    infrared_worker_rx_stop(app->worker);
    infrared_play_notification_message(app, InfraredNotificationMessageBlinkStop);
}

void infrared_scene_smart_learn_on_enter(void* context) {
    InfraredApp* app = context;
    app->smart = calloc(1, sizeof(InfraredSmartLearn));
    atomic_init(&app->smart->cancel, false);
    app->smart->page = SmartListen;
    popup_reset(app->popup);
    popup_set_header(app->popup, "Smart Learn", 64, 4, AlignCenter, AlignTop);
    popup_set_text(
        app->popup,
        "Aim your remote here.\nPress one button to find\nmatching controls.",
        64,
        21,
        AlignCenter,
        AlignTop);
    view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewPopup);
    infrared_worker_rx_set_received_signal_callback(
        app->worker, infrared_signal_received_callback, app);
    infrared_worker_rx_start(app->worker);
    infrared_play_notification_message(app, InfraredNotificationMessageBlinkStartRead);
}

bool infrared_scene_smart_learn_on_event(void* context, SceneManagerEvent event) {
    InfraredApp* app = context;
    InfraredSmartLearn* smart = app->smart;
    if(event.type == SceneManagerEventTypeBack && smart->page == SmartName) {
        text_input_reset(app->text_input);
        smart_preview(app);
        return true;
    }
    if(event.type == SceneManagerEventTypeTick && smart->page == SmartSearch) {
        if(furi_thread_get_state(app->task_thread) == FuriThreadStateStopped) {
            furi_thread_join(app->task_thread);
            if(smart->result.count > 1)
                smart_preview(app);
            else {
                infrared_show_error_message(
                    app, "No matching set.\nTry another button\nor Learn New Remote.");
                scene_manager_previous_scene(app->scene_manager);
            }
        }
        return true;
    }
    if(event.type != SceneManagerEventTypeCustom) return false;
    if(smart->page == SmartListen && event.event == InfraredCustomEventTypeSignalReceived) {
        smart_stop_listening(app);
        smart->page = SmartSearch;
        if(infrared_signal_is_raw(app->current_signal) ||
           !infrared_signal_is_valid(app->current_signal)) {
            infrared_show_error_message(app, "RAW signal.\nUse Learn New Remote.");
            scene_manager_previous_scene(app->scene_manager);
            return true;
        }
        smart->seed = *infrared_signal_get_message(app->current_signal);
        popup_set_text(
            app->popup,
            "Searching IR library\nand saved remotes...\nBack to cancel",
            64,
            21,
            AlignCenter,
            AlignTop);
        furi_thread_set_callback(app->task_thread, smart_search);
        furi_thread_start(app->task_thread);
    } else if(smart->page == SmartReview) {
        if(event.event < smart->result.count) {
            smart_set_button(app, event.event);
            infrared_tx_send_once(app);
        } else if(event.event == IR_MATCH_MAX) {
            smart->page = SmartName;
            FuriString* name = furi_string_alloc_set("Smart");
            infrared_find_vacant_remote_name(name, INFRARED_APP_FOLDER);
            infrared_text_store_set(app, 1, "%s", furi_string_get_cstr(name));
            furi_string_free(name);
            text_input_reset(app->text_input);
            text_input_set_header_text(app->text_input, "Save matched remote");
            text_input_set_result_callback(
                app->text_input,
                infrared_text_input_callback,
                app,
                app->text_store[1],
                INFRARED_MAX_REMOTE_NAME_LENGTH,
                true);
            view_dispatcher_switch_to_view(app->view_dispatcher, InfraredViewTextInput);
        }
    } else if(smart->page == SmartName && event.event == InfraredCustomEventTypeTextEditDone) {
        smart_save(app);
    }
    return true;
}

void infrared_scene_smart_learn_on_exit(void* context) {
    InfraredApp* app = context;
    if(app->smart->page == SmartListen) smart_stop_listening(app);
    if(app->smart->page == SmartSearch) {
        atomic_store(&app->smart->cancel, true);
        furi_thread_join(app->task_thread);
    }
    submenu_reset(app->submenu);
    popup_reset(app->popup);
    text_input_reset(app->text_input);
    free(app->smart);
    app->smart = NULL;
}
