#include "../bad_usb_app_i.h"

/* Name a new profile (scene state 0) or rename app->options_profile (state 1). Renaming only
 * changes the name shown on this Flipper: the profile keeps its id, so its pairing keys and its
 * devices stay with it. */

enum {
    ProfileNameNew,
    ProfileNameRename,
};

enum {
    ProfileNameDone,
};

static void bad_usb_scene_profile_name_callback(void* context) {
    BadUsbApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, ProfileNameDone);
}

void bad_usb_scene_profile_name_on_enter(void* context) {
    BadUsbApp* app = context;
    const bool rename =
        scene_manager_get_scene_state(app->scene_manager, BadUsbSceneProfileName) ==
        ProfileNameRename;

    if(rename) {
        strlcpy(
            app->label_buf, bad_bt_app_profile_label(app, app->options_profile), sizeof(app->label_buf));
    } else {
        snprintf(
            app->label_buf, sizeof(app->label_buf), "Profile %u", (unsigned)app->profiles.count + 1);
    }
    text_input_set_header_text(app->text_input, rename ? "Rename profile" : "Name the new profile");
    text_input_set_result_callback(
        app->text_input,
        bad_usb_scene_profile_name_callback,
        app,
        app->label_buf,
        sizeof(app->label_buf),
        !rename);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewTextInput);
}

bool bad_usb_scene_profile_name_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    if(event.type != SceneManagerEventTypeCustom || event.event != ProfileNameDone) return false;

    const bool rename =
        scene_manager_get_scene_state(app->scene_manager, BadUsbSceneProfileName) ==
        ProfileNameRename;
    if(!app->label_buf[0]) {
        scene_manager_previous_scene(app->scene_manager);
    } else if(rename) {
        const BadBtProfile* profile = bad_usb_profiles_get(app, app->options_profile);
        if(!profile || !strcmp(profile->label, app->label_buf)) {
            scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneDevices);
        } else {
            app->pending = *profile;
            strlcpy(app->pending.label, app->label_buf, sizeof(app->pending.label));
            bad_bt_app_confirm(app, BadUsbConfirmLabel);
        }
    } else {
        // A new identity pairs with nothing yet, so nothing to confirm
        const uint8_t id = bad_usb_profiles_create(app, app->label_buf);
        if(id == BAD_BT_PROFILE_ID_NONE) {
            FuriString* text = furi_string_alloc_printf(
                "%u profiles is the most. Delete one to make room.", BAD_BT_PROFILES_MAX);
            bad_bt_app_message(app, "No room", furi_string_get_cstr(text));
            furi_string_free(text);
        } else {
            bad_bt_app_update_devices_view(app);
            bad_bt_devices_view_select(app->devices_view, id, BAD_BT_ROW_PROFILE);
            scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneDevices);
        }
    }
    return true;
}

void bad_usb_scene_profile_name_on_exit(void* context) {
    BadUsbApp* app = context;
    text_input_reset(app->text_input);
}
