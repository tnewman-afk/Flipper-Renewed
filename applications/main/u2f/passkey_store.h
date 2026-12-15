#pragma once
/* Passkeys on the SD card, each record encrypted with the Flipper's unique enclave key:
 * authenticate the ordered ciphertext and record count with the U2F device key. */

#include "fido/passkeys.h"
#include "u2f_data.h"

#define PASSKEY_STORE_PATH U2F_PASSKEY_FILE

/** Load into list; a missing file is an empty list. False if the file exists but is unusable */
bool passkey_store_load(PasskeyList* list, const uint8_t device_key[32]);

/** Replace the file with this list */
bool passkey_store_save(const PasskeyList* list, const uint8_t device_key[32]);
