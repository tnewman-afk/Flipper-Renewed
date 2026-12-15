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

# Exercise the production verification scene. Expose only its dedicated RTC slot.
pin_handler = section("applications/main/u2f/scenes/u2f_scene_pin.c",
                      "bool u2f_scene_pin_on_event(", "void u2f_scene_pin_on_exit(")
limit = section("applications/main/u2f/u2f_app_i.h", "#define U2F_PIN_FAIL_LIMIT", "struct U2fApp {")
exercise(r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
typedef struct {int type, event;} SceneManagerEvent;
typedef struct {unsigned pin_view;} U2fApp;
enum { SceneManagerEventTypeCustom, SceneManagerEventTypeBack, U2fCustomEventPin,
       U2fCustomEventCancel, CtapAnswerYes, CtapAnswerNo, FuriHalRtcRegisterKeyPinFails };
static unsigned fails, responses, returned, passed;
static unsigned furi_hal_rtc_get_register(int slot) {
    assert(slot == FuriHalRtcRegisterKeyPinFails);
    return fails;
}
static void furi_hal_rtc_set_register(int slot, unsigned value) {
    assert(slot == FuriHalRtcRegisterKeyPinFails);
    fails = value;
}
#define u2f_pin_view_get_packed(v) (v)
#define furi_hal_rtc_get_pin_value() 123U
#define notification_message(...) ((void)0)
#define u2f_pin_view_reset(...) ((void)0)
#define u2f_app_back_to_main(app) (++returned)
static void u2f_app_answer(U2fApp* app,int answer,bool verified) {
    (void)app;
    assert((answer == CtapAnswerYes) == verified);
    passed += verified;
    ++responses;
}
""" + limit + pin_handler + r"""
int main(void) {
    U2fApp app = { 124 };
    SceneManagerEvent submit = { SceneManagerEventTypeCustom, U2fCustomEventPin };
    for(unsigned i=1; i<=3; i++) {
        assert(u2f_scene_pin_on_event(&app, submit));
        assert(fails == i && !passed && responses == (i == 3));
    }
    app.pin_view = 123;
    assert(u2f_scene_pin_on_event(&app, submit));
    assert(!passed && responses == 2 && fails == 3);
    fails = 1;
    assert(u2f_scene_pin_on_event(&app, submit));
    assert(passed == 1 && !fails && responses == 3);
    submit.type = SceneManagerEventTypeBack;
    assert(u2f_scene_pin_on_event(&app, submit));
    assert(passed == 1 && !fails && returned == 4);
    puts("Security Key PIN retries, refusal, successful verification and Back passed");
}
""")
