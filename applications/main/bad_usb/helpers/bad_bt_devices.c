/* Device list logic. No storage or radio here, so it runs on the host too (tests/renewed). */
#include "bad_bt_devices.h"

#include <stdio.h>
#include <string.h>

int bad_bt_devices_find(
    const BadBtDevices* devices,
    uint8_t profile,
    const uint8_t address[BAD_BT_DEVICE_ADDR_SIZE]) {
    for(size_t i = 0; i < devices->count; i++) {
        const BadBtDevice* device = &devices->devices[i];
        if(device->profile == profile &&
           !memcmp(device->address, address, BAD_BT_DEVICE_ADDR_SIZE)) {
            return (int)i;
        }
    }
    return -1;
}

void bad_bt_devices_remove(BadBtDevices* devices, size_t index) {
    if(index >= devices->count) return;
    memmove(
        &devices->devices[index],
        &devices->devices[index + 1],
        (devices->count - index - 1) * sizeof(BadBtDevice));
    devices->count--;
}

static void bad_bt_devices_make_room(BadBtDevices* devices) {
    if(devices->count < BAD_BT_DEVICES_MAX) return;
    size_t oldest = 0;
    for(size_t i = 1; i < devices->count; i++) {
        if(devices->devices[i].last_seen < devices->devices[oldest].last_seen) oldest = i;
    }
    bad_bt_devices_remove(devices, oldest);
}

size_t bad_bt_devices_add(BadBtDevices* devices, const BadBtDevice* device) {
    int found = bad_bt_devices_find(devices, device->profile, device->address);
    if(found < 0) {
        bad_bt_devices_make_room(devices);
        found = (int)devices->count++;
    }
    devices->devices[found] = *device;
    devices->devices[found].name[sizeof(device->name) - 1] = '\0';
    return (size_t)found;
}

size_t bad_bt_devices_count_profile(const BadBtDevices* devices, uint8_t profile) {
    size_t n = 0;
    for(size_t i = 0; i < devices->count; i++) {
        if(devices->devices[i].profile == profile) n++;
    }
    return n;
}

size_t bad_bt_devices_seen(
    BadBtDevices* devices,
    uint8_t profile,
    const uint8_t address[BAD_BT_DEVICE_ADDR_SIZE],
    uint32_t now) {
    int found = bad_bt_devices_find(devices, profile, address);
    if(found < 0) {
        bad_bt_devices_make_room(devices);
        found = (int)devices->count++;
        BadBtDevice* device = &devices->devices[found];
        memset(device, 0, sizeof(*device));
        memcpy(device->address, address, BAD_BT_DEVICE_ADDR_SIZE);
        device->profile = profile;
        device->first_seen = now;
        snprintf(
            device->name, sizeof(device->name), "Device %lu", (unsigned long)++devices->next_number);
    }
    BadBtDevice* device = &devices->devices[found];
    device->last_seen = now;
    device->connections++;
    return (size_t)found;
}

void bad_bt_devices_forget_profile(BadBtDevices* devices, uint8_t profile) {
    for(size_t i = devices->count; i-- > 0;) {
        if(devices->devices[i].profile == profile) bad_bt_devices_remove(devices, i);
    }
}

size_t bad_bt_devices_of_profile(
    const BadBtDevices* devices,
    uint8_t profile,
    size_t* indices,
    size_t max) {
    size_t n = 0;
    for(size_t i = 0; i < devices->count; i++) {
        if(devices->devices[i].profile != profile) continue;
        // Insert keeping the most recent connection first
        size_t at = n < max ? n : max;
        while(at > 0 && devices->devices[indices[at - 1]].last_seen < devices->devices[i].last_seen) {
            if(at < max) indices[at] = indices[at - 1];
            at--;
        }
        if(at < max) indices[at] = i;
        if(n < max) n++;
    }
    return n;
}

void bad_bt_devices_age(uint32_t then, uint32_t now, char* out, size_t size) {
    const uint32_t age = now > then ? now - then : 0;
    if(age < 60) {
        snprintf(out, size, "now");
    } else if(age < 3600) {
        snprintf(out, size, "%lum", (unsigned long)(age / 60));
    } else if(age < 86400) {
        snprintf(out, size, "%luh", (unsigned long)(age / 3600));
    } else if(age < 86400 * 14) {
        snprintf(out, size, "%lud", (unsigned long)(age / 86400));
    } else {
        snprintf(out, size, "%luw", (unsigned long)(age / (86400 * 7)));
    }
}
