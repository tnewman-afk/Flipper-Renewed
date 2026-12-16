#include "../wifi_marauder_app_i.h"
#include "../helpers/wifi_marauder_ep_storage.h"
#include <string.h>

#define EP_AP_NAME_MAX_LEN (32)

static void wifi_marauder_scene_ep_set_ap_text_input_callback(void* context) {
    WifiMarauderApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, WifiMarauderEventEpTextInput);
}

void wifi_marauder_scene_ep_set_ap_on_enter(void* context) {
    WifiMarauderApp* app = context;
    TextInput* text_input = app->text_input;

    // Pre-fill with the current AP name so it can be tweaked instead of retyped.
    FuriString* ap_name = furi_string_alloc();
    wifi_marauder_ep_read_ap_name(app, ap_name);
    bzero(app->text_input_store, WIFI_MARAUDER_TEXT_INPUT_STORE_SIZE);
    strncpy(app->text_input_store, furi_string_get_cstr(ap_name), EP_AP_NAME_MAX_LEN);
    app->text_input_store[EP_AP_NAME_MAX_LEN] = '\0';
    furi_string_free(ap_name);

    text_input_set_header_text(text_input, "Evil Portal AP name");
    text_input_set_result_callback(
        text_input,
        wifi_marauder_scene_ep_set_ap_text_input_callback,
        app,
        app->text_input_store,
        EP_AP_NAME_MAX_LEN,
        false);
    text_input_show_illegal_symbols(text_input, true);

    view_dispatcher_switch_to_view(app->view_dispatcher, WifiMarauderAppViewTextInput);
}

bool wifi_marauder_scene_ep_set_ap_on_event(void* context, SceneManagerEvent event) {
    WifiMarauderApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom && event.event == WifiMarauderEventEpTextInput) {
        if(strlen(app->text_input_store) > 0) {
            wifi_marauder_ep_write_ap_name(app, app->text_input_store);
        }
        scene_manager_search_and_switch_to_previous_scene(
            app->scene_manager, WifiMarauderSceneEvilPortal);
        consumed = true;
    }

    return consumed;
}

void wifi_marauder_scene_ep_set_ap_on_exit(void* context) {
    WifiMarauderApp* app = context;
    text_input_reset(app->text_input);
}
