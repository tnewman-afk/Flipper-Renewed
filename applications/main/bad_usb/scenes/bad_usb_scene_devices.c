#include "../bad_usb_app_i.h"

/* Every profile and the devices it has paired with. OK uses the profile of the row, so
 * picking a computer or phone switches to the profile that already knows it. */

enum {
    DevicesEventChoose = 0x100,
    DevicesEventOptions = 0x200,
};

static void bad_usb_scene_devices_callback(
    BadBtDevicesAction action,
    uint8_t profile,
    int device,
    void* context) {
    BadUsbApp* app = context;
    app->options_profile = profile;
    app->options_device = device;
    view_dispatcher_send_custom_event(
        app->view_dispatcher,
        action == BadBtDevicesActionChoose ? DevicesEventChoose : DevicesEventOptions);
}

// Pick an exported profile file and add it
static void bad_usb_scene_devices_import(BadUsbApp* app) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_simply_mkdir(storage, EXT_PATH("apps_data"));
    storage_simply_mkdir(storage, EXT_PATH("apps_data/bad_kb"));
    storage_simply_mkdir(storage, BAD_BT_PROFILE_EXPORT_FOLDER);
    furi_record_close(RECORD_STORAGE);

    DialogsFileBrowserOptions options;
    dialog_file_browser_set_basic_options(&options, BAD_BT_PROFILE_EXPORT_EXT, NULL);
    options.base_path = BAD_BT_PROFILE_EXPORT_FOLDER;
    options.hide_ext = true;
    FuriString* path = furi_string_alloc_set(BAD_BT_PROFILE_EXPORT_FOLDER);
    if(dialog_file_browser_show(app->dialogs, path, path, &options)) {
        FuriString* message = furi_string_alloc();
        const bool ok = bad_usb_profiles_import(app, furi_string_get_cstr(path), message);
        bad_bt_app_update_devices_view(app);
        bad_bt_app_message(app, ok ? "Imported" : "Not imported", furi_string_get_cstr(message));
        furi_string_free(message);
    }
    furi_string_free(path);
}

void bad_usb_scene_devices_on_enter(void* context) {
    BadUsbApp* app = context;
    bad_bt_devices_view_set_callback(app->devices_view, bad_usb_scene_devices_callback, app);
    bad_bt_app_update_devices_view(app);
    if(scene_manager_get_scene_state(app->scene_manager, BadUsbSceneDevices) == 0) {
        // First time in: start on the profile in use and its linked device, if any
        bad_bt_devices_view_select(app->devices_view, app->ble_profile, app->connected_device);
        scene_manager_set_scene_state(app->scene_manager, BadUsbSceneDevices, 1);
    }
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewDevices);
}

bool bad_usb_scene_devices_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        if(app->options_device == BAD_BT_ROW_NEW_PROFILE) {
            scene_manager_set_scene_state(app->scene_manager, BadUsbSceneProfileName, 0);
            scene_manager_next_scene(app->scene_manager, BadUsbSceneProfileName);
        } else if(app->options_device == BAD_BT_ROW_IMPORT) {
            bad_usb_scene_devices_import(app);
        } else if(event.event == DevicesEventChoose) {
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
                app->connected_device = -1;
            }
            // Return to the screen that opened the profile manager.
            scene_manager_search_and_switch_to_previous_scene(
                app->scene_manager,
                scene_manager_has_previous_scene(app->scene_manager, BadUsbSceneWork) ?
                    BadUsbSceneWork : BadUsbSceneHome);
        } else if(event.event == DevicesEventOptions) {
            scene_manager_next_scene(app->scene_manager, BadUsbSceneDeviceOptions);
        }
    } else if(event.type == SceneManagerEventTypeTick) {
        if(bad_bt_app_take_connection(app)) bad_bt_app_update_devices_view(app);
    } else if(event.type == SceneManagerEventTypeBack) {
        scene_manager_set_scene_state(app->scene_manager, BadUsbSceneDevices, 0);
    }

    return consumed;
}

void bad_usb_scene_devices_on_exit(void* context) {
    BadUsbApp* app = context;
    bad_bt_devices_view_set_callback(app->devices_view, NULL, NULL);
}
