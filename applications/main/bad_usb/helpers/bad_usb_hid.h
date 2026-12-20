#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <furi.h>
#include <furi_hal.h>

#include "ble_hid_ext_profile.h"

typedef enum {
    BadUsbHidInterfaceUsb,
    BadUsbHidInterfaceBle,
    BadUsbHidInterfaceMAX,
} BadUsbHidInterface;

typedef struct {
    BleProfileHidExtParams ble;
    uint8_t ble_profile; /* Zero-based persistent identity slot. */
    bool ble_swift_pair; /* Broadcast Windows Swift Pair while advertising. */
    FuriHalUsbHidConfig usb;
} BadUsbHidConfig;

typedef struct {
    void (*adjust_config)(BadUsbHidConfig* hid_cfg);
    void* (*init)(BadUsbHidConfig* hid_cfg);
    void (*deinit)(void* inst);
    void (*set_state_callback)(void* inst, HidStateCallback cb, void* context);
    bool (*is_connected)(void* inst);

    bool (*kb_press)(void* inst, uint16_t button);
    bool (*kb_release)(void* inst, uint16_t button);
    bool (*mouse_press)(void* inst, uint8_t button);
    bool (*mouse_release)(void* inst, uint8_t button);
    bool (*mouse_scroll)(void* inst, int8_t delta);
    bool (*mouse_move)(void* inst, int8_t dx, int8_t dy);
    bool (*consumer_press)(void* inst, uint16_t button);
    bool (*consumer_release)(void* inst, uint16_t button);
    bool (*release_all)(void* inst);
    uint8_t (*get_led_state)(void* inst);
} BadUsbHidApi;

const BadUsbHidApi* bad_usb_hid_get_interface(BadUsbHidInterface interface);

void bad_usb_hid_ble_remove_pairing(BadUsbHidConfig* hid_cfg);

#ifdef __cplusplus
}
#endif
