#include "passkeys.h"

#include <string.h>

int passkeys_slot(const PasskeyList* list, const Passkey* key) {
    for(size_t i = 0; i < list->count; i++) {
        const Passkey* old = &list->keys[i];
        if(!memcmp(old->rp_id_hash, key->rp_id_hash, PASSKEY_HASH_LEN) &&
           old->user_id_len == key->user_id_len &&
           !memcmp(old->user_id, key->user_id, key->user_id_len)) {
            return (int)i;
        }
    }
    return list->count == PASSKEYS_MAX ? -1 : (int)list->count;
}

int passkeys_put(PasskeyList* list, const Passkey* key) {
    const int slot = passkeys_slot(list, key);
    if(slot < 0) return -1;
    list->keys[slot] = *key;
    if((size_t)slot == list->count) ++list->count;
    return slot;
}

size_t passkeys_for_rp(
    const PasskeyList* list,
    const uint8_t rp_id_hash[PASSKEY_HASH_LEN],
    size_t* indices,
    size_t max) {
    size_t n = 0;
    for(size_t i = 0; i < list->count; i++) {
        if(memcmp(list->keys[i].rp_id_hash, rp_id_hash, PASSKEY_HASH_LEN)) continue;
        size_t at = n < max ? n : max;
        while(at > 0 && list->keys[indices[at - 1]].created < list->keys[i].created) {
            if(at < max) indices[at] = indices[at - 1];
            at--;
        }
        if(at < max) indices[at] = i;
        if(n < max) n++;
    }
    return n;
}

int passkeys_find(
    const PasskeyList* list,
    const uint8_t rp_id_hash[PASSKEY_HASH_LEN],
    const uint8_t nonce[PASSKEY_NONCE_LEN]) {
    for(size_t i = 0; i < list->count; i++) {
        if(!memcmp(list->keys[i].rp_id_hash, rp_id_hash, PASSKEY_HASH_LEN) &&
           !memcmp(list->keys[i].nonce, nonce, PASSKEY_NONCE_LEN)) {
            return (int)i;
        }
    }
    return -1;
}

void passkeys_remove(PasskeyList* list, size_t index) {
    if(index >= list->count) return;
    memmove(
        &list->keys[index], &list->keys[index + 1], (list->count - index - 1) * sizeof(Passkey));
    list->count--;
    memset(&list->keys[list->count], 0, sizeof(Passkey));
}

void passkeys_copy_text(char* dst, size_t size, const char* src, size_t len) {
    if(!size) return;
    if(len > size - 1) {
        len = size - 1;
        // Back off continuation bytes (10xxxxxx) and the lead byte they belong to
        while(len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80)
            len--;
    }
    memcpy(dst, src, len);
    for(size_t i = 0; i < len; ++i) {
        if((unsigned char)dst[i] < 0x20) dst[i] = ' ';
    }
    dst[len] = '\0';
}
