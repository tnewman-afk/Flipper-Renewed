#include "../wifi_marauder_app_i.h"
#include "../helpers/wifi_marauder_ep_storage.h"

static void wifi_marauder_scene_ep_select_profile_callback(void* context, uint32_t index) {
    WifiMarauderApp* app = context;

    FuriString* name = furi_string_alloc();
    wifi_marauder_ep_profile_scan(app->storage, index, name);
    if(furi_string_size(name) > 0) {
        wifi_marauder_ep_activate_profile(app, furi_string_get_cstr(name));
    }
    furi_string_free(name);

    scene_manager_search_and_switch_to_previous_scene(
        app->scene_manager, WifiMarauderSceneEvilPortal);
}

void wifi_marauder_scene_ep_select_profile_on_enter(void* context) {
    WifiMarauderApp* app = context;
    Submenu* submenu = app->submenu;

    submenu_reset(submenu);
    submenu_set_header(submenu, "Select profile");

    wifi_marauder_ep_create_folders(app);

    // If there are no profiles yet, seed one from the current active setup so
    // the list is never empty and the feature works out of the box.
    if(wifi_marauder_ep_profile_scan(app->storage, UINT32_MAX, NULL) == 0) {
        if(!storage_file_exists(app->storage, EP_AP_SAVE_PATH)) {
            wifi_marauder_ep_write_ap_name(app, EP_AP_DEFAULT_NAME);
        }
        wifi_marauder_ep_save_current_as_profile(app, "Default");
    }

    uint32_t index = 0;
    File* dir = storage_file_alloc(app->storage);
    if(storage_dir_open(dir, EP_PROFILES_FOLDER)) {
        FileInfo info;
        char namebuf[128];
        while(storage_dir_read(dir, &info, namebuf, sizeof(namebuf))) {
            if(file_info_is_dir(&info)) {
                submenu_add_item(
                    submenu,
                    namebuf,
                    index,
                    wifi_marauder_scene_ep_select_profile_callback,
                    app);
                index++;
            }
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);

    if(index == 0) {
        submenu_add_item(
            submenu, "No profiles yet", 0, wifi_marauder_scene_ep_select_profile_callback, app);
    }

    view_dispatcher_switch_to_view(app->view_dispatcher, WifiMarauderAppViewSubmenu);
}

bool wifi_marauder_scene_ep_select_profile_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return false;
}

void wifi_marauder_scene_ep_select_profile_on_exit(void* context) {
    WifiMarauderApp* app = context;
    submenu_reset(app->submenu);
}
