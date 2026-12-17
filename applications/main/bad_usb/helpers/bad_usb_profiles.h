#pragma once
#include "bad_usb_hid.h"
#include "bad_bt_profile_list.h"

#include <furi.h>
#include <storage/storage.h>

/* Saved BadBT profiles. The list lives in /ext/badusb/.badbt.profiles; each profile's pairing
 * keys stay in /ext/apps_data/bad_kb under a name fixed by its id. The first time this firmware
 * runs it reads the five slots of the earlier .badkb.profiles file (left in place untouched)
 * and keeps their names, MACs and key files exactly. */

#define BAD_BT_PROFILE_EXPORT_FOLDER EXT_PATH("apps_data/bad_kb/profiles")
#define BAD_BT_PROFILE_EXPORT_EXT    ".badbt"

struct BadUsbApp;

void bad_usb_profiles_load(struct BadUsbApp* app);
bool bad_usb_profiles_save(struct BadUsbApp* app);

/** Make the profile with this id the one in use */
void bad_usb_profiles_select(struct BadUsbApp* app, uint8_t id);

/** The profile in use, with any unsaved edits */
BadBtProfile* bad_usb_profiles_active(struct BadUsbApp* app);

/** Profile by id, or NULL */
BadBtProfile* bad_usb_profiles_get(struct BadUsbApp* app, uint8_t id);

/** 1-based position in the list, as shown on screen */
uint8_t bad_usb_profiles_number(struct BadUsbApp* app, uint8_t id);

void bad_usb_profile_keys_path(uint8_t id, char* path, size_t size);

/** Store a confirmed change to a profile. A new MAC is a new identity, so the device list
 *  forgets that profile's devices. */
void bad_usb_profiles_apply(struct BadUsbApp* app, const BadBtProfile* changed);

/** New profile with a fresh MAC and no pairings; returns its id or BAD_BT_PROFILE_ID_NONE */
uint8_t bad_usb_profiles_create(struct BadUsbApp* app, const char* label);

/** Delete a profile, its pairing keys and its devices. The last profile cannot go. */
bool bad_usb_profiles_delete(struct BadUsbApp* app, uint8_t id);

/** Write one file with everything another Flipper needs; path receives where it went */
bool bad_usb_profiles_export(struct BadUsbApp* app, uint8_t id, FuriString* path);

/** Add the profile in an export file. On failure message says why. */
bool bad_usb_profiles_import(struct BadUsbApp* app, const char* path, FuriString* message);

void bad_usb_profile_to_ble(const BadBtProfile* profile, BleProfileHidExtParams* ble);
void bad_usb_profile_from_ble(BadBtProfile* profile, const BleProfileHidExtParams* ble);
