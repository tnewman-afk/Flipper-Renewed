#include "bad_usb_profiles.h"
#include "../bad_usb_app_i.h"
#include <flipper_format/flipper_format.h>
#include <storage/storage.h>

#define PROFILE_PATH BAD_USB_APP_BASE_FOLDER "/.badkb.profiles"
#define PROFILE_TYPE "Momentum Pro BadKB Profiles"

void bad_usb_profile_keys_path(uint8_t index, char* path, size_t size) {
    if(index == 0) {
        snprintf(path, size, APP_DATA_PATH(".bt_hid.keys"));
    } else {
        snprintf(path, size, APP_DATA_PATH(".bt_hid.%u.keys"), index + 1);
    }
}

void bad_usb_profiles_load(BadUsbApp* app) {
    app->ble_profile = 0;
    app->ble_profiles[0] = app->user_hid_cfg.ble;
    // Profile 1 preserves the upstream identity and existing bond file.
    for(uint8_t i = 1; i < BAD_USB_BLE_PROFILE_COUNT; i++) {
        BadUsbHidConfig cfg = {0};
        cfg.ble_profile = i;
        cfg.ble.bonding = true;
        cfg.ble.pairing = GapPairingPinCodeVerifyYesNo;
        bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->adjust_config(&cfg);

        app->ble_profiles[i] = cfg.ble;
    }
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* value = furi_string_alloc();
    uint32_t version = 0;
    if(flipper_format_file_open_existing(file, PROFILE_PATH) &&
       flipper_format_read_header(file, value, &version) && version == 1 &&
       strcmp(furi_string_get_cstr(value), PROFILE_TYPE) == 0) {
        uint32_t active = 0;
        if(flipper_format_read_uint32(file, "active", &active, 1) &&
           active < BAD_USB_BLE_PROFILE_COUNT)
            app->ble_profile = active;
        for(uint8_t i = 0; i < BAD_USB_BLE_PROFILE_COUNT; i++) {
            char key[32];
            BleProfileHidExtParams* cfg = &app->ble_profiles[i];
            snprintf(key, sizeof(key), "p%u_name", i + 1);
            flipper_format_rewind(file);
            if(flipper_format_read_string(file, key, value))
                strlcpy(cfg->name, furi_string_get_cstr(value), sizeof(cfg->name));
            snprintf(key, sizeof(key), "p%u_mac", i + 1);
            flipper_format_rewind(file);
            uint8_t mac[sizeof(cfg->mac)];
            if(flipper_format_read_hex(file, key, mac, sizeof(mac)))
                memcpy(cfg->mac, mac, sizeof(mac));
            snprintf(key, sizeof(key), "p%u_bonding", i + 1);
            flipper_format_rewind(file);
            bool bonding;
            if(flipper_format_read_bool(file, key, &bonding, 1)) cfg->bonding = bonding;
            snprintf(key, sizeof(key), "p%u_pairing", i + 1);
            flipper_format_rewind(file);
            uint32_t pairing = cfg->pairing;
            if(flipper_format_read_uint32(file, key, &pairing, 1) && pairing < GapPairingCount)
                cfg->pairing = pairing;
        }
    }
    app->user_hid_cfg.ble = app->ble_profiles[app->ble_profile];
    app->user_hid_cfg.ble_profile = app->ble_profile;
    furi_string_free(value);
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
}

bool bad_usb_profiles_save(BadUsbApp* app) {
    app->ble_profiles[app->ble_profile] = app->user_hid_cfg.ble;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    // Write a complete temporary file before replacing the previous settings.
    bool ok = flipper_format_file_open_always(file, PROFILE_PATH ".tmp");
    uint32_t active = app->ble_profile;
    ok = ok && flipper_format_write_header_cstr(file, PROFILE_TYPE, 1) &&
         flipper_format_write_uint32(file, "active", &active, 1);
    for(uint8_t i = 0; ok && i < BAD_USB_BLE_PROFILE_COUNT; i++) {
        char key[32];
        BleProfileHidExtParams* cfg = &app->ble_profiles[i];
        snprintf(key, sizeof(key), "p%u_name", i + 1);
        ok = flipper_format_write_string_cstr(file, key, cfg->name);
        snprintf(key, sizeof(key), "p%u_mac", i + 1);
        ok = ok && flipper_format_write_hex(file, key, cfg->mac, sizeof(cfg->mac));
        snprintf(key, sizeof(key), "p%u_bonding", i + 1);
        ok = ok && flipper_format_write_bool(file, key, &cfg->bonding, 1);
        snprintf(key, sizeof(key), "p%u_pairing", i + 1);
        uint32_t pairing = cfg->pairing;
        ok = ok && flipper_format_write_uint32(file, key, &pairing, 1);
    }
    bool closed = flipper_format_file_close(file);
    ok = ok && closed;
    if(ok) ok = storage_common_rename(storage, PROFILE_PATH ".tmp", PROFILE_PATH) == FSE_OK;
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

void bad_usb_profiles_select(BadUsbApp* app, uint8_t index) {
    if(index >= BAD_USB_BLE_PROFILE_COUNT || index == app->ble_profile) return;
    app->ble_profiles[app->ble_profile] = app->user_hid_cfg.ble;
    app->ble_profile = index;
    app->user_hid_cfg.ble = app->ble_profiles[index];
    app->user_hid_cfg.ble_profile = index;
    app->script_hid_cfg.ble = app->user_hid_cfg.ble;
    app->script_hid_cfg.ble_profile = index;
    bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->adjust_config(&app->script_hid_cfg);
}
