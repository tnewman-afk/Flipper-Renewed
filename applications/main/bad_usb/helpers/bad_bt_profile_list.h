#pragma once
/* BadBT profiles as a list. No storage or radio here, so it runs on the host too (tests/renewed).
 *
 * A profile's id never changes. It names the file that holds the profile's pairing keys and it
 * is what the device list records, so renaming, reordering, creating or deleting other profiles
 * never moves anybody's keys. Ids 0-4 are the five slots of earlier firmware and keep their
 * original key files. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BAD_BT_PROFILES_MAX      32
#define BAD_BT_PROFILE_LABEL_LEN 24
#define BAD_BT_PROFILE_NAME_LEN  20 /**< FURI_HAL_BT_ADV_NAME_LENGTH */
#define BAD_BT_PROFILE_MAC_SIZE  6
#define BAD_BT_PROFILE_ID_NONE   0xFF

/** Same values as GapPairing */
typedef enum {
    BadBtPairingJustWorks,
    BadBtPairingPinShow,
    BadBtPairingPinYesNo,
    BadBtPairingCount,
} BadBtPairing;

#define BAD_BT_PADS 3
#define BAD_BT_BUTTONS 5

typedef struct {
    uint8_t selected;
    uint8_t action[BAD_BT_PADS][BAD_BT_BUTTONS];
} BadBtMappings;

typedef struct {
    uint8_t id;
    char label[BAD_BT_PROFILE_LABEL_LEN]; /**< what the Flipper calls it */
    char name[BAD_BT_PROFILE_NAME_LEN]; /**< what phones and computers see */
    uint8_t mac[BAD_BT_PROFILE_MAC_SIZE]; /**< least significant byte first */
    bool bonding; /**< remember new pairings */
    uint8_t pairing; /**< BadBtPairing */
    uint8_t shortcut; /**< Local dashboard preference. Zero is Media. */
    BadBtMappings mappings;
} BadBtProfile;

typedef struct {
    BadBtProfile items[BAD_BT_PROFILES_MAX];
    size_t count;
} BadBtProfileList;

/** Index of the profile with this id, or -1 */
int bad_bt_profile_list_find(const BadBtProfileList* list, uint8_t id);

/** Lowest id no profile uses, or BAD_BT_PROFILE_ID_NONE when the list is full */
uint8_t bad_bt_profile_list_free_id(const BadBtProfileList* list);

/** Append; returns its index, or -1 when full or the id is taken */
int bad_bt_profile_list_add(BadBtProfileList* list, const BadBtProfile* profile);

/** Remove by id, keeping the order of the rest */
bool bad_bt_profile_list_remove(BadBtProfileList* list, uint8_t id);

/** Index of another profile (not except_id) using this MAC, or -1 */
int bad_bt_profile_list_find_mac(
    const BadBtProfileList* list,
    const uint8_t mac[BAD_BT_PROFILE_MAC_SIZE],
    uint8_t except_id);

/** File name of a profile's pairing keys: .bt_hid.keys for id 0, .bt_hid.<id+1>.keys after */
void bad_bt_profile_keys_file(uint8_t id, char* out, size_t size);

/** True for a name bad_bt_profile_keys_file makes; *id is set when given */
bool bad_bt_profile_keys_file_id(const char* name, uint8_t* id);

/** A MAC for a new profile: the Flipper's BadBT address family with two random low bytes */
void bad_bt_profile_new_mac(
    const uint8_t flipper_mac[BAD_BT_PROFILE_MAC_SIZE],
    uint16_t random,
    uint8_t out[BAD_BT_PROFILE_MAC_SIZE]);

/** Turn a label into a file name: characters SD cards refuse become '_' */
void bad_bt_profile_file_name(const char* label, char* out, size_t size);

typedef enum {
    BadBtChangeKeepsPairing, /**< devices stay paired */
    BadBtChangeMayAskToPair, /**< devices stay paired, some may ask to pair again */
    BadBtChangeUnpairs, /**< every device must forget the Flipper and pair again */
} BadBtChangeImpact;

/** What changing a profile from before to after does to the devices paired with it.
 *  The MAC is the identity a host bonds with; a new one is a stranger to every host. Turning on
 *  PIN pairing asks hosts that paired without one for a stronger link, which some answer by
 *  pairing again. Names, labels and the Persist Pairing switch leave existing bonds alone. */
BadBtChangeImpact bad_bt_profile_change_impact(const BadBtProfile* before, const BadBtProfile* after);

/** Explanation for a confirm screen, short enough for a 128x64 text box */
void bad_bt_profile_change_text(
    const BadBtProfile* before,
    const BadBtProfile* after,
    char* out,
    size_t size);
