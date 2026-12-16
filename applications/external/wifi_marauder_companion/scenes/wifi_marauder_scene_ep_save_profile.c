#include "../wifi_marauder_app_i.h"
#include "../helpers/wifi_marauder_ep_storage.h"
#include <string.h>

#define EP_PROFILE_NAME_MAX_LEN (32)

static void wifi_marauder_scene_ep_save_profile_text_input_callback(void* context) {
    WifiMarauderApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, WifiMarauderEventEpTextInput);
}

void wifi_marauder_scene_ep_save_profile_on_enter(void* context) {
    WifiMarauderApp* app = context;
    TextInput* text_input = app->text_input;

    bzero(app->text_input_store, WIFI_MARAUDER_TEXT_INPUT_STORE_SIZE);

    text_input_set_header_text(text_input, "Profile name");
    text_input_set_result_callback(
        text_input,
        wifi_marauder_scene_ep_save_profile_text_input_callback,
        app,
        app->text_input_store,
        EP_PROFILE_NAME_MAX_LEN,
        true);
    text_input_show_illegal_symbols(text_input, true);

    view_dispatcher_switch_to_view(app->view_dispatcher, WifiMarauderAppViewTextInput);
}

bool wifi_marauder_scene_ep_save_profile_on_event(void* context, SceneManagerEvent event) {
    WifiMarauderApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom && event.event == WifiMarauderEventEpTextInput) {
        if(strlen(app->text_input_store) > 0) {
            wifi_marauder_ep_save_current_as_profile(app, app->text_input_store);
        }
        scene_manager_search_and_switch_to_previous_scene(
            app->scene_manager, WifiMarauderSceneEvilPortal);
        consumed = true;
    }

    return consumed;
}

void wifi_marauder_scene_ep_save_profile_on_exit(void* context) {
    WifiMarauderApp* app = context;
    text_input_reset(app->text_input);
}
