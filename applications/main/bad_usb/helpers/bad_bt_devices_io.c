/* Device list storage, and the hand-off of a new connection from the Bluetooth thread. */
#include "bad_bt_devices.h"
#include "../bad_usb_app_i.h"

#include <furi.h>
#include <furi_hal_bt.h>
#include <flipper_format/flipper_format.h>
#include <storage/storage.h>

#define DEVICES_PATH    BAD_USB_APP_BASE_FOLDER "/.badbt.devices"
#define DEVICES_TYPE    "Flipper Renewed BadBT Devices"
#define DEVICES_VERSION 1

void bad_bt_devices_load(BadBtDevices* devices) {
    memset(devices, 0, sizeof(*devices));
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* text = furi_string_alloc();
    uint32_t version = 0;

    if(flipper_format_file_open_existing(file, DEVICES_PATH) &&
       flipper_format_read_header(file, text, &version) && version == DEVICES_VERSION &&
       furi_string_equal_str(text, DEVICES_TYPE)) {
        flipper_format_read_uint32(file, "Next number", &devices->next_number, 1);
        // Each device is a run of keys; reading continues from where the last one ended
        while(devices->count < BAD_BT_DEVICES_MAX) {
            BadBtDevice* device = &devices->devices[devices->count];
            uint32_t profile;
            if(!flipper_format_read_uint32(file, "Profile", &profile, 1)) break;
            if(!flipper_format_read_hex(file, "Address", device->address, sizeof(device->address)) ||
               !flipper_format_read_string(file, "Name", text) ||
               !flipper_format_read_uint32(file, "First seen", &device->first_seen, 1) ||
               !flipper_format_read_uint32(file, "Last seen", &device->last_seen, 1) ||
               !flipper_format_read_uint32(file, "Connections", &device->connections, 1)) {
                break;
            }
            if(profile >= BAD_USB_BLE_PROFILE_COUNT) continue;
            device->profile = profile;
            strlcpy(device->name, furi_string_get_cstr(text), sizeof(device->name));
            devices->count++;
        }
    }

    furi_string_free(text);
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
}

bool bad_bt_devices_save(const BadBtDevices* devices) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);

    bool ok = flipper_format_file_open_always(file, DEVICES_PATH ".tmp") &&
              flipper_format_write_header_cstr(file, DEVICES_TYPE, DEVICES_VERSION) &&
              flipper_format_write_uint32(file, "Next number", &devices->next_number, 1);
    for(size_t i = 0; ok && i < devices->count; i++) {
        const BadBtDevice* device = &devices->devices[i];
        uint32_t profile = device->profile;
        ok = flipper_format_write_comment_cstr(file, "") &&
             flipper_format_write_uint32(file, "Profile", &profile, 1) &&
             flipper_format_write_hex(file, "Address", device->address, sizeof(device->address)) &&
             flipper_format_write_string_cstr(file, "Name", device->name) &&
             flipper_format_write_uint32(file, "First seen", &device->first_seen, 1) &&
             flipper_format_write_uint32(file, "Last seen", &device->last_seen, 1) &&
             flipper_format_write_uint32(file, "Connections", &device->connections, 1);
    }
    ok = flipper_format_file_close(file) && ok;
    if(ok) ok = storage_common_rename(storage, DEVICES_PATH ".tmp", DEVICES_PATH) == FSE_OK;

    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

static struct {
    bool pending;
    uint8_t profile;
    uint8_t address[BAD_BT_DEVICE_ADDR_SIZE];
} bad_bt_connection;

// Called from the Bluetooth service thread when a host has connected and secured the link
void bad_bt_devices_note_connection(uint8_t profile) {
    GapPeer peer;
    if(!gap_get_peer(&peer)) return;
    // A private address that did not resolve changes on every connection: it names nobody
    if(peer.address_type == 1 && !peer.resolved && (peer.address[5] >> 6) == 0b01) return;
    FURI_CRITICAL_ENTER();
    memcpy(bad_bt_connection.address, peer.address, sizeof(bad_bt_connection.address));
    bad_bt_connection.profile = profile;
    bad_bt_connection.pending = true;
    FURI_CRITICAL_EXIT();
}

bool bad_bt_devices_take_connection(uint8_t* profile, uint8_t address[BAD_BT_DEVICE_ADDR_SIZE]) {
    bool pending;
    FURI_CRITICAL_ENTER();
    pending = bad_bt_connection.pending;
    if(pending) {
        *profile = bad_bt_connection.profile;
        memcpy(address, bad_bt_connection.address, BAD_BT_DEVICE_ADDR_SIZE);
        bad_bt_connection.pending = false;
    }
    FURI_CRITICAL_EXIT();
    return pending;
}
