#pragma once
/* Passkeys: credentials the security key keeps so a site can sign you in without a username.
 * Only what is needed to recreate the key is stored (a random nonce, turned into the private
 * key with the device key), plus who it is for. Persisting is the app's job. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PASSKEYS_MAX        24
#define PASSKEY_RP_LEN      48
#define PASSKEY_NAME_LEN    48
#define PASSKEY_USER_ID_MAX 64
#define PASSKEY_NONCE_LEN   32
#define PASSKEY_HASH_LEN    32

typedef struct {
    uint8_t rp_id_hash[PASSKEY_HASH_LEN];
    uint8_t nonce[PASSKEY_NONCE_LEN];
    uint8_t user_id[PASSKEY_USER_ID_MAX];
    uint8_t user_id_len;
    char rp_id[PASSKEY_RP_LEN];
    char user_name[PASSKEY_NAME_LEN];
    char display_name[PASSKEY_NAME_LEN];
    uint32_t created;
} Passkey;

typedef struct {
    Passkey keys[PASSKEYS_MAX];
    size_t count;
} PasskeyList;

int passkeys_slot(const PasskeyList* list, const Passkey* key);

/** Store a passkey; one for the same site and user replaces it. Returns its index, -1 when full */
int passkeys_put(PasskeyList* list, const Passkey* key);

/** Passkeys for a site, newest first; returns how many were written */
size_t passkeys_for_rp(
    const PasskeyList* list,
    const uint8_t rp_id_hash[PASSKEY_HASH_LEN],
    size_t* indices,
    size_t max);

/** Index of the passkey with this site and nonce, or -1 */
int passkeys_find(
    const PasskeyList* list,
    const uint8_t rp_id_hash[PASSKEY_HASH_LEN],
    const uint8_t nonce[PASSKEY_NONCE_LEN]);

void passkeys_remove(PasskeyList* list, size_t index);

/** Copy at most size-1 bytes of UTF-8 text without splitting a character, NUL-terminated */
void passkeys_copy_text(char* dst, size_t size, const char* src, size_t len);
