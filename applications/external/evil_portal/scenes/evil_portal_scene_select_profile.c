#include "../evil_portal_app_i.h"
#include "../helpers/evil_portal_storage.h"

// Walk PROFILES_FOLDER and count its subfolders (each is one profile). If
// out_name is non-NULL, copy the name of the subfolder at want_index into it.
static uint32_t
    evil_portal_profile_scan(Storage* storage, uint32_t want_index, FuriString* out_name) {
    uint32_t count = 0;
    File* dir = storage_file_alloc(storage);
    if(storage_dir_open(dir, PROFILES_FOLDER)) {
        FileInfo info;
        char namebuf[128];
        while(storage_dir_read(dir, &info, namebuf, sizeof(namebuf))) {
            if(file_info_is_dir(&info)) {
                if(out_name && count == want_index) {
                    furi_string_set(out_name, namebuf);
                }
                count++;
            }
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);
    return count;
}

static void evil_portal_scene_select_profile_callback(void* context, uint32_t index) {
    Evil_PortalApp* app = context;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    FuriString* name = furi_string_alloc();
    evil_portal_profile_scan(storage, index, name);
    furi_record_close(RECORD_STORAGE);

    if(furi_string_size(name) > 0) {
        evil_portal_activate_profile(furi_string_get_cstr(name));
    }
    furi_string_free(name);

    view_dispatcher_send_custom_event(app->view_dispatcher, Evil_PortalEventProfileSelected);
}

void evil_portal_scene_select_profile_on_enter(void* context) {
    Evil_PortalApp* app = context;
    Submenu* submenu = app->submenu;

    submenu_reset(submenu);
    submenu_set_header(submenu, "Select profile");

    evil_portal_create_profiles_folder_if_not_exists();

    Storage* storage = furi_record_open(RECORD_STORAGE);
    // If there are no profiles yet, seed one from the current active setup so
    // the list is never empty and the feature works out of the box.
    if(evil_portal_profile_scan(storage, UINT32_MAX, NULL) == 0) {
        furi_record_close(RECORD_STORAGE);
        evil_portal_save_current_as_profile("Default");
        storage = furi_record_open(RECORD_STORAGE);
    }

    uint32_t index = 0;
    File* dir = storage_file_alloc(storage);
    if(storage_dir_open(dir, PROFILES_FOLDER)) {
        FileInfo info;
        char namebuf[128];
        while(storage_dir_read(dir, &info, namebuf, sizeof(namebuf))) {
            if(file_info_is_dir(&info)) {
                submenu_add_item(
                    submenu,
                    namebuf,
                    index,
                    evil_portal_scene_select_profile_callback,
                    app);
                index++;
            }
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);
    furi_record_close(RECORD_STORAGE);

    if(index == 0) {
        // Nothing to choose; selecting just returns to the menu.
        submenu_add_item(
            submenu, "No profiles yet", 0, evil_portal_scene_select_profile_callback, app);
    }

    view_dispatcher_switch_to_view(app->view_dispatcher, Evil_PortalAppViewSubmenu);
}

bool evil_portal_scene_select_profile_on_event(void* context, SceneManagerEvent event) {
    Evil_PortalApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom &&
       event.event == Evil_PortalEventProfileSelected) {
        scene_manager_search_and_switch_to_previous_scene(
            app->scene_manager, Evil_PortalSceneStart);
        consumed = true;
    }

    return consumed;
}

void evil_portal_scene_select_profile_on_exit(void* context) {
    Evil_PortalApp* app = context;
    submenu_reset(app->submenu);
}
