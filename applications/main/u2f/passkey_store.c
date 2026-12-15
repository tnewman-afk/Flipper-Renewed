#include <furi.h>
#include <furi_hal.h>
#include <flipper_format/flipper_format.h>
#include <storage/storage.h>

#include "passkey_store.h"
#include "fido/fido_keys.h"

#define TAG "PasskeyStore"

#define STORE_TYPE    "Flipper Renewed Passkeys"
#define STORE_VERSION 2
#define IV_LEN        16
// The record is encrypted whole, padded to the AES block
#define RECORD_LEN    ((sizeof(Passkey) + 15) / 16 * 16)

static bool
    passkey_store_crypt(bool encrypt, const uint8_t iv[IV_LEN], const uint8_t* in, uint8_t* out) {
    if(!furi_hal_crypto_enclave_load_key(FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT, iv))
        return false;
    const bool ok = encrypt ? furi_hal_crypto_encrypt(in, out, RECORD_LEN) :
                              furi_hal_crypto_decrypt(in, out, RECORD_LEN);
    furi_hal_crypto_enclave_unload_key(FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT);
    return ok;
}

#define BLOB_LEN (IV_LEN + RECORD_LEN)
#define BACKUP   PASSKEY_STORE_PATH ".bak"
#define STAGING  PASSKEY_STORE_PATH ".tmp"

// Each link binds the ordered prefix to the count, IV and ciphertext. Even an
// empty list has an authenticated header. Domain separated from credential IDs.
static bool store_mac(const uint8_t* key, uint8_t mac[32], uint8_t count, const uint8_t* blob) {
    const uint8_t* parts[] = {(const uint8_t*)"Store-v2", &count, mac, blob};
    const size_t lengths[] = {8, 1, 32, BLOB_LEN};
    return fido_hmac(key, blob ? 4 : 3, parts, lengths, mac);
}

static bool store_recover(Storage* storage) {
    if(!storage_file_exists(storage, BACKUP)) return true;
    if(storage_file_exists(storage, PASSKEY_STORE_PATH))
        return storage_common_remove(storage, BACKUP) == FSE_OK;
    return storage_common_rename_safe(storage, BACKUP, PASSKEY_STORE_PATH) == FSE_OK;
}

bool passkey_store_load(PasskeyList* list, const uint8_t device_key[32]) {
    memset(list, 0, sizeof(*list));
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    FuriString* type = furi_string_alloc();
    uint8_t* blob = malloc(BLOB_LEN);
    uint8_t* plain = malloc(RECORD_LEN);
    uint32_t version, count = 0;
    uint8_t mac[32] = {0};
    bool ok = store_recover(storage);

    const FS_Error file_status = storage_common_stat(storage, PASSKEY_STORE_PATH, NULL);
    ok = ok && (file_status == FSE_OK || file_status == FSE_NOT_EXIST);
    if(ok && file_status == FSE_OK) {
        flipper_format_set_strict_mode(file, true);
        ok = flipper_format_file_open_existing(file, PASSKEY_STORE_PATH) &&
             flipper_format_read_header(file, type, &version) &&
             furi_string_equal_str(type, STORE_TYPE) && version == STORE_VERSION &&
             flipper_format_read_uint32(file, "Count", &count, 1) && count <= PASSKEYS_MAX;
        ok = ok && store_mac(device_key, mac, count, NULL);
        for(size_t i = 0; ok && i < count; ++i) {
            ok = flipper_format_read_hex(file, "Passkey", blob, BLOB_LEN);
            if(!ok) break;
            ok = store_mac(device_key, mac, count, blob) &&
                 passkey_store_crypt(false, blob, blob + IV_LEN, plain);
            if(!ok) break;
            Passkey* key = &list->keys[i];
            memcpy(key, plain, sizeof(*key));
            ok = key->user_id_len <= sizeof(key->user_id) && !key->rp_id[sizeof(key->rp_id) - 1] &&
                 !key->user_name[sizeof(key->user_name) - 1] &&
                 !key->display_name[sizeof(key->display_name) - 1];
        }
        uint8_t expected[32];
        ok = ok && flipper_format_read_hex(file, "MAC", expected, sizeof(expected));
        if(ok) {
            uint8_t diff = 0;
            for(size_t i = 0; i < sizeof(mac); ++i)
                diff |= expected[i] ^ mac[i];
            ok = diff == 0;
        }
        if(ok)
            list->count = count;
        else
            memset(list, 0, sizeof(*list));
    }
    memset(plain, 0, RECORD_LEN);
    free(plain);
    free(blob);
    furi_string_free(type);
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

bool passkey_store_save(const PasskeyList* list, const uint8_t device_key[32]) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);
    uint8_t* blob = malloc(BLOB_LEN);
    uint8_t* plain = malloc(RECORD_LEN);
    uint8_t mac[32] = {0};
    const uint32_t count = list->count;
    bool ok = store_mac(device_key, mac, count, NULL) && store_recover(storage) &&
              flipper_format_file_open_always(file, STAGING) &&
              flipper_format_write_header_cstr(file, STORE_TYPE, STORE_VERSION) &&
              flipper_format_write_uint32(file, "Count", &count, 1);
    for(size_t i = 0; ok && i < count; i++) {
        memset(plain, 0, RECORD_LEN);
        memcpy(plain, &list->keys[i], sizeof(Passkey));
        furi_hal_random_fill_buf(blob, IV_LEN);
        ok = passkey_store_crypt(true, blob, plain, blob + IV_LEN) &&
             flipper_format_write_hex(file, "Passkey", blob, BLOB_LEN);
        if(ok) ok = store_mac(device_key, mac, count, blob);
    }
    ok = ok && flipper_format_write_hex(file, "MAC", mac, sizeof(mac));
    ok = flipper_format_file_close(file) && ok;
    if(ok && storage_file_exists(storage, PASSKEY_STORE_PATH))
        ok = storage_common_rename_safe(storage, PASSKEY_STORE_PATH, BACKUP) == FSE_OK;
    if(ok) {
        ok = storage_common_rename_safe(storage, STAGING, PASSKEY_STORE_PATH) == FSE_OK;
        store_recover(storage);
    }
    if(!ok) storage_common_remove(storage, STAGING);
    memset(plain, 0, RECORD_LEN);
    free(plain);
    free(blob);
    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}
