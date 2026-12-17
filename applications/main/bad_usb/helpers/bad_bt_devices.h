#pragma once
/* The computers and phones each BadBT profile has connected to, kept on the SD card.
 * Profiles keep their own pairing keys, so a device belongs to the profile it paired with;
 * choosing a device therefore means choosing its profile. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BAD_BT_DEVICES_MAX      16
#define BAD_BT_DEVICE_NAME_LEN  24
#define BAD_BT_DEVICE_ADDR_SIZE 6

typedef struct {
    uint8_t address[BAD_BT_DEVICE_ADDR_SIZE]; /**< identity address, least significant byte first */
    uint8_t profile; /**< id of the BadBT profile it paired with */
    char name[BAD_BT_DEVICE_NAME_LEN];
    uint32_t first_seen; /**< UNIX seconds */
    uint32_t last_seen; /**< UNIX seconds */
    uint32_t connections;
} BadBtDevice;

typedef struct {
    BadBtDevice devices[BAD_BT_DEVICES_MAX];
    size_t count;
    uint32_t next_number; /**< for default names: Device 1, Device 2, ... */
} BadBtDevices;

/** Load from the SD card; a missing or unreadable file gives an empty list */
void bad_bt_devices_load(BadBtDevices* devices);

/** Save to the SD card through a temporary file */
bool bad_bt_devices_save(const BadBtDevices* devices);

/** Record a connection. A new device gets a default name; when the list is full the device
 *  seen longest ago makes room. Returns the device's index. */
size_t bad_bt_devices_seen(
    BadBtDevices* devices,
    uint8_t profile,
    const uint8_t address[BAD_BT_DEVICE_ADDR_SIZE],
    uint32_t now);

/** Index of the device with this address on this profile, or -1 */
int bad_bt_devices_find(
    const BadBtDevices* devices,
    uint8_t profile,
    const uint8_t address[BAD_BT_DEVICE_ADDR_SIZE]);

void bad_bt_devices_remove(BadBtDevices* devices, size_t index);

/** Add a known device with its name and history (an imported profile's devices); one already
 *  listed for that profile is replaced. Makes room like bad_bt_devices_seen. */
size_t bad_bt_devices_add(BadBtDevices* devices, const BadBtDevice* device);

/** Count the devices of a profile */
size_t bad_bt_devices_count_profile(const BadBtDevices* devices, uint8_t profile);

/** Forget every device of a profile, after its pairing was removed or its identity changed */
void bad_bt_devices_forget_profile(BadBtDevices* devices, uint8_t profile);

/** Devices of a profile, most recently connected first; returns how many were written */
size_t bad_bt_devices_of_profile(
    const BadBtDevices* devices,
    uint8_t profile,
    size_t* indices,
    size_t max);

/** "now", "5m", "3h", "2d", "6w" */
void bad_bt_devices_age(uint32_t then, uint32_t now, char* out, size_t size);

/* Hand-off from the Bluetooth thread, which reports the connection, to the app. */
void bad_bt_devices_note_connection(uint8_t profile);
bool bad_bt_devices_take_connection(uint8_t* profile, uint8_t address[BAD_BT_DEVICE_ADDR_SIZE]);
