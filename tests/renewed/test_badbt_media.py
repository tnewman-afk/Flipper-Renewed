"""Scripts must hold playback keys like a tap, and keep repeated volume keys instant."""
from host import exercise, section

src = "applications/main/bad_usb/helpers/ducky_script_commands.c"
exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "lib/libusb_stm32/inc/hid_usage_consumer.h"
#define UNUSED(x) ((void)(x))
typedef struct {
    bool (*consumer_press)(void*, uint16_t);
    bool (*consumer_release)(void*, uint16_t);
} Api;
typedef struct { const Api* hid; void* hid_inst; } BadUsbScript;
static uint16_t down, up;
static uint32_t held;
static bool press(void* i, uint16_t key) { (void)i; assert(!down); down = key; return true; }
static bool release(void* i, uint16_t key) { (void)i; assert(down == key); up = key; return true; }
static void furi_delay_ms(uint32_t ms) { assert(down && !up); held += ms; }
static int32_t ducky_error(BadUsbScript* s, const char* t, ...) { (void)s; (void)t; return -1; }
static uint32_t ducky_get_command_len(const char* line) { return strcspn(line, " "); }
static uint16_t ducky_get_media_keycode_by_name(const char* name) {
    static const struct { const char* name; uint16_t key; } keys[] = {
        {"PLAY", HID_CONSUMER_PLAY}, {"PAUSE", HID_CONSUMER_PAUSE},
        {"PLAY_PAUSE", HID_CONSUMER_PLAY_PAUSE}, {"STOP", HID_CONSUMER_STOP},
        {"NEXT_TRACK", HID_CONSUMER_SCAN_NEXT_TRACK},
        {"PREV_TRACK", HID_CONSUMER_SCAN_PREVIOUS_TRACK},
        {"VOLUME_UP", HID_CONSUMER_VOLUME_INCREMENT},
        {"MUTE", HID_CONSUMER_MUTE}};
    for(size_t i = 0; i < sizeof(keys) / sizeof(*keys); i++)
        if(!strcmp(name, keys[i].name)) return keys[i].key;
    return HID_CONSUMER_UNASSIGNED;
}
""" + section(src, "// Phones can ignore", "static int32_t ducky_fnc_globe") + r"""
static uint32_t run(const char* line, uint16_t key) {
    static const Api api = {press, release};
    BadUsbScript script = {&api, 0};
    down = up = 0; held = 0;
    assert(ducky_fnc_media(&script, line, 0) == (key ? 0 : -1));
    assert(down == key && up == key);
    return held;
}
int main(void) {
    assert(run("MEDIA PLAY_PAUSE", HID_CONSUMER_PLAY_PAUSE) == 100);
    assert(run("MEDIA PLAY", HID_CONSUMER_PLAY) == 100);
    assert(run("MEDIA PAUSE", HID_CONSUMER_PAUSE) == 100);
    assert(run("MEDIA STOP", HID_CONSUMER_STOP) == 100);
    assert(run("MEDIA NEXT_TRACK", HID_CONSUMER_SCAN_NEXT_TRACK) == 100);
    assert(run("MEDIA PREV_TRACK", HID_CONSUMER_SCAN_PREVIOUS_TRACK) == 100);
    assert(run("MEDIA VOLUME_UP", HID_CONSUMER_VOLUME_INCREMENT) == 0);
    assert(run("MEDIA MUTE", HID_CONSUMER_MUTE) == 0);
    assert(run("MEDIA NONSENSE", 0) == 0);
}
""")
print("Playback keys are held like a tap, volume keys stay instant.")
