#include "bad_usb_profiles.h"
#include "../bad_usb_app_i.h"

#include <flipper_format/flipper_format.h>
#include <furi_hal_random.h>
#include <furi_hal_version.h>
#include <storage/storage.h>

#define TAG "BadBtProfiles"

#define PROFILES_PATH    BAD_USB_APP_BASE_FOLDER "/.badbt.profiles"
#define PROFILES_TYPE    "Flipper Renewed BadBT Profiles"
#define PROFILES_VERSION 1

// Five fixed slots of earlier firmware; read once, never written again
#define SLOTS_PATH    BAD_USB_APP_BASE_FOLDER "/.badkb.profiles"
#define SLOTS_TYPE    "Momentum Pro BadKB Profiles"
#define SLOTS_VERSION 1
#define SLOTS_COUNT   5

#define EXPORT_TYPE    "Flipper Renewed BadBT Profile"
#define EXPORT_VERSION 1
#define KEYS_MAX       4096 // a key file is the radio's bond store, about 1 KB
#define KEYS_LINE      32

_Static_assert(BAD_BT_PROFILE_NAME_LEN == FURI_HAL_BT_ADV_NAME_LENGTH, "Name length");
_Static_assert(BAD_BT_PROFILE_MAC_SIZE == GAP_MAC_ADDR_SIZE, "MAC size");
_Static_assert(
    (int)BadBtPairingJustWorks == (int)GapPairingNone &&
        (int)BadBtPairingPinShow == (int)GapPairingPinCodeShow &&
        (int)BadBtPairingPinYesNo == (int)GapPairingPinCodeVerifyYesNo &&
        (int)BadBtPairingCount == (int)GapPairingCount,
    "Pairing values");

void bad_usb_profile_keys_path(uint8_t id, char* path, size_t size) {
    char name[24];
    bad_bt_profile_keys_file(id, name, sizeof(name));
    snprintf(path, size, APP_DATA_PATH("%s"), name);
}

void bad_usb_profile_to_ble(const BadBtProfile* profile, BleProfileHidExtParams* ble) {
    strlcpy(ble->name, profile->name, sizeof(ble->name));
    memcpy(ble->mac, profile->mac, sizeof(ble->mac));
    ble->bonding = profile->bonding;
    ble->pairing = profile->pairing;
}

void bad_usb_profile_from_ble(BadBtProfile* profile, const BleProfileHidExtParams* ble) {
    strlcpy(profile->name, ble->name, sizeof(profile->name));
    memcpy(profile->mac, ble->mac, sizeof(profile->mac));
    profile->bonding = ble->bonding;
    profile->pairing = ble->pairing < GapPairingCount ? ble->pairing : GapPairingPinCodeVerifyYesNo;
}

// Fill in the name and MAC the radio would derive for this id, so that from now on the stored
// values are the identity and the profile's place in the list never matters
static void profile_materialise(BadBtProfile* profile) {
    BadUsbHidConfig cfg = {0};
    cfg.ble_profile = profile->id;
    bad_usb_profile_to_ble(profile, &cfg.ble);
    bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->adjust_config(&cfg);
    bad_usb_profile_from_ble(profile, &cfg.ble);
    if(!profile->label[0]) strlcpy(profile->label, profile->name, sizeof(profile->label));
}

// The profile in use is edited through user_hid_cfg; copy those edits into the list
static void profiles_sync(BadUsbApp* app) {
    const int index = bad_bt_profile_list_find(&app->profiles, app->ble_profile);
    if(index >= 0) bad_usb_profile_from_ble(&app->profiles.items[index], &app->user_hid_cfg.ble);
}

BadBtProfile* bad_usb_profiles_get(BadUsbApp* app, uint8_t id) {
    profiles_sync(app);
    const int index = bad_bt_profile_list_find(&app->profiles, id);
    return index < 0 ? NULL : &app->profiles.items[index];
}

BadBtProfile* bad_usb_profiles_active(BadUsbApp* app) {
    return bad_usb_profiles_get(app, app->ble_profile);
}

uint8_t bad_usb_profiles_number(BadUsbApp* app, uint8_t id) {
    const int index = bad_bt_profile_list_find(&app->profiles, id);
    return index < 0 ? 0 : index + 1;
}

typedef enum {
    ProfilesMissing,
    ProfilesRead,
    ProfilesDamaged,
} ProfilesState;

static ProfilesState profiles_read(Storage* storage, BadBtProfileList* list, uint32_t* active) {
    if(!storage_file_exists(storage, PROFILES_PATH)) return ProfilesMissing;
    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* text = furi_string_alloc();
    uint32_t version = 0;
    ProfilesState state = ProfilesDamaged;

    if(flipper_format_file_open_existing(file, PROFILES_PATH) &&
       flipper_format_read_header(file, text, &version) && version == PROFILES_VERSION &&
       furi_string_equal_str(text, PROFILES_TYPE) &&
       flipper_format_read_uint32(file, "Active", active, 1)) {
        state = ProfilesRead;
        // Each profile is a run of keys; reading continues from where the last one ended
        while(list->count < BAD_BT_PROFILES_MAX) {
            BadBtProfile profile = {0};
            uint32_t id = 0, pairing = 0;
            if(!flipper_format_read_uint32(file, "Id", &id, 1)) break;
            if(!flipper_format_read_string(file, "Label", text)) {
                state = ProfilesDamaged;
                break;
            }
            strlcpy(profile.label, furi_string_get_cstr(text), sizeof(profile.label));
            if(!flipper_format_read_string(file, "Name", text) ||
               !flipper_format_read_hex(file, "MAC", profile.mac, sizeof(profile.mac)) ||
               !flipper_format_read_bool(file, "Bonding", &profile.bonding, 1) ||
               !flipper_format_read_uint32(file, "Pairing", &pairing, 1) ||
               id >= BAD_BT_PROFILE_ID_NONE || pairing >= BadBtPairingCount) {
                state = ProfilesDamaged;
                break;
            }
            strlcpy(profile.name, furi_string_get_cstr(text), sizeof(profile.name));
            profile.id = id;
            profile.pairing = pairing;
            if(bad_bt_profile_list_add(list, &profile) < 0) state = ProfilesDamaged;
        }
    }

    // Optional trailing field in profile order. Old readers stop at the last Id.
    uint8_t shortcuts[BAD_BT_PROFILES_MAX];
    if(state == ProfilesRead && list->count && flipper_format_rewind(file) &&
       flipper_format_read_hex(file, "RemoteShortcuts", shortcuts, list->count)) {
        for(size_t i = 0; i < list->count; ++i) list->items[i].shortcut = shortcuts[i];
    }
    // Separate optional records use stable profile IDs, independent of list order.
    uint8_t pad[1 + sizeof(BadBtMappings)];
    if(state == ProfilesRead && flipper_format_rewind(file)) {
        for(size_t i = 0; i < list->count; ++i) {
            if(!flipper_format_read_hex(file, "ButtonMapV1", pad, sizeof(pad))) break;
            int pos = bad_bt_profile_list_find(list, pad[0]);
            if(pos >= 0) memcpy(&list->items[pos].mappings, pad + 1, sizeof(BadBtMappings));
        }
    }
    furi_string_free(text);
    flipper_format_free(file);
    return state;
}

static bool profiles_write(Storage* storage, const BadBtProfileList* list, uint8_t active) {
    FlipperFormat* file = flipper_format_file_alloc(storage);
    // A complete temporary file replaces the previous list only once it is written
    uint32_t value = active;
    bool ok = flipper_format_file_open_always(file, PROFILES_PATH ".tmp") &&
              flipper_format_write_header_cstr(file, PROFILES_TYPE, PROFILES_VERSION) &&
              flipper_format_write_comment_cstr(
                  file, "Pairing keys: /ext/apps_data/bad_kb/.bt_hid.keys for Id 0,") &&
              flipper_format_write_comment_cstr(file, ".bt_hid.<Id + 1>.keys for the rest") &&
              flipper_format_write_uint32(file, "Active", &value, 1);
    for(size_t i = 0; ok && i < list->count; i++) {
        const BadBtProfile* profile = &list->items[i];
        uint32_t id = profile->id;
        uint32_t pairing = profile->pairing;
        ok = flipper_format_write_comment_cstr(file, "") &&
             flipper_format_write_uint32(file, "Id", &id, 1) &&
             flipper_format_write_string_cstr(file, "Label", profile->label) &&
             flipper_format_write_string_cstr(file, "Name", profile->name) &&
             flipper_format_write_hex(file, "MAC", profile->mac, sizeof(profile->mac)) &&
             flipper_format_write_bool(file, "Bonding", &profile->bonding, 1) &&
             flipper_format_write_uint32(file, "Pairing", &pairing, 1);
    }
    if(ok && list->count) {
        uint8_t shortcuts[BAD_BT_PROFILES_MAX];
        for(size_t i = 0; i < list->count; ++i) shortcuts[i] = list->items[i].shortcut;
        ok = flipper_format_write_hex(file, "RemoteShortcuts", shortcuts, list->count);
    }
    _Static_assert(sizeof(BadBtMappings) == 16, "ButtonMapV1 format");
    for(size_t i = 0; ok && i < list->count; ++i) {
        uint8_t pad[1 + sizeof(BadBtMappings)] = {list->items[i].id};
        memcpy(pad + 1, &list->items[i].mappings, sizeof(BadBtMappings));
        ok = flipper_format_write_hex(file, "ButtonMapV1", pad, sizeof(pad));
    }
    ok = flipper_format_file_close(file) && ok;
    flipper_format_free(file);
    if(ok) ok = storage_common_rename(storage, PROFILES_PATH ".tmp", PROFILES_PATH) == FSE_OK;
    if(!ok) FURI_LOG_E(TAG, "Saving profiles failed");
    return ok;
}

// The five slots exactly as the earlier firmware built them: slot 1 from the BadUSB settings,
// the others from defaults, then whatever .badkb.profiles says
static void profiles_migrate(BadUsbApp* app, Storage* storage, uint32_t* active) {
    BadBtProfile slots[SLOTS_COUNT] = {0};
    bool used[SLOTS_COUNT] = {true};
    for(uint8_t i = 0; i < SLOTS_COUNT; i++) {
        slots[i].id = i;
        slots[i].bonding = true;
        slots[i].pairing = BadBtPairingPinYesNo;
    }
    bad_usb_profile_from_ble(&slots[0], &app->user_hid_cfg.ble);
    *active = 0;

    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* value = furi_string_alloc();
    uint32_t version = 0;
    if(flipper_format_file_open_existing(file, SLOTS_PATH) &&
       flipper_format_read_header(file, value, &version) && version == SLOTS_VERSION &&
       furi_string_equal_str(value, SLOTS_TYPE)) {
        FURI_LOG_I(TAG, "Bringing over the five profile slots");
        // Every slot was saved, so every slot is kept, pairings or not
        for(uint8_t i = 0; i < SLOTS_COUNT; i++) {
            used[i] = true;
        }
        uint32_t slot = 0;
        if(flipper_format_read_uint32(file, "active", &slot, 1) && slot < SLOTS_COUNT) {
            *active = slot;
        }
        for(uint8_t i = 0; i < SLOTS_COUNT; i++) {
            char key[24];
            BadBtProfile* profile = &slots[i];
            snprintf(key, sizeof(key), "p%u_name", i + 1);
            flipper_format_rewind(file);
            if(flipper_format_read_string(file, key, value)) {
                strlcpy(profile->name, furi_string_get_cstr(value), sizeof(profile->name));
            }
            snprintf(key, sizeof(key), "p%u_mac", i + 1);
            flipper_format_rewind(file);
            uint8_t mac[BAD_BT_PROFILE_MAC_SIZE];
            if(flipper_format_read_hex(file, key, mac, sizeof(mac))) {
                memcpy(profile->mac, mac, sizeof(mac));
            }
            snprintf(key, sizeof(key), "p%u_bonding", i + 1);
            flipper_format_rewind(file);
            bool bonding;
            if(flipper_format_read_bool(file, key, &bonding, 1)) profile->bonding = bonding;
            snprintf(key, sizeof(key), "p%u_pairing", i + 1);
            flipper_format_rewind(file);
            uint32_t pairing;
            if(flipper_format_read_uint32(file, key, &pairing, 1) &&
               pairing < BadBtPairingCount) {
                profile->pairing = pairing;
            }
        }
    } else {
        // Never saved: keep slot 1, and any other slot that holds pairing keys
        for(uint8_t i = 1; i < SLOTS_COUNT; i++) {
            char path[64];
            bad_usb_profile_keys_path(i, path, sizeof(path));
            used[i] = storage_file_exists(storage, path);
        }
    }
    furi_string_free(value);
    flipper_format_free(file);

    for(uint8_t i = 0; i < SLOTS_COUNT; i++) {
        if(!used[i]) continue;
        profile_materialise(&slots[i]);
        bad_bt_profile_list_add(&app->profiles, &slots[i]);
    }
}

void bad_usb_profiles_load(BadUsbApp* app) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    BadBtProfileList* list = &app->profiles;
    memset(list, 0, sizeof(*list));
    uint32_t active = 0;

    const ProfilesState state = profiles_read(storage, list, &active);
    if(state == ProfilesDamaged) {
        // Keep the unreadable file for recovery before anything saves over it
        FURI_LOG_E(TAG, "Profile list damaged, %u read", (unsigned)list->count);
        storage_common_copy(storage, PROFILES_PATH, PROFILES_PATH ".damaged");
    }
    if(!list->count) {
        profiles_migrate(app, storage, &active);
        profiles_write(storage, list, active);
    }
    for(size_t i = 0; i < list->count; i++) {
        profile_materialise(&list->items[i]);
    }
    if(active >= BAD_BT_PROFILE_ID_NONE || bad_bt_profile_list_find(list, active) < 0) {
        active = list->items[0].id;
    }
    furi_record_close(RECORD_STORAGE);

    // Straight from the list: user_hid_cfg still holds the legacy settings here, so the syncing
    // accessors must not run until it holds the profile in use
    app->ble_profile = active;
    bad_usb_profile_to_ble(
        &list->items[bad_bt_profile_list_find(list, active)], &app->user_hid_cfg.ble);
    app->user_hid_cfg.ble_profile = active;
}

bool bad_usb_profiles_save(BadUsbApp* app) {
    profiles_sync(app);
    Storage* storage = furi_record_open(RECORD_STORAGE);
    const bool ok = profiles_write(storage, &app->profiles, app->ble_profile);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

void bad_usb_profiles_select(BadUsbApp* app, uint8_t id) {
    if(id == app->ble_profile) return;
    profiles_sync(app);
    const BadBtProfile* profile = bad_usb_profiles_get(app, id);
    if(!profile) return;
    app->ble_profile = id;
    bad_usb_profile_to_ble(profile, &app->user_hid_cfg.ble);
    app->user_hid_cfg.ble_profile = id;
    app->script_hid_cfg.ble = app->user_hid_cfg.ble;
    app->script_hid_cfg.ble_profile = id;
    bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->adjust_config(&app->script_hid_cfg);
    app->connected_device = -1;
}

void bad_usb_profiles_apply(BadUsbApp* app, const BadBtProfile* changed) {
    BadBtProfile* profile = bad_usb_profiles_get(app, changed->id);
    if(!profile) return;
    const bool new_identity = memcmp(profile->mac, changed->mac, sizeof(profile->mac));
    *profile = *changed;
    if(changed->id == app->ble_profile) {
        bad_usb_profile_to_ble(profile, &app->user_hid_cfg.ble);
        bad_usb_profile_to_ble(profile, &app->script_hid_cfg.ble);
        bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->adjust_config(&app->script_hid_cfg);
    }
    if(new_identity) {
        // Hosts bonded with the old MAC; to them this is a new keyboard
        bad_bt_devices_forget_profile(&app->devices, changed->id);
        bad_bt_devices_save(&app->devices);
        if(changed->id == app->ble_profile) app->connected_device = -1;
    }
    bad_usb_profiles_save(app);
}

uint8_t bad_usb_profiles_create(BadUsbApp* app, const char* label) {
    profiles_sync(app);
    BadBtProfileList* list = &app->profiles;
    const uint8_t id = bad_bt_profile_list_free_id(list);
    if(id == BAD_BT_PROFILE_ID_NONE) return id;

    BadBtProfile profile = {.id = id, .bonding = true, .pairing = BadBtPairingPinYesNo};
    strlcpy(profile.label, label, sizeof(profile.label));
    strlcpy(profile.name, label, sizeof(profile.name));
    // A MAC no other profile uses, that the radio will not replace with a derived one
    const uint8_t* flipper_mac = furi_hal_version_get_ble_mac();
    for(uint8_t attempt = 0; attempt < 64; attempt++) {
        bad_bt_profile_new_mac(flipper_mac, furi_hal_random_get(), profile.mac);
        BadBtProfile check = profile;
        profile_materialise(&check);
        if(!memcmp(check.mac, profile.mac, sizeof(profile.mac)) &&
           bad_bt_profile_list_find_mac(list, profile.mac, BAD_BT_PROFILE_ID_NONE) < 0) {
            break;
        }
    }
    profile_materialise(&profile);

    // A deleted profile with this id may have left keys or devices behind: start clean
    Storage* storage = furi_record_open(RECORD_STORAGE);
    char path[64];
    bad_usb_profile_keys_path(id, path, sizeof(path));
    storage_simply_remove(storage, path);
    furi_record_close(RECORD_STORAGE);
    bad_bt_devices_forget_profile(&app->devices, id);
    bad_bt_devices_save(&app->devices);

    if(bad_bt_profile_list_add(list, &profile) < 0) return BAD_BT_PROFILE_ID_NONE;
    bad_usb_profiles_save(app);
    return id;
}

bool bad_usb_profiles_delete(BadUsbApp* app, uint8_t id) {
    profiles_sync(app);
    BadBtProfileList* list = &app->profiles;
    if(list->count <= 1 || bad_bt_profile_list_find(list, id) < 0) return false;
    if(id == app->ble_profile) {
        // Move to the first other profile; Bluetooth is off while the menus are open
        for(size_t i = 0; i < list->count; i++) {
            if(list->items[i].id != id) {
                bad_usb_profiles_select(app, list->items[i].id);
                break;
            }
        }
    }

    Storage* storage = furi_record_open(RECORD_STORAGE);
    char path[64];
    bad_usb_profile_keys_path(id, path, sizeof(path));
    const bool removed = storage_simply_remove(storage, path);
    furi_record_close(RECORD_STORAGE);
    if(!removed) {
        FURI_LOG_E(TAG, "Removing %s failed", path);
        return false;
    }

    bad_bt_devices_forget_profile(&app->devices, id);
    bad_bt_devices_save(&app->devices);
    bad_bt_profile_list_remove(list, id);
    return bad_usb_profiles_save(app);
}

// Whole key file, or size 0 when the profile has never paired
static uint8_t* keys_read(Storage* storage, uint8_t id, size_t* size) {
    char path[64];
    bad_usb_profile_keys_path(id, path, sizeof(path));
    *size = 0;
    uint8_t* data = NULL;
    File* file = storage_file_alloc(storage);
    if(storage_file_open(file, path, FSAM_READ, FSOM_OPEN_EXISTING)) {
        const uint64_t length = storage_file_size(file);
        if(length > 0 && length <= KEYS_MAX) {
            data = malloc(length);
            if(storage_file_read(file, data, length) == length) {
                *size = length;
            } else {
                free(data);
                data = NULL;
            }
        }
    }
    storage_file_close(file);
    storage_file_free(file);
    return data;
}

static bool keys_write(Storage* storage, uint8_t id, const uint8_t* data, size_t size) {
    char path[64];
    bad_usb_profile_keys_path(id, path, sizeof(path));
    if(!size) return storage_simply_remove(storage, path);
    char temp[72];
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    File* file = storage_file_alloc(storage);
    bool ok = storage_file_open(file, temp, FSAM_WRITE, FSOM_CREATE_ALWAYS) &&
              storage_file_write(file, data, size) == size;
    ok = storage_file_close(file) && ok;
    storage_file_free(file);
    if(ok) {
        storage_simply_remove(storage, path);
        ok = storage_common_rename(storage, temp, path) == FSE_OK;
    }
    if(!ok) storage_simply_remove(storage, temp);
    return ok;
}

bool bad_usb_profiles_export(BadUsbApp* app, uint8_t id, FuriString* path) {
    const BadBtProfile* profile = bad_usb_profiles_get(app, id);
    if(!profile) return false;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_simply_mkdir(storage, EXT_PATH("apps_data"));
    storage_simply_mkdir(storage, EXT_PATH("apps_data/bad_kb"));
    storage_simply_mkdir(storage, BAD_BT_PROFILE_EXPORT_FOLDER);

    char base[BAD_BT_PROFILE_LABEL_LEN];
    bad_bt_profile_file_name(profile->label, base, sizeof(base));
    FuriString* name = furi_string_alloc();
    storage_get_next_filename(
        storage, BAD_BT_PROFILE_EXPORT_FOLDER, base, BAD_BT_PROFILE_EXPORT_EXT, name, 40);
    furi_string_printf(
        path,
        "%s/%s%s",
        BAD_BT_PROFILE_EXPORT_FOLDER,
        furi_string_get_cstr(name),
        BAD_BT_PROFILE_EXPORT_EXT);
    furi_string_free(name);

    size_t keys_size;
    uint8_t* keys = keys_read(storage, id, &keys_size);
    uint32_t value;
    FlipperFormat* file = flipper_format_file_alloc(storage);
    bool ok = flipper_format_file_open_new(file, furi_string_get_cstr(path)) &&
              flipper_format_write_header_cstr(file, EXPORT_TYPE, EXPORT_VERSION) &&
              flipper_format_write_comment_cstr(
                  file, "A BadBT profile with its pairing keys. Anyone with this file can") &&
              flipper_format_write_comment_cstr(
                  file, "type on the computers and phones it is paired with: keep it private.") &&
              flipper_format_write_comment_cstr(
                  file, "BadBT > Config > Profiles & Devices > Import profile adds it.") &&
              flipper_format_write_string_cstr(file, "Label", profile->label) &&
              flipper_format_write_string_cstr(file, "Name", profile->name) &&
              flipper_format_write_hex(file, "MAC", profile->mac, sizeof(profile->mac)) &&
              flipper_format_write_bool(file, "Bonding", &profile->bonding, 1);
    value = profile->pairing;
    ok = ok && flipper_format_write_uint32(file, "Pairing", &value, 1);
    value = keys_size;
    ok = ok && flipper_format_write_uint32(file, "Keys size", &value, 1);
    for(size_t offset = 0; ok && offset < keys_size; offset += KEYS_LINE) {
        const size_t line = MIN((size_t)KEYS_LINE, keys_size - offset);
        ok = flipper_format_write_hex(file, "Keys", keys + offset, line);
    }
    // The names given to its devices come along
    value = bad_bt_devices_count_profile(&app->devices, id);
    ok = ok && flipper_format_write_uint32(file, "Devices", &value, 1);
    for(size_t i = 0; ok && i < app->devices.count; i++) {
        const BadBtDevice* device = &app->devices.devices[i];
        if(device->profile != id) continue;
        ok = flipper_format_write_hex(file, "Address", device->address, sizeof(device->address)) &&
             flipper_format_write_string_cstr(file, "Device", device->name) &&
             flipper_format_write_uint32(file, "First seen", &device->first_seen, 1) &&
             flipper_format_write_uint32(file, "Last seen", &device->last_seen, 1) &&
             flipper_format_write_uint32(file, "Connections", &device->connections, 1);
    }
    ok = flipper_format_file_close(file) && ok;
    flipper_format_free(file);
    free(keys);
    if(!ok) storage_simply_remove(storage, furi_string_get_cstr(path));
    furi_record_close(RECORD_STORAGE);
    return ok;
}

bool bad_usb_profiles_import(BadUsbApp* app, const char* path, FuriString* message) {
    profiles_sync(app);
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* text = furi_string_alloc();
    BadBtProfile profile = {0};
    BadBtDevice* devices = NULL;
    uint8_t* keys = NULL;
    uint32_t version = 0, pairing = 0, keys_size = 0, device_count = 0;
    bool ok = false;

    do {
        if(!flipper_format_file_open_existing(file, path) ||
           !flipper_format_read_header(file, text, &version) ||
           !furi_string_equal_str(text, EXPORT_TYPE) || version != EXPORT_VERSION) {
            furi_string_set(message, "This is not a BadBT profile file.");
            break;
        }
        furi_string_set(message, "The profile file is damaged.");
        if(!flipper_format_read_string(file, "Label", text)) break;
        strlcpy(profile.label, furi_string_get_cstr(text), sizeof(profile.label));
        if(!flipper_format_read_string(file, "Name", text) || furi_string_empty(text)) break;
        strlcpy(profile.name, furi_string_get_cstr(text), sizeof(profile.name));
        if(!flipper_format_read_hex(file, "MAC", profile.mac, sizeof(profile.mac)) ||
           !flipper_format_read_bool(file, "Bonding", &profile.bonding, 1) ||
           !flipper_format_read_uint32(file, "Pairing", &pairing, 1) ||
           pairing >= BadBtPairingCount ||
           !flipper_format_read_uint32(file, "Keys size", &keys_size, 1) ||
           keys_size > KEYS_MAX) {
            break;
        }
        profile.pairing = pairing;
        if(keys_size) keys = malloc(keys_size);
        bool keys_ok = true;
        for(size_t offset = 0; keys_ok && offset < keys_size; offset += KEYS_LINE) {
            const size_t line = MIN((size_t)KEYS_LINE, keys_size - offset);
            keys_ok = flipper_format_read_hex(file, "Keys", keys + offset, line);
        }
        if(!keys_ok) break;
        if(flipper_format_read_uint32(file, "Devices", &device_count, 1)) {
            device_count = MIN(device_count, (uint32_t)BAD_BT_DEVICES_MAX);
            devices = calloc(MAX(device_count, 1U), sizeof(BadBtDevice));
            for(uint32_t i = 0; keys_ok && i < device_count; i++) {
                BadBtDevice* device = &devices[i];
                keys_ok =
                    flipper_format_read_hex(
                        file, "Address", device->address, sizeof(device->address)) &&
                    flipper_format_read_string(file, "Device", text) &&
                    flipper_format_read_uint32(file, "First seen", &device->first_seen, 1) &&
                    flipper_format_read_uint32(file, "Last seen", &device->last_seen, 1) &&
                    flipper_format_read_uint32(file, "Connections", &device->connections, 1);
                strlcpy(device->name, furi_string_get_cstr(text), sizeof(device->name));
            }
            if(!keys_ok) break;
        }

        const int same_mac =
            bad_bt_profile_list_find_mac(&app->profiles, profile.mac, BAD_BT_PROFILE_ID_NONE);
        if(same_mac >= 0) {
            furi_string_printf(
                message,
                "\"%s\" already uses this MAC. Delete it first to import this copy.",
                app->profiles.items[same_mac].label);
            break;
        }
        profile.id = bad_bt_profile_list_free_id(&app->profiles);
        if(profile.id == BAD_BT_PROFILE_ID_NONE) {
            furi_string_printf(message, "No room: %u profiles is the most.", BAD_BT_PROFILES_MAX);
            break;
        }
        if(!profile.label[0]) strlcpy(profile.label, profile.name, sizeof(profile.label));

        // Keys first: a profile is only listed once its keys are safely in place
        bad_bt_devices_forget_profile(&app->devices, profile.id);
        if(!keys_write(storage, profile.id, keys, keys_size)) {
            furi_string_set(message, "Could not write the pairing keys to the SD card.");
            break;
        }
        bad_bt_profile_list_add(&app->profiles, &profile);
        for(uint32_t i = 0; i < device_count; i++) {
            devices[i].profile = profile.id;
            bad_bt_devices_add(&app->devices, &devices[i]);
        }
        bad_bt_devices_save(&app->devices);
        ok = bad_usb_profiles_save(app);
        if(ok) {
            furi_string_printf(
                message,
                "\"%s\" was added with its pairings. Use it and its devices reconnect.",
                profile.label);
        } else {
            furi_string_set(message, "Could not save the profile list.");
        }
    } while(false);

    free(keys);
    free(devices);
    furi_string_free(text);
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}
