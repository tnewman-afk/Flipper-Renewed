#include "../evil_portal_app_i.h"
#include "../helpers/evil_portal_storage.h"
#include <string.h>

static void evil_portal_save_profile_text_input_callback(void* context) {
    furi_assert(context);
    Evil_PortalApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, Evil_PortalEventTextInput);
}

void evil_portal_scene_save_profile_on_enter(void* context) {
    Evil_PortalApp* app = context;
    TextInput* text_input = app->text_input;

    // Use text_store[1] so we don't clobber the AP-name buffer (text_store[0]).
    app->text_store[1][0] = '\0';

    text_input_set_header_text(text_input, "Profile name");
    text_input_set_result_callback(
        text_input,
        evil_portal_save_profile_text_input_callback,
        context,
        app->text_store[1],
        32,
        true);

    view_dispatcher_switch_to_view(app->view_dispatcher, Evil_PortalAppViewTextInput);
}

bool evil_portal_scene_save_profile_on_event(void* context, SceneManagerEvent event) {
    Evil_PortalApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom && event.event == Evil_PortalEventTextInput) {
        if(strlen(app->text_store[1]) > 0) {
            evil_portal_save_current_as_profile(app->text_store[1]);
        }
        scene_manager_search_and_switch_to_previous_scene(
            app->scene_manager, Evil_PortalSceneStart);
        consumed = true;
    }

    return consumed;
}

void evil_portal_scene_save_profile_on_exit(void* context) {
    UNUSED(context);
}
