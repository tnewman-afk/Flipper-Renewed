"""Check initialisation and interrupted counter swaps with simulated storage."""

from host import exercise, section

code = section("applications/main/u2f/u2f.c", "static bool u2f_load_identity(", "bool u2f_init(")
exercise(r"""
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

typedef enum { FSE_NOT_EXIST, FSE_OK, FSE_ERROR } FS_Error;
typedef struct { uint8_t device_key[32]; uint32_t counter; } U2fData;
#define U2F_KEY_FILE "key"
#define U2F_CNT_FILE "counter"
#define U2F_PASSKEY_FILE "passkeys"
typedef struct { FS_Error key, counter, backup, passkeys, prior; } Storage;
static Storage card;
static unsigned creates, writes, removes;
static bool fail_read, fail_create, fail_write;

static FS_Error storage_common_stat(Storage* s, const char* path, void* info) {
    (void)info;
    if(!strcmp(path, "key")) return s->key;
    if(!strcmp(path, "counter")) return s->counter;
    if(!strcmp(path, "counter.bak")) return s->backup;
    if(!strcmp(path, "passkeys")) return s->passkeys;
    assert(!strcmp(path, "passkeys.bak"));
    return s->prior;
}
static FS_Error storage_common_rename_safe(Storage* s, const char* src, const char* dest) {
    assert(!strcmp(src, "counter.bak") && !strcmp(dest, "counter"));
    if(s->backup != FSE_OK || s->counter != FSE_NOT_EXIST) return FSE_ERROR;
    s->backup = FSE_NOT_EXIST;
    return s->counter = FSE_OK;
}
static void storage_common_remove(Storage* s, const char* path) {
    assert(!strcmp(path, "key"));
    ++removes;
    s->key = FSE_NOT_EXIST;
}
static bool u2f_data_key_load(uint8_t* key) {
    memset(key, 1, 32);
    return card.key == FSE_OK && !fail_read;
}
static bool u2f_data_cnt_read(uint32_t* counter) {
    *counter = 71;
    return card.counter == FSE_OK && !fail_read;
}
static bool u2f_data_key_generate(uint8_t* key) {
    assert(card.key == FSE_NOT_EXIST);
    ++creates;
    if(fail_create) return false;
    card.key = FSE_OK;
    memset(key, 2, 32);
    return true;
}
static bool u2f_data_cnt_write(uint32_t value) {
    assert(!value);
    ++writes;
    if(fail_write) return false;
    card.counter = FSE_OK;
    return true;
}
""" + code + r"""
int main(void) {
    U2fData app = {0};
    // Exercise every combination of absent, present and unreadable files.
    for(unsigned i = 0; i < 243; ++i) {
        card = (Storage){i%3, i/3%3, i/9%3, i/27%3, i/81%3};
        creates = writes = removes = 0;
        bool fresh = i == 0;
        bool restored = card.key == FSE_OK &&
            (card.counter == FSE_OK ||
             (card.counter == FSE_NOT_EXIST && card.backup == FSE_OK));
        assert(u2f_load_identity(&app, &card) == (fresh || restored));
        assert(creates == fresh && writes == fresh && !removes);
        if(restored) assert(app.counter == 71 && app.device_key[0] == 1);
        if(fresh) assert(app.counter == 0 && app.device_key[0] == 2);
    }
    card = (Storage){.key = FSE_OK, .counter = FSE_OK};
    fail_read = true;
    assert(!u2f_load_identity(&app, &card) && !creates && !writes && !removes);
    card = (Storage){0};
    fail_create = true;
    assert(!u2f_load_identity(&app, &card) && !writes && !removes);
    fail_create = false;
    fail_write = true;
    assert(!u2f_load_identity(&app, &card) && writes == 1 && removes == 1);
    assert(card.key == FSE_NOT_EXIST);
    puts("Key identity: 243 SD states, interrupted swap, failed read and first write passed");
}
""")
