#include "../bad_usb_app_i.h"

enum {
    DeviceRenameDone,
};

static void bad_usb_scene_device_rename_callback(void* context) {
    BadUsbApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, DeviceRenameDone);
}

void bad_usb_scene_device_rename_on_enter(void* context) {
    BadUsbApp* app = context;
    TextInput* text_input = app->text_input;

    strlcpy(
        app->device_name_buf,
        app->devices.devices[app->options_device].name,
        sizeof(app->device_name_buf));
    text_input_set_header_text(text_input, "Name this device");
    text_input_set_result_callback(
        text_input,
        bad_usb_scene_device_rename_callback,
        app,
        app->device_name_buf,
        sizeof(app->device_name_buf),
        false);

    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewTextInput);
}

bool bad_usb_scene_device_rename_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom && event.event == DeviceRenameDone) {
        consumed = true;
        if(app->device_name_buf[0]) {
            strlcpy(
                app->devices.devices[app->options_device].name,
                app->device_name_buf,
                sizeof(app->devices.devices[app->options_device].name));
            bad_bt_devices_save(&app->devices);
        }
        // Back to the list, past the options menu
        scene_manager_search_and_switch_to_previous_scene(app->scene_manager, BadUsbSceneDevices);
    }

    return consumed;
}

void bad_usb_scene_device_rename_on_exit(void* context) {
    BadUsbApp* app = context;
    text_input_reset(app->text_input);
}
