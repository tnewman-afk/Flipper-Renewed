#pragma once
#include "bad_usb_hid.h"

#define BAD_USB_BLE_PROFILE_COUNT 5

struct BadUsbApp;
void bad_usb_profiles_load(struct BadUsbApp* app);
bool bad_usb_profiles_save(struct BadUsbApp* app);
void bad_usb_profiles_select(struct BadUsbApp* app, uint8_t index);
void bad_usb_profile_keys_path(uint8_t index, char* path, size_t size);
