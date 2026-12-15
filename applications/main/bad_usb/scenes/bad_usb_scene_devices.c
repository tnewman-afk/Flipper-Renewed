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
        if(event.event == DevicesEventChoose) {
            if(app->options_profile != app->ble_profile) {
                bad_usb_profiles_select(app, app->options_profile);
                bad_usb_profiles_save(app);
                app->connected_device = -1;
            }
            // The script screen reopens BLE with this profile; the device reconnects to it
            scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneWork);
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
