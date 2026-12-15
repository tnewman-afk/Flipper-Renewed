#include "../bad_usb_app_i.h"

/* Options for a row of the Devices list. Pairing keys belong to a profile as a whole, so
 * unpairing works on the profile; a single device can only leave the list. */

enum {
    OptionUseProfile,
    OptionRename,
    OptionRemove,
    OptionUnpairProfile,
};

static void bad_usb_scene_device_options_callback(void* context, uint32_t index) {
    BadUsbApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

void bad_usb_scene_device_options_on_enter(void* context) {
    BadUsbApp* app = context;
    Submenu* submenu = app->submenu;
    const bool device = app->options_device >= 0;

    if(device) {
        submenu_set_header(submenu, app->devices.devices[app->options_device].name);
    } else {
        submenu_set_header(submenu, bad_bt_app_profile_label(app, app->options_profile));
    }
    char label[32];
    snprintf(
        label,
        sizeof(label),
        app->options_profile == app->ble_profile ? "Profile P%u in use" : "Use profile P%u",
        app->options_profile + 1);
    submenu_add_item(
        submenu, label, OptionUseProfile, bad_usb_scene_device_options_callback, app);
    if(device) {
        submenu_add_item(
            submenu, "Rename", OptionRename, bad_usb_scene_device_options_callback, app);
        submenu_add_item(
            submenu, "Remove from list", OptionRemove, bad_usb_scene_device_options_callback, app);
    } else {
        submenu_add_item(
            submenu,
            "Unpair all devices",
            OptionUnpairProfile,
            bad_usb_scene_device_options_callback,
            app);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewSubmenu);
}

bool bad_usb_scene_device_options_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        switch(event.event) {
        case OptionUseProfile:
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
                app->connected_device = -1;
            }
            scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneWork);
            break;
        case OptionRename:
            scene_manager_next_scene(app->scene_manager, BadUsbSceneDeviceRename);
            break;
        case OptionRemove:
            bad_bt_devices_remove(&app->devices, app->options_device);
            if(app->connected_device == app->options_device) {
                app->connected_device = -1;
            } else if(app->connected_device > app->options_device) {
                app->connected_device--;
            }
            bad_bt_devices_save(&app->devices);
            scene_manager_previous_scene(app->scene_manager);
            break;
        case OptionUnpairProfile:
            // Unpairing works on the profile in use
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
                app->connected_device = -1;
            }
            scene_manager_next_scene(app->scene_manager, BadUsbSceneConfirmUnpair);
            break;
        default:
            break;
        }
    }

    return consumed;
}

void bad_usb_scene_device_options_on_exit(void* context) {
    BadUsbApp* app = context;
    submenu_reset(app->submenu);
}
