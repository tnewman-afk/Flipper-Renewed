#include "../bad_usb_app_i.h"

/* Every change to a saved profile stops here first. The screen says what the change does to the
 * devices paired with the profile, and nothing is stored unless the user presses the right
 * button. app->pending holds the profile as it would be after the change. */

static void bad_usb_scene_confirm_change_callback(GuiButtonType type, InputType input, void* context) {
    BadUsbApp* app = context;
    if(input == InputTypeShort) view_dispatcher_send_custom_event(app->view_dispatcher, type);
}

static const char* confirm_title(BadUsbApp* app) {
    switch(app->confirm) {
    case BadUsbConfirmBleName:
        return "Change Bluetooth name?";
    case BadUsbConfirmMac:
        return "Change MAC address?";
    case BadUsbConfirmRandomMac:
        return "Randomize MAC address?";
    case BadUsbConfirmDefaults:
        return "Restore BLE defaults?";
    case BadUsbConfirmBonding:
        return app->pending.bonding ? "Persist Pairing ON?" : "Persist Pairing OFF?";
    case BadUsbConfirmPairing:
        return "Change pairing mode?";
    case BadUsbConfirmLabel:
        return "Rename profile?";
    case BadUsbConfirmDelete:
        return "Delete profile?";
    }
    return "";
}

void bad_usb_scene_confirm_change_on_enter(void* context) {
    BadUsbApp* app = context;
    Widget* widget = app->widget;
    const BadBtProfile* before = bad_usb_profiles_get(app, app->pending.id);
    if(!before) before = &app->pending;

    char body[160];
    const char* action = "Apply";
    if(app->confirm == BadUsbConfirmDelete) {
        snprintf(
            body,
            sizeof(body),
            "\"%s\" and its pairing keys are erased. Its phones and PCs must forget this Flipper.",
            before->label);
        action = "Delete";
    } else {
        bad_bt_profile_change_text(before, &app->pending, body, sizeof(body));
        if(bad_bt_profile_change_impact(before, &app->pending) == BadBtChangeUnpairs) {
            action = "Unpair";
        }
    }

    FuriString* text = furi_string_alloc_printf("\e#%s\e#\n%s", confirm_title(app), body);
    widget_add_text_box_element(
        widget, 0, 0, 128, 52, AlignCenter, AlignTop, furi_string_get_cstr(text), false);
    furi_string_free(text);
    widget_add_button_element(
        widget, GuiButtonTypeLeft, "Cancel", bad_usb_scene_confirm_change_callback, app);
    widget_add_button_element(
        widget, GuiButtonTypeRight, action, bad_usb_scene_confirm_change_callback, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewWidget);
}

// Back to where the change started: the Devices list for its own actions, else Config
static void bad_usb_scene_confirm_change_leave(BadUsbApp* app) {
    const bool from_list = app->confirm == BadUsbConfirmLabel ||
                           app->confirm == BadUsbConfirmDelete;
    const uint32_t first = from_list ? BadUsbSceneDevices : BadUsbSceneConfig;
    const uint32_t second = from_list ? BadUsbSceneConfig : BadUsbSceneDevices;
    if(!scene_manager_search_and_switch_to_previous_scene(app->scene_manager, first) &&
       !scene_manager_search_and_switch_to_previous_scene(app->scene_manager, second)) {
        scene_manager_previous_scene(app->scene_manager);
    }
}

bool bad_usb_scene_confirm_change_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;

    if(event.type == SceneManagerEventTypeBack) {
        bad_usb_scene_confirm_change_leave(app);
        return true;
    }
    if(event.type != SceneManagerEventTypeCustom) return false;

    if(event.event == GuiButtonTypeRight) {
        if(app->confirm == BadUsbConfirmDelete) {
            if(!bad_usb_profiles_delete(app, app->pending.id)) {
                bad_bt_app_message(app, "Not deleted", "The SD card refused to remove its keys.");
                return true;
            }
        } else {
            bad_usb_profiles_apply(app, &app->pending);
        }
    }
    bad_usb_scene_confirm_change_leave(app);
    return true;
}

void bad_usb_scene_confirm_change_on_exit(void* context) {
    BadUsbApp* app = context;
    widget_reset(app->widget);
}
