/* Profile list logic. No storage or radio here, so it runs on the host too (tests/renewed). */
#include "bad_bt_profile_list.h"

#include <stdio.h>
#include <string.h>

int bad_bt_profile_list_find(const BadBtProfileList* list, uint8_t id) {
    for(size_t i = 0; i < list->count; i++) {
        if(list->items[i].id == id) return (int)i;
    }
    return -1;
}

uint8_t bad_bt_profile_list_free_id(const BadBtProfileList* list) {
    if(list->count >= BAD_BT_PROFILES_MAX) return BAD_BT_PROFILE_ID_NONE;
    for(uint8_t id = 0; id < BAD_BT_PROFILE_ID_NONE; id++) {
        if(bad_bt_profile_list_find(list, id) < 0) return id;
    }
    return BAD_BT_PROFILE_ID_NONE;
}

int bad_bt_profile_list_add(BadBtProfileList* list, const BadBtProfile* profile) {
    if(list->count >= BAD_BT_PROFILES_MAX || profile->id == BAD_BT_PROFILE_ID_NONE ||
       bad_bt_profile_list_find(list, profile->id) >= 0) {
        return -1;
    }
    list->items[list->count] = *profile;
    return (int)list->count++;
}

bool bad_bt_profile_list_remove(BadBtProfileList* list, uint8_t id) {
    const int index = bad_bt_profile_list_find(list, id);
    if(index < 0) return false;
    memmove(
        &list->items[index],
        &list->items[index + 1],
        (list->count - index - 1) * sizeof(BadBtProfile));
    list->count--;
    return true;
}

int bad_bt_profile_list_find_mac(
    const BadBtProfileList* list,
    const uint8_t mac[BAD_BT_PROFILE_MAC_SIZE],
    uint8_t except_id) {
    for(size_t i = 0; i < list->count; i++) {
        if(list->items[i].id != except_id &&
           !memcmp(list->items[i].mac, mac, BAD_BT_PROFILE_MAC_SIZE)) {
            return (int)i;
        }
    }
    return -1;
}

void bad_bt_profile_keys_file(uint8_t id, char* out, size_t size) {
    // The first five match the slots of earlier firmware, so their keys never move
    if(id == 0) {
        snprintf(out, size, ".bt_hid.keys");
    } else {
        snprintf(out, size, ".bt_hid.%u.keys", (unsigned)id + 1);
    }
}

bool bad_bt_profile_keys_file_id(const char* name, uint8_t* id) {
    if(!strcmp(name, ".bt_hid.keys")) {
        if(id) *id = 0;
        return true;
    }
    unsigned number;
    char tail[8];
    if(sscanf(name, ".bt_hid.%u.%7s", &number, tail) != 2 || strcmp(tail, "keys")) return false;
    if(number < 2 || number > BAD_BT_PROFILE_ID_NONE) return false;
    char check[24];
    bad_bt_profile_keys_file((uint8_t)(number - 1), check, sizeof(check));
    if(strcmp(check, name)) return false; // no leading zeros, nothing after .keys
    if(id) *id = (uint8_t)(number - 1);
    return true;
}

void bad_bt_profile_new_mac(
    const uint8_t flipper_mac[BAD_BT_PROFILE_MAC_SIZE],
    uint16_t random,
    uint8_t out[BAD_BT_PROFILE_MAC_SIZE]) {
    // Same family as the default BadBT address (see hid_ble_adjust_config), so it still reads
    // as this Flipper's, with the two low bytes picked at random
    memcpy(out, flipper_mac, BAD_BT_PROFILE_MAC_SIZE);
    out[2]++;
    out[0] ^= 0x02 ^ (uint8_t)random;
    out[1] ^= (uint8_t)(random >> 8);
}

void bad_bt_profile_file_name(const char* label, char* out, size_t size) {
    if(!size) return;
    size_t n = 0;
    for(const char* c = label; *c && n + 1 < size; c++) {
        const unsigned char ch = (unsigned char)*c;
        out[n++] = (ch < 0x20 || strchr("\\/:*?\"<>|", ch)) ? '_' : (char)ch;
    }
    // Names that are empty or only dots would be no file at all
    bool dots = true;
    for(size_t i = 0; i < n; i++) {
        if(out[i] != '.' && out[i] != ' ') dots = false;
    }
    if(dots) {
        snprintf(out, size, "Profile");
        return;
    }
    out[n] = '\0';
}

BadBtChangeImpact bad_bt_profile_change_impact(const BadBtProfile* before, const BadBtProfile* after) {
    if(memcmp(before->mac, after->mac, BAD_BT_PROFILE_MAC_SIZE)) return BadBtChangeUnpairs;
    if(before->pairing == BadBtPairingJustWorks && after->pairing != BadBtPairingJustWorks) {
        return BadBtChangeMayAskToPair;
    }
    return BadBtChangeKeepsPairing;
}

void bad_bt_profile_change_text(
    const BadBtProfile* before,
    const BadBtProfile* after,
    char* out,
    size_t size) {
    switch(bad_bt_profile_change_impact(before, after)) {
    case BadBtChangeUnpairs:
        snprintf(
            out,
            size,
            "New MAC, new device: every phone or PC paired with it must forget it and pair "
            "again.");
        return;
    case BadBtChangeMayAskToPair:
        snprintf(
            out,
            size,
            "Devices stay paired, but ones that paired without a PIN may ask to pair again.");
        return;
    case BadBtChangeKeepsPairing:
        break;
    }
    if(strcmp(before->name, after->name)) {
        snprintf(
            out,
            size,
            "Paired devices stay paired. Some keep showing the old name until they reconnect.");
    } else if(before->bonding && !after->bonding) {
        snprintf(
            out,
            size,
            "Paired devices stay paired. Devices that pair while this is OFF are not remembered.");
    } else if(strcmp(before->label, after->label)) {
        snprintf(
            out,
            size,
            "Only the name on this Flipper changes. All paired devices stay paired.");
    } else {
        snprintf(out, size, "Paired devices stay paired.");
    }
}
