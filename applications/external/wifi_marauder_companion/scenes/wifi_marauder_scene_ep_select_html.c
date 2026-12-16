#include "../wifi_marauder_app_i.h"
#include "../helpers/wifi_marauder_ep_storage.h"

void wifi_marauder_scene_ep_select_html_on_enter(void* context) {
    WifiMarauderApp* app = context;

    wifi_marauder_ep_create_folders(app);

    DialogsFileBrowserOptions browser_options;
    dialog_file_browser_set_basic_options(&browser_options, EP_HTML_EXTENSION, &I_Text_10x10);
    browser_options.base_path = EP_HTML_FOLDER;

    FuriString* start_path = furi_string_alloc_set(EP_HTML_FOLDER);
    FuriString* selected_path = furi_string_alloc();

    bool success =
        dialog_file_browser_show(app->dialogs, selected_path, start_path, &browser_options);
    if(success) {
        wifi_marauder_ep_set_html_from_path(app, furi_string_get_cstr(selected_path));
    }

    furi_string_free(start_path);
    furi_string_free(selected_path);

    scene_manager_search_and_switch_to_previous_scene(
        app->scene_manager, WifiMarauderSceneEvilPortal);
}

bool wifi_marauder_scene_ep_select_html_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return true;
}

void wifi_marauder_scene_ep_select_html_on_exit(void* context) {
    UNUSED(context);
}
