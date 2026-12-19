#pragma once
#include "bad_bt_profile_list.h"
#include <hid_usage_keyboard.h>
#include <hid_usage_consumer.h>

typedef struct {
    const char* label;
    uint16_t code;
    bool media;
} BadBtAction;

// Stored IDs are positions. Zero inherits the preset default, one explicitly disables.
static const BadBtAction pad_actions[] = {
    {"Default", 0, false},
    {"Off", 0, false},
    {"Space", HID_KEYBOARD_SPACEBAR, false},
    {"Enter", HID_KEYBOARD_RETURN, false},
    {"Esc", HID_KEYBOARD_ESCAPE, false},
    {"Tab", HID_KEYBOARD_TAB, false},
    {"Up", HID_KEYBOARD_UP_ARROW, false},
    {"Down", HID_KEYBOARD_DOWN_ARROW, false},
    {"Left", HID_KEYBOARD_LEFT_ARROW, false},
    {"Right", HID_KEYBOARD_RIGHT_ARROW, false},
    {"PgUp", HID_KEYBOARD_PAGE_UP, false},
    {"PgDn", HID_KEYBOARD_PAGE_DOWN, false},
    {"Play", HID_CONSUMER_PLAY_PAUSE, true},
    {"Prev", HID_CONSUMER_SCAN_PREVIOUS_TRACK, true},
    {"Next", HID_CONSUMER_SCAN_NEXT_TRACK, true},
    {"Vol+", HID_CONSUMER_VOLUME_INCREMENT, true},
    {"Vol-", HID_CONSUMER_VOLUME_DECREMENT, true},
    {"Mute", HID_CONSUMER_MUTE, true},
#define PAD_KEY(key) {#key, HID_KEYBOARD_##key, false}
    PAD_KEY(1),
    PAD_KEY(2),
    PAD_KEY(3),
    PAD_KEY(4),
    PAD_KEY(5),
    PAD_KEY(6),
    PAD_KEY(7),
    PAD_KEY(8),
    PAD_KEY(9),
    PAD_KEY(0),
    PAD_KEY(A),
    PAD_KEY(B),
    PAD_KEY(C),
    PAD_KEY(D),
    PAD_KEY(E),
    PAD_KEY(F),
    PAD_KEY(G),
    PAD_KEY(H),
    PAD_KEY(I),
    PAD_KEY(J),
    PAD_KEY(K),
    PAD_KEY(L),
    PAD_KEY(M),
    PAD_KEY(N),
    PAD_KEY(O),
    PAD_KEY(P),
    PAD_KEY(Q),
    PAD_KEY(R),
    PAD_KEY(S),
    PAD_KEY(T),
    PAD_KEY(U),
    PAD_KEY(V),
    PAD_KEY(W),
    PAD_KEY(X),
    PAD_KEY(Y),
    PAD_KEY(Z),
    PAD_KEY(F1),
    PAD_KEY(F2),
    PAD_KEY(F3),
    PAD_KEY(F4),
    PAD_KEY(F5),
    PAD_KEY(F6),
    PAD_KEY(F7),
    PAD_KEY(F8),
    PAD_KEY(F9),
    PAD_KEY(F10),
    PAD_KEY(F11),
    PAD_KEY(F12),
#undef PAD_KEY
};

#define PAD_ACTION_COUNT (sizeof(pad_actions) / sizeof(pad_actions[0]))

// Up, Down, Left, Right, OK
static const uint8_t pad_defaults[BAD_BT_PADS][BAD_BT_BUTTONS] = {
    {21, 19, 18, 20, 2}, // Study: Easy, Hard, Again, Good, reveal
    {58, 4, 10, 11, 2}, // Slides: F5, Esc, Page Up, Page Down, Space
    {15, 16, 13, 14, 12}, // Music
};

static inline void pad_validate(BadBtMappings* map) {
    if(map->selected >= BAD_BT_PADS) map->selected = 0;
    for(size_t i = 0; i < BAD_BT_PADS; ++i)
        for(size_t j = 0; j < BAD_BT_BUTTONS; ++j)
            if(map->action[i][j] >= PAD_ACTION_COUNT) map->action[i][j] = 1;
}

static inline uint8_t pad_binding(const BadBtMappings* map, unsigned button) {
    if(button >= BAD_BT_BUTTONS || map->selected >= BAD_BT_PADS) return 1;
    uint8_t id = map->action[map->selected][button];
    if(id >= PAD_ACTION_COUNT) return 1;
    return id ? id : pad_defaults[map->selected][button];
}
