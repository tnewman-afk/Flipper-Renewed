"""BadBT profile list: ids that never move, key files that keep their names, and the warning a
profile change gives about its paired devices."""
from host import exercise

exercise(r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "applications/main/bad_usb/helpers/bad_bt_profile_list.h"
#include "applications/main/bad_usb/helpers/bad_bt_devices.h"

static BadBtProfile make(uint8_t id, const char* label, uint8_t mac0) {
    BadBtProfile p = {.id = id, .bonding = true, .pairing = BadBtPairingPinYesNo};
    snprintf(p.label, sizeof p.label, "%s", label);
    snprintf(p.name, sizeof p.name, "%s", label);
    const uint8_t mac[6] = {mac0, 0xCA, 0x4F, 0x26, 0xE1, 0x80};
    memcpy(p.mac, mac, 6);
    return p;
}

int main(void) {
    char name[32];

    // Key files of the five earlier slots keep their names: no pairing moves on upgrade
    bad_bt_profile_keys_file(0, name, sizeof name); assert(!strcmp(name, ".bt_hid.keys"));
    bad_bt_profile_keys_file(1, name, sizeof name); assert(!strcmp(name, ".bt_hid.2.keys"));
    bad_bt_profile_keys_file(4, name, sizeof name); assert(!strcmp(name, ".bt_hid.5.keys"));
    bad_bt_profile_keys_file(31, name, sizeof name); assert(!strcmp(name, ".bt_hid.32.keys"));
    uint8_t id = 99;
    assert(bad_bt_profile_keys_file_id(".bt_hid.keys", &id) && id == 0);
    assert(bad_bt_profile_keys_file_id(".bt_hid.2.keys", &id) && id == 1);
    assert(bad_bt_profile_keys_file_id(".bt_hid.32.keys", &id) && id == 31);
    assert(!bad_bt_profile_keys_file_id(".bt_hid.1.keys", NULL));
    assert(!bad_bt_profile_keys_file_id(".bt_hid.02.keys", NULL));
    assert(!bad_bt_profile_keys_file_id(".bt_hid.2.keys.tmp", NULL));
    assert(!bad_bt_profile_keys_file_id(".bt_hid.257.keys", NULL));
    assert(!bad_bt_profile_keys_file_id(".bt_serial.keys", NULL));
    for(unsigned i = 0; i < 255; i++) {
        bad_bt_profile_keys_file(i, name, sizeof name);
        assert(bad_bt_profile_keys_file_id(name, &id) && id == i);
    }

    // Ids are stable: removing one leaves the others' ids (and so their keys) alone
    BadBtProfileList list = {0};
    BadBtProfile wifi = make(0, "Wifi", 0xD7), rsa = make(1, "Rsa", 0x41), d3 = make(2, "D", 0x42);
    assert(bad_bt_profile_list_add(&list, &wifi) == 0);
    assert(bad_bt_profile_list_add(&list, &rsa) == 1);
    assert(bad_bt_profile_list_add(&list, &d3) == 2);
    assert(bad_bt_profile_list_add(&list, &rsa) == -1); // id taken
    assert(bad_bt_profile_list_remove(&list, 1));
    assert(!bad_bt_profile_list_remove(&list, 1));
    assert(list.count == 2 && list.items[0].id == 0 && list.items[1].id == 2);
    assert(bad_bt_profile_list_find(&list, 2) == 1 && bad_bt_profile_list_find(&list, 1) == -1);

    // A new profile takes the lowest free id, and the list stops at its limit
    assert(bad_bt_profile_list_free_id(&list) == 1);
    for(uint8_t i = 0; list.count < BAD_BT_PROFILES_MAX; i++) {
        BadBtProfile p = make(bad_bt_profile_list_free_id(&list), "x", i);
        assert(bad_bt_profile_list_add(&list, &p) >= 0);
    }
    assert(bad_bt_profile_list_free_id(&list) == BAD_BT_PROFILE_ID_NONE);
    BadBtProfile extra = make(200, "extra", 1);
    assert(bad_bt_profile_list_add(&list, &extra) == -1);

    // MAC clashes are found, except with the profile itself
    memset(&list, 0, sizeof list);
    bad_bt_profile_list_add(&list, &wifi);
    bad_bt_profile_list_add(&list, &rsa);
    assert(bad_bt_profile_list_find_mac(&list, rsa.mac, BAD_BT_PROFILE_ID_NONE) == 1);
    assert(bad_bt_profile_list_find_mac(&list, rsa.mac, 1) == -1);

    // New MACs stay in the Flipper's family and differ by the random part
    const uint8_t flipper[6] = {0x41, 0xCA, 0x4F, 0x25, 0xE1, 0x80};
    uint8_t a[6], b[6];
    bad_bt_profile_new_mac(flipper, 0x1234, a);
    bad_bt_profile_new_mac(flipper, 0x1235, b);
    assert(memcmp(a, b, 6) && a[2] == 0x50 && !memcmp(a + 3, flipper + 3, 3));

    // Export file names
    bad_bt_profile_file_name("Work: PC/2", name, sizeof name); assert(!strcmp(name, "Work_ PC_2"));
    bad_bt_profile_file_name("..", name, sizeof name); assert(!strcmp(name, "Profile"));
    bad_bt_profile_file_name("", name, sizeof name); assert(!strcmp(name, "Profile"));

    // What each change does to paired devices
    char text[160];
    BadBtProfile after = rsa;
    strcpy(after.label, "Phone");
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeKeepsPairing);
    bad_bt_profile_change_text(&rsa, &after, text, sizeof text);
    assert(strstr(text, "stay paired") && strstr(text, "Only the name on this Flipper"));

    after = rsa;
    strcpy(after.name, "Keyboard");
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeKeepsPairing);
    bad_bt_profile_change_text(&rsa, &after, text, sizeof text);
    assert(strstr(text, "stay paired") && strstr(text, "old name"));

    after = rsa;
    after.mac[0] ^= 1;
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeUnpairs);
    bad_bt_profile_change_text(&rsa, &after, text, sizeof text);
    assert(strstr(text, "pair again") && !strstr(text, "stay paired"));

    // A MAC change wins over a name change made with it (Restore defaults)
    strcpy(after.name, "BadBT P2 Uenty");
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeUnpairs);

    after = rsa;
    after.bonding = false;
    bad_bt_profile_change_text(&rsa, &after, text, sizeof text);
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeKeepsPairing);
    assert(strstr(text, "stay paired") && strstr(text, "not remembered"));

    // PIN pairing turned on can make devices that paired without one pair again; other
    // pairing-mode changes keep them
    BadBtProfile just_works = rsa;
    just_works.pairing = BadBtPairingJustWorks;
    assert(bad_bt_profile_change_impact(&just_works, &rsa) == BadBtChangeMayAskToPair);
    assert(bad_bt_profile_change_impact(&rsa, &just_works) == BadBtChangeKeepsPairing);
    after = rsa;
    after.pairing = BadBtPairingPinShow;
    assert(bad_bt_profile_change_impact(&rsa, &after) == BadBtChangeKeepsPairing);
    bad_bt_profile_change_text(&just_works, &rsa, text, sizeof text);
    assert(strstr(text, "may ask to pair again"));

    // Texts fit the confirm screen's four lines
    BadBtProfile mac_change = rsa;
    mac_change.mac[0] ^= 1;
    bad_bt_profile_change_text(&rsa, &mac_change, text, sizeof text);
    assert(strlen(text) <= 100);

    // Imported devices keep their names and history; one already listed is replaced
    BadBtDevices devices = {0};
    BadBtDevice phone = {.address = {1, 2, 3, 4, 5, 6}, .profile = 7, .first_seen = 10,
                         .last_seen = 20, .connections = 3};
    strcpy(phone.name, "Thomas iPhone");
    assert(bad_bt_devices_add(&devices, &phone) == 0);
    phone.connections = 9;
    assert(bad_bt_devices_add(&devices, &phone) == 0 && devices.count == 1);
    assert(devices.devices[0].connections == 9 && !strcmp(devices.devices[0].name, "Thomas iPhone"));
    assert(bad_bt_devices_count_profile(&devices, 7) == 1);
    assert(bad_bt_devices_count_profile(&devices, 0) == 0);
    // Device numbering is not touched by imports
    assert(devices.next_number == 0);

    puts("badbt profiles ok");
    return 0;
}
""", "applications/main/bad_usb/helpers/bad_bt_profile_list.c",
     "applications/main/bad_usb/helpers/bad_bt_devices.c")
