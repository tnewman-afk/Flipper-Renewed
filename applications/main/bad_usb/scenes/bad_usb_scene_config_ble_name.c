#include "../bad_usb_app_i.h"

enum TextInputResult {
    TextInputResultOk,
};

static void bad_usb_scene_config_ble_name_text_input_callback(void* context) {
    BadUsbApp* bad_usb = context;

    view_dispatcher_send_custom_event(bad_usb->view_dispatcher, TextInputResultOk);
}

void bad_usb_scene_config_ble_name_on_enter(void* context) {
    BadUsbApp* bad_usb = context;
    TextInput* text_input = bad_usb->text_input;

    strlcpy(
        bad_usb->ble_name_buf,
        bad_usb_profiles_active(bad_usb)->name,
        sizeof(bad_usb->ble_name_buf));
    text_input_set_header_text(text_input, "Name phones and PCs see");

    text_input_set_result_callback(
        text_input,
        bad_usb_scene_config_ble_name_text_input_callback,
        bad_usb,
        bad_usb->ble_name_buf,
        sizeof(bad_usb->ble_name_buf),
        true);

    view_dispatcher_switch_to_view(bad_usb->view_dispatcher, BadUsbAppViewTextInput);
}

bool bad_usb_scene_config_ble_name_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* bad_usb = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        const BadBtProfile* active = bad_usb_profiles_active(bad_usb);
        if(event.event == TextInputResultOk && strcmp(active->name, bad_usb->ble_name_buf)) {
            // Applied only from the confirm screen, which says what happens to paired devices
            bad_usb->pending = *active;
            strlcpy(bad_usb->pending.name, bad_usb->ble_name_buf, sizeof(bad_usb->pending.name));
            bad_bt_app_confirm(bad_usb, BadUsbConfirmBleName);
        } else {
            scene_manager_previous_scene(bad_usb->scene_manager);
        }
    }
    return consumed;
}

void bad_usb_scene_config_ble_name_on_exit(void* context) {
    BadUsbApp* bad_usb = context;
    TextInput* text_input = bad_usb->text_input;

    text_input_reset(text_input);
}
