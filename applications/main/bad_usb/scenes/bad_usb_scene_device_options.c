#include "../bad_usb_app_i.h"

/* Options for a row of the Devices list. Pairing keys belong to a profile as a whole, so
 * unpairing works on the profile; a single device can only leave the list. */

enum {
    OptionUseProfile,
    OptionRemote,
    OptionRename,
    OptionRemove,
    OptionRenameProfile,
    OptionExport,
    OptionUnpairProfile,
    OptionDeleteProfile,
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
        bad_usb_profiles_number(app, app->options_profile));
    submenu_add_item(
        submenu, label, OptionUseProfile, bad_usb_scene_device_options_callback, app);
    submenu_add_item(
        submenu, "BT Remote", OptionRemote, bad_usb_scene_device_options_callback, app);
    if(device) {
        submenu_add_item(
            submenu, "Rename device", OptionRename, bad_usb_scene_device_options_callback, app);
        submenu_add_item(
            submenu, "Remove from list", OptionRemove, bad_usb_scene_device_options_callback, app);
    } else {
        submenu_add_item(
            submenu,
            "Rename profile",
            OptionRenameProfile,
            bad_usb_scene_device_options_callback,
            app);
        submenu_add_item(
            submenu, "Export profile", OptionExport, bad_usb_scene_device_options_callback, app);
        submenu_add_item(
            submenu,
            "Unpair all devices",
            OptionUnpairProfile,
            bad_usb_scene_device_options_callback,
            app);
        submenu_add_item(
            submenu,
            "Delete profile",
            OptionDeleteProfile,
            bad_usb_scene_device_options_callback,
            app);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewSubmenu);
}

static void bad_usb_scene_device_options_export(BadUsbApp* app) {
    FuriString* path = furi_string_alloc();
    if(bad_usb_profiles_export(app, app->options_profile, path)) {
        // The file is named after the profile; the folder as qFlipper and the mobile app show it
        FuriString* text = furi_string_alloc_set(
            "Saved in apps_data/bad_kb/profiles. Copy it there on another Flipper and Import it.");
        bad_bt_app_message(app, "Exported", furi_string_get_cstr(text));
        furi_string_free(text);
    } else {
        bad_bt_app_message(app, "Not exported", "Could not write the file to the SD card.");
    }
    furi_string_free(path);
}

bool bad_usb_scene_device_options_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        switch(event.event) {
        case OptionRemote:
            bad_usb_profiles_select(app, app->options_profile);
            bad_usb_profiles_save(app);
            scene_manager_next_scene(app->scene_manager, BadUsbSceneRemote);
            break;
        case OptionUseProfile:
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
            }
            scene_manager_search_and_switch_to_previous_scene(
                app->scene_manager,
                scene_manager_has_previous_scene(app->scene_manager, BadUsbSceneWork) ?
                    BadUsbSceneWork : BadUsbSceneHome);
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
        case OptionRenameProfile:
            scene_manager_set_scene_state(app->scene_manager, BadUsbSceneProfileName, 1);
            scene_manager_next_scene(app->scene_manager, BadUsbSceneProfileName);
            break;
        case OptionExport:
            bad_usb_scene_device_options_export(app);
            break;
        case OptionUnpairProfile:
            // Unpairing works on the profile in use
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
            }
            scene_manager_next_scene(app->scene_manager, BadUsbSceneConfirmUnpair);
            break;
        case OptionDeleteProfile:
            if(app->profiles.count <= 1) {
                bad_bt_app_message(
                    app, "Can't delete", "This is the only profile. Make another one first.");
            } else {
                app->pending = *bad_usb_profiles_get(app, app->options_profile);
                bad_bt_app_confirm(app, BadUsbConfirmDelete);
            }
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
