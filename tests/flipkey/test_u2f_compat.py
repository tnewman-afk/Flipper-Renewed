"""Flipkey keeps U2F registrations made by earlier firmware.

Runs Flipkey's real U2F persistence (u2f/persistence.c) and storage helpers on a host,
with an in-memory card, a FlipperFormat stand-in and a toy enclave cipher. Covers:
- a device key written without a Mac by earlier U2F apps is accepted once and gains a Mac,
- a key file that has a Mac is never read the old way, so tampering is still caught,
- the byte-swapped version 1 counter is corrected and rewritten as version 2,
- the factory certificate sealed with the factory key loads, so it is never regenerated.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "renewed"))
from host import exercise  # noqa: E402

APP = "applications/main/u2f"

exercise(r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <furi.h>
#include <furi_hal.h>
#include <storage/storage.h>
#include <flipper_format/flipper_format.h>
#include "zerofido_crypto.h"
#include "attestation/local.h"
#include "u2f/persistence.h"
#include "u2f_data.h"

/* ---- In-memory card ---- */
#define MAX_FILES 32
typedef struct { char path[96]; char data[1024]; size_t len; bool used; } Entry;
static Entry card[MAX_FILES];
static Storage* const STORAGE = (Storage*)1;

static Entry* find(const char* path) {
    for(size_t i = 0; i < MAX_FILES; i++)
        if(card[i].used && !strcmp(card[i].path, path)) return &card[i];
    return NULL;
}
static Entry* put(const char* path, const char* data, size_t len) {
    Entry* e = find(path);
    for(size_t i = 0; !e && i < MAX_FILES; i++)
        if(!card[i].used) e = &card[i];
    assert(e && len < sizeof(e->data));
    snprintf(e->path, sizeof(e->path), "%s", path);
    memcpy(e->data, data, len);
    e->data[len] = 0;
    e->len = len;
    e->used = true;
    return e;
}
static void wipe_card(void) { memset(card, 0, sizeof(card)); }

void* furi_record_open(const char* name) { UNUSED(name); return STORAGE; }
void furi_record_close(const char* name) { UNUSED(name); }
bool file_info_is_dir(const FileInfo* info) { UNUSED(info); return false; }
FS_Error storage_common_remove(Storage* s, const char* path) {
    UNUSED(s);
    Entry* e = find(path);
    if(!e) return FSE_NOT_EXIST;
    e->used = false;
    return FSE_OK;
}
FS_Error storage_common_copy(Storage* s, const char* from, const char* to) {
    UNUSED(s);
    Entry* e = find(from);
    if(!e) return FSE_NOT_EXIST;
    put(to, e->data, e->len);
    return FSE_OK;
}
FS_Error storage_common_rename(Storage* s, const char* from, const char* to) {
    FS_Error r = storage_common_copy(s, from, to);
    if(r == FSE_OK) storage_common_remove(s, from);
    return r;
}
bool storage_dir_exists(Storage* s, const char* path) { UNUSED(s); UNUSED(path); return true; }
bool storage_simply_mkdir(Storage* s, const char* path) { UNUSED(s); UNUSED(path); return true; }
bool storage_file_exists(Storage* s, const char* path) { UNUSED(s); return find(path) != NULL; }
bool storage_dir_open(File* f, const char* path) { UNUSED(f); UNUSED(path); return false; }
bool storage_dir_read(File* f, FileInfo* i, char* n, size_t z) { UNUSED(f); UNUSED(i); UNUSED(n); UNUSED(z); return false; }
void storage_dir_close(File* f) { UNUSED(f); }

struct File { char path[96]; bool write; size_t pos; char buf[1024]; size_t len; };
File* storage_file_alloc(Storage* s) { UNUSED(s); return calloc(1, sizeof(File)); }
void storage_file_free(File* f) { free(f); }
bool storage_file_open(File* f, const char* path, FS_AccessMode access, FS_OpenMode mode) {
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->write = access & FSAM_WRITE;
    f->pos = f->len = 0;
    Entry* e = find(path);
    if(!f->write) {
        if(!e || mode != FSOM_OPEN_EXISTING) return false;
        memcpy(f->buf, e->data, e->len);
        f->len = e->len;
    }
    return true;
}
size_t storage_file_size(File* f) { return f->len; }
size_t storage_file_read(File* f, void* b, size_t n) {
    if(n > f->len - f->pos) n = f->len - f->pos;
    memcpy(b, f->buf + f->pos, n);
    f->pos += n;
    return n;
}
size_t storage_file_write(File* f, const void* b, size_t n) {
    memcpy(f->buf + f->len, b, n);
    f->len += n;
    return n;
}
void storage_file_close(File* f) { if(f->write) put(f->path, f->buf, f->len); }

/* ---- FlipperFormat: "Key: value" lines, read by key like the real reader ---- */
struct FuriString { char text[96]; };
FuriString* furi_string_alloc(void) { return calloc(1, sizeof(FuriString)); }
void furi_string_free(FuriString* s) { free(s); }
const char* furi_string_get_cstr(const FuriString* s) { return s->text; }

struct FlipperFormat { char path[96]; bool write; char text[1024]; size_t len; };
FlipperFormat* flipper_format_file_alloc(Storage* s) { UNUSED(s); return calloc(1, sizeof(FlipperFormat)); }
void flipper_format_free(FlipperFormat* f) { free(f); }
bool flipper_format_file_open_always(FlipperFormat* f, const char* path) {
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->write = true;
    f->len = 0;
    f->text[0] = 0;
    return true;
}
bool flipper_format_file_open_existing(FlipperFormat* f, const char* path) {
    Entry* e = find(path);
    if(!e) return false;
    snprintf(f->path, sizeof(f->path), "%s", path);
    f->write = false;
    memcpy(f->text, e->data, e->len + 1);
    f->len = e->len;
    return true;
}
bool flipper_format_file_close(FlipperFormat* f) {
    if(f->write) put(f->path, f->text, f->len);
    return true;
}
static void line(FlipperFormat* f, const char* key, const char* value) {
    f->len += (size_t)snprintf(f->text + f->len, sizeof(f->text) - f->len, "%s: %s\n", key, value);
}
static const char* value_of(FlipperFormat* f, const char* key) {
    char needle[40];
    snprintf(needle, sizeof(needle), "%s: ", key);
    for(const char* p = f->text; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
        if(!strncmp(p, needle, strlen(needle))) return p + strlen(needle);
    return NULL;
}
bool flipper_format_key_exist(FlipperFormat* f, const char* key) { return value_of(f, key) != NULL; }
bool flipper_format_write_header_cstr(FlipperFormat* f, const char* type, uint32_t version) {
    char v[16];
    snprintf(v, sizeof(v), "%u", (unsigned)version);
    line(f, "Filetype", type);
    line(f, "Version", v);
    return true;
}
bool flipper_format_write_uint32(FlipperFormat* f, const char* key, const uint32_t* value, size_t n) {
    assert(n == 1);
    char v[16];
    snprintf(v, sizeof(v), "%u", (unsigned)*value);
    line(f, key, v);
    return true;
}
bool flipper_format_write_hex(FlipperFormat* f, const char* key, const uint8_t* value, size_t n) {
    char v[300] = {0};
    static const char digits[] = "0123456789ABCDEF";
    if(n > sizeof(v) / 3) return false;
    for(size_t i = 0; i < n; i++) {
        v[i * 3] = digits[value[i] >> 4];
        v[i * 3 + 1] = digits[value[i] & 15];
        if(i + 1 < n) v[i * 3 + 2] = ' ';
    }
    line(f, key, v);
    return true;
}
bool flipper_format_read_header(FlipperFormat* f, FuriString* type, uint32_t* version) {
    const char* t = value_of(f, "Filetype");
    const char* v = value_of(f, "Version");
    if(!t || !v) return false;
    size_t n = (size_t)(strchr(t, '\n') - t);
    memcpy(type->text, t, n);
    type->text[n] = 0;
    *version = (uint32_t)strtoul(v, NULL, 10);
    return true;
}
bool flipper_format_read_uint32(FlipperFormat* f, const char* key, uint32_t* value, size_t n) {
    assert(n == 1);
    const char* v = value_of(f, key);
    if(!v) return false;
    *value = (uint32_t)strtoul(v, NULL, 10);
    return true;
}
bool flipper_format_read_hex(FlipperFormat* f, const char* key, uint8_t* value, size_t n) {
    const char* v = value_of(f, key);
    for(size_t i = 0; v && i < n; i++) {
        unsigned b;
        if(sscanf(v + i * 3, "%2X", &b) != 1) return false;
        value[i] = (uint8_t)b;
    }
    return v != NULL;
}

/* ---- Enclave: a toy cipher where the slot and IV both matter ---- */
static uint8_t loaded_slot, loaded_iv[16];
static bool factory_key = true;
void furi_hal_random_fill_buf(void* b, size_t n) {
    static uint8_t x = 7;
    for(size_t i = 0; i < n; i++) ((uint8_t*)b)[i] = x = (uint8_t)(x * 73 + 41);
}
bool furi_hal_crypto_enclave_ensure_key(uint8_t slot) {
    return slot == FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT || (slot == 2 && factory_key);
}
bool furi_hal_crypto_enclave_load_key(uint8_t slot, const uint8_t* iv) {
    loaded_slot = slot;
    memcpy(loaded_iv, iv, 16);
    return furi_hal_crypto_enclave_ensure_key(slot);
}
void furi_hal_crypto_enclave_unload_key(uint8_t slot) { assert(slot == loaded_slot); loaded_slot = 0; }
bool furi_hal_crypto_encrypt(const uint8_t* in, uint8_t* out, size_t n) {
    assert(loaded_slot);
    for(size_t i = 0; i < n; i++)
        out[i] = in[i] ^ (uint8_t)(loaded_slot * 37) ^ loaded_iv[i % 16] ^ (uint8_t)(i * 11 + 5);
    return true;
}
bool furi_hal_crypto_decrypt(const uint8_t* in, uint8_t* out, size_t n) {
    return furi_hal_crypto_encrypt(in, out, n);
}

/* ---- Crypto and attestation used by persistence.c ---- */
void zf_crypto_secure_zero(void* data, size_t size) { memset(data, 0, size); }
bool zf_crypto_constant_time_equal(const uint8_t* a, const uint8_t* b, size_t n) {
    return memcmp(a, b, n) == 0;
}
bool zf_crypto_hmac_sha256_parts(const uint8_t* key, size_t key_len, const uint8_t* first,
                                 size_t first_size, const uint8_t* second, size_t second_size,
                                 uint8_t out[32]) {
    return zf_hmac_sha256_parts(key, key_len, first, first_size, second, second_size, out);
}
static int regenerated;
bool zf_local_attestation_ensure_assets(const ZfLocalAttestationProfile* profile) {
    UNUSED(profile);
    return ++regenerated > 0;
}
bool zf_local_attestation_extract_cert_public_key(const uint8_t* cert, size_t len, uint8_t key[65]) {
    if(len < 4) return false;
    memset(key, 0, 65);
    memcpy(key, cert, 4);
    return true;
}
/* The fake certificate starts with the first four bytes of its private key */
bool zf_local_attestation_private_key_matches_cert(const uint8_t key[ZF_PRIVATE_KEY_LEN],
                                                   const uint8_t* cert, size_t len,
                                                   const uint8_t* id, size_t id_len) {
    UNUSED(id); UNUSED(id_len);
    return len >= 4 && !memcmp(cert, key, 4);
}

/* ---- Files the way earlier firmware wrote them ---- */
static void write_sealed(const char* path, const char* type, uint32_t version, int cert_type,
                         uint8_t slot, const void* plain, size_t plain_len) {
    uint8_t iv[16], data[48] = {0};
    furi_hal_random_fill_buf(iv, sizeof(iv));
    furi_hal_crypto_enclave_load_key(slot, iv);
    furi_hal_crypto_encrypt(plain, data, plain_len);
    furi_hal_crypto_enclave_unload_key(slot);
    FlipperFormat* f = flipper_format_file_alloc(STORAGE);
    flipper_format_file_open_always(f, path);
    flipper_format_write_header_cstr(f, type, version);
    if(cert_type >= 0) {
        uint32_t t = (uint32_t)cert_type;
        flipper_format_write_uint32(f, "Type", &t, 1);
    }
    flipper_format_write_hex(f, "IV", iv, 16);
    flipper_format_write_hex(f, "Data", data, 48);
    flipper_format_file_close(f);
    flipper_format_free(f);
}
typedef struct { uint32_t counter; uint8_t salt[24]; uint32_t control; } __attribute__((packed)) Counter;
static void write_counter(uint32_t version, uint32_t stored) {
    Counter c = {.counter = stored, .control = 0xAA5500FF};
    write_sealed(U2F_CNT_FILE, "Flipper U2F Counter File", version, -1,
                 FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT, &c, sizeof(c));
}
static const uint8_t device_key[32] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
                                       17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32};
static void write_old_device_key(void) {
    write_sealed(U2F_KEY_FILE, "Flipper U2F Device Key File", 1, -1,
                 FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT, device_key, 32);
}
static bool has(const char* path, const char* text) {
    Entry* e = find(path);
    return e && strstr(e->data, text);
}

int main(void) {
    uint8_t key[32];
    uint32_t counter = 0;

    /* Paths stay where earlier firmware kept them */
    assert(!strcmp(U2F_KEY_FILE, "/ext/u2f/key.u2f") && !strcmp(U2F_CNT_FILE, "/ext/u2f/cnt.u2f"));
    assert(!strcmp(U2F_CERT_FILE, "/ext/u2f/assets/cert.der"));
    assert(!strcmp(U2F_CERT_KEY_FILE, "/ext/u2f/assets/cert_key.u2f"));

    /* A device key without a Mac loads, gains a Mac and loads the checked way after that */
    wipe_card();
    write_old_device_key();
    assert(!has(U2F_KEY_FILE, "Mac: "));
    assert(u2f_data_key_exists() && u2f_data_key_load(key) && !memcmp(key, device_key, 32));
    assert(has(U2F_KEY_FILE, "Mac: ") && !find(U2F_KEY_FILE ".tmp") && !find(U2F_KEY_FILE ".bak"));
    memset(key, 0, sizeof(key));
    assert(u2f_data_key_load(key) && !memcmp(key, device_key, 32));
    puts("Device key from earlier firmware loads and gains a Mac");

    /* Once a Mac is present a wrong Mac is refused, not read the old way */
    Entry* e = find(U2F_KEY_FILE);
    char* mac = strstr(e->data, "Mac: ") + 5;
    mac[0] = mac[0] == 'A' ? 'B' : 'A';
    char before[1024];
    memcpy(before, e->data, e->len + 1);
    assert(!u2f_data_key_load(key));
    assert(!strcmp(find(U2F_KEY_FILE)->data, before));
    puts("A key file with a damaged Mac is refused and left alone");

    /* Changed key data under a valid-looking Mac is refused too */
    wipe_card();
    write_old_device_key();
    assert(u2f_data_key_load(key));
    char* data = strstr(find(U2F_KEY_FILE)->data, "Data: ") + 6;
    data[1] = data[1] == '0' ? '1' : '0';
    assert(!u2f_data_key_load(key));
    puts("Changed key data is refused");

    /* A new key is written with a Mac */
    wipe_card();
    assert(!u2f_data_key_exists() && u2f_data_key_generate(key));
    uint8_t again[32];
    assert(has(U2F_KEY_FILE, "Mac: ") && u2f_data_key_load(again) && !memcmp(key, again, 32));
    puts("A new device key loads");

    /* Counters: version 2 as is, version 1 byte-swapped and upgraded */
    wipe_card();
    write_counter(2, 1234);
    assert(u2f_data_cnt_exists() && u2f_data_cnt_read(&counter) && counter == 1234);
    write_counter(1, __builtin_bswap32(500));
    assert(u2f_data_cnt_read(&counter) && counter == 500);
    assert(has(U2F_CNT_FILE, "Version: 2"));
    assert(u2f_data_cnt_read(&counter) && counter == 500);
    uint32_t reserved = 0;
    assert(u2f_data_cnt_reserve(counter, &reserved) && reserved > counter);
    assert(u2f_data_cnt_read(&counter) && counter == reserved);
    puts("Counters from earlier firmware read correctly and keep rising");

    /* The factory certificate loads with the factory key; nothing is regenerated */
    wipe_card();
    uint8_t cert_key[32];
    for(size_t i = 0; i < 32; i++) cert_key[i] = (uint8_t)(0xC0 + i);
    write_sealed(U2F_CERT_KEY_FILE, "Flipper U2F Certificate Key File", 1, 0, 2, cert_key, 32);
    put(U2F_CERT_FILE, (const char*)cert_key, 4);
    uint8_t loaded[32];
    assert(u2f_data_check(true) && u2f_data_cert_check());
    assert(u2f_data_cert_key_load(loaded) && !memcmp(loaded, cert_key, 32));
    assert(u2f_data_cert_key_matches(loaded) && regenerated == 0);
    factory_key = false;
    assert(!u2f_data_cert_key_load(loaded));
    factory_key = true;
    puts("The factory certificate key loads with the factory key");

    /* A certificate generated on this Flipper still loads with its unique key */
    write_sealed(U2F_CERT_KEY_FILE, "Flipper U2F Certificate Key File", 1, 1,
                 FURI_HAL_CRYPTO_ENCLAVE_UNIQUE_KEY_SLOT, cert_key, 32);
    assert(u2f_data_cert_key_load(loaded) && !memcmp(loaded, cert_key, 32));
    puts("A certificate sealed with the unique key loads");

    /* Wiping removes the U2F identity but keeps the certificate */
    write_old_device_key();
    write_counter(2, 9);
    assert(u2f_data_wipe(STORAGE) && !u2f_data_key_exists() && !u2f_data_cnt_exists());
    assert(u2f_data_check(true));
    puts("Wipe removes the device key and counter, not the certificate");
    return 0;
}
""", f"{APP}/u2f/persistence.c", f"{APP}/zerofido_storage.c", f"{APP}/crypto/hmac_sha256.c",
    f"{APP}/crypto/sha256.c", includes=("tests/flipkey/compat", APP))
print("Flipkey U2F compatibility checks passed")
