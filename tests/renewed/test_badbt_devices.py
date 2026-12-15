"""BadBT device list: identity per profile, default names, eviction, ordering and ages."""
from host import exercise

exercise(r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "applications/main/bad_usb/helpers/bad_bt_devices.h"

static const uint8_t A[6] = {1, 2, 3, 4, 5, 6}, B[6] = {6, 5, 4, 3, 2, 1};

int main(void) {
    BadBtDevices d = {0};

    // A device is one entry per profile however often it connects
    assert(bad_bt_devices_seen(&d, 0, A, 100) == 0);
    assert(bad_bt_devices_seen(&d, 0, A, 200) == 0);
    assert(d.count == 1 && d.devices[0].connections == 2);
    assert(d.devices[0].first_seen == 100 && d.devices[0].last_seen == 200);
    assert(!strcmp(d.devices[0].name, "Device 1"));

    // The same computer paired with another profile is another entry: different keys
    assert(bad_bt_devices_seen(&d, 3, A, 300) == 1);
    assert(bad_bt_devices_find(&d, 3, A) == 1 && bad_bt_devices_find(&d, 2, A) == -1);
    assert(!strcmp(d.devices[1].name, "Device 2"));

    // Newest first within a profile, and the cap is honoured
    bad_bt_devices_seen(&d, 0, B, 150);
    size_t idx[4];
    assert(bad_bt_devices_of_profile(&d, 0, idx, 4) == 2);
    assert(idx[0] == 0 && idx[1] == 2);
    assert(bad_bt_devices_of_profile(&d, 0, idx, 1) == 1 && idx[0] == 0);
    bad_bt_devices_seen(&d, 0, B, 999);
    assert(bad_bt_devices_of_profile(&d, 0, idx, 1) == 1 && idx[0] == 2);

    // Forgetting a profile leaves the others alone
    bad_bt_devices_forget_profile(&d, 0);
    assert(d.count == 1 && d.devices[0].profile == 3);

    // A full list makes room by dropping the device seen longest ago; names keep counting
    memset(&d, 0, sizeof(d));
    for(uint8_t i = 0; i < BAD_BT_DEVICES_MAX; i++) {
        uint8_t addr[6] = {i, 0, 0, 0, 0, 0};
        bad_bt_devices_seen(&d, i % 5, addr, 1000 + i);
    }
    uint8_t oldest[6] = {0}, fresh[6] = {0xEE};
    assert(d.count == BAD_BT_DEVICES_MAX && bad_bt_devices_find(&d, 0, oldest) == 0);
    bad_bt_devices_seen(&d, 1, fresh, 5000);
    assert(d.count == BAD_BT_DEVICES_MAX && bad_bt_devices_find(&d, 0, oldest) == -1);
    assert(!strcmp(d.devices[bad_bt_devices_find(&d, 1, fresh)].name, "Device 17"));

    // Removing shifts later entries down
    int before = bad_bt_devices_find(&d, 1, fresh);
    bad_bt_devices_remove(&d, 0);
    assert(bad_bt_devices_find(&d, 1, fresh) == before - 1);
    bad_bt_devices_remove(&d, 99);
    assert(d.count == BAD_BT_DEVICES_MAX - 1);

    // Ages read at a glance, and a clock that went backwards says now
    char s[8];
    bad_bt_devices_age(100, 130, s, sizeof s); assert(!strcmp(s, "now"));
    bad_bt_devices_age(0, 300, s, sizeof s); assert(!strcmp(s, "5m"));
    bad_bt_devices_age(0, 3 * 3600, s, sizeof s); assert(!strcmp(s, "3h"));
    bad_bt_devices_age(0, 2 * 86400, s, sizeof s); assert(!strcmp(s, "2d"));
    bad_bt_devices_age(0, 40 * 86400, s, sizeof s); assert(!strcmp(s, "5w"));
    bad_bt_devices_age(500, 100, s, sizeof s); assert(!strcmp(s, "now"));

    puts("badbt devices ok");
    return 0;
}
""", "applications/main/bad_usb/helpers/bad_bt_devices.c")
