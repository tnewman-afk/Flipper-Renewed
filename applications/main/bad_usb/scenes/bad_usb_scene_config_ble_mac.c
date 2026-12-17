#include "../bad_usb_app_i.h"

enum ByteInputResult {
    ByteInputResultOk,
};

static void reverse_mac_addr(uint8_t mac_addr[GAP_MAC_ADDR_SIZE]) {
    uint8_t tmp;
    for(size_t i = 0; i < GAP_MAC_ADDR_SIZE / 2; i++) {
        tmp = mac_addr[i];
        mac_addr[i] = mac_addr[GAP_MAC_ADDR_SIZE - 1 - i];
        mac_addr[GAP_MAC_ADDR_SIZE - 1 - i] = tmp;
    }
}

void bad_usb_scene_config_ble_mac_byte_input_callback(void* context) {
    BadUsbApp* bad_usb = context;

    view_dispatcher_send_custom_event(bad_usb->view_dispatcher, ByteInputResultOk);
}

void bad_usb_scene_config_ble_mac_on_enter(void* context) {
    BadUsbApp* bad_usb = context;
    ByteInput* byte_input = bad_usb->byte_input;

    memcpy(
        bad_usb->ble_mac_buf, bad_usb_profiles_active(bad_usb)->mac, sizeof(bad_usb->ble_mac_buf));
    reverse_mac_addr(bad_usb->ble_mac_buf);
    byte_input_set_header_text(byte_input, "MAC address");

    byte_input_set_result_callback(
        byte_input,
        bad_usb_scene_config_ble_mac_byte_input_callback,
        NULL,
        bad_usb,
        bad_usb->ble_mac_buf,
        sizeof(bad_usb->ble_mac_buf));

    view_dispatcher_switch_to_view(bad_usb->view_dispatcher, BadUsbAppViewByteInput);
}

bool bad_usb_scene_config_ble_mac_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* bad_usb = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        const BadBtProfile* active = bad_usb_profiles_active(bad_usb);
        reverse_mac_addr(bad_usb->ble_mac_buf);
        if(event.event == ByteInputResultOk &&
           memcmp(active->mac, bad_usb->ble_mac_buf, sizeof(bad_usb->ble_mac_buf))) {
            // A new MAC unpairs everything; the confirm screen says so before it happens
            bad_usb->pending = *active;
            memcpy(bad_usb->pending.mac, bad_usb->ble_mac_buf, sizeof(bad_usb->pending.mac));
            bad_bt_app_confirm(bad_usb, BadUsbConfirmMac);
        } else {
            scene_manager_previous_scene(bad_usb->scene_manager);
        }
    }
    return consumed;
}

void bad_usb_scene_config_ble_mac_on_exit(void* context) {
    BadUsbApp* bad_usb = context;
    ByteInput* byte_input = bad_usb->byte_input;

    byte_input_set_result_callback(byte_input, NULL, NULL, NULL, NULL, 0);
    byte_input_set_header_text(byte_input, "");
}
