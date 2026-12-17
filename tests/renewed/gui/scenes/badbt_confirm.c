/* BadBT confirm and message screens, laid out as the widget draws them: a text box at
 * 0,0 128x52 with the bold title, and the buttons along the bottom. Text from the real
 * bad_bt_profile_change_text. */
#include "host_scene.h"
#include "applications/main/bad_usb/helpers/bad_bt_profile_list.c"

static BadBtProfile rsa(void) {
    BadBtProfile p = {.id = 1, .bonding = true, .pairing = BadBtPairingPinYesNo};
    strcpy(p.label, "Rsa");
    strcpy(p.name, "Rsa");
    const uint8_t mac[6] = {0x41, 0xCA, 0x4F, 0x26, 0xE1, 0x80};
    memcpy(p.mac, mac, 6);
    return p;
}

static void screen(Canvas* canvas, const char* title, const char* body, const char* left, const char* right, const char* center) {
    char text[256];
    snprintf(text, sizeof(text), "\e#%s\e#\n%s", title, body);
    elements_text_box(canvas, 0, 0, 128, 52, AlignCenter, AlignTop, text, false);
    if(left) elements_button_left(canvas, left);
    if(right) elements_button_right(canvas, right);
    if(center) elements_button_center(canvas, center);
}

HOST_SCENE(badbt_confirm, 10) {
    const BadBtProfile before = rsa();
    BadBtProfile after = before;
    char body[160];
    const char* title = "";
    const char* action = "Apply";
    switch(state) {
    case 0:
        title = "Change MAC address?";
        after.mac[0] ^= 1;
        break;
    case 1:
        title = "Change Bluetooth name?";
        strcpy(after.name, "Thomas Keyboard");
        break;
    case 2:
        title = "Rename profile?";
        strcpy(after.label, "iPhone");
        break;
    case 3:
        title = "Persist Pairing OFF?";
        after.bonding = false;
        break;
    case 4: {
        title = "Change pairing mode?";
        BadBtProfile jw = before;
        jw.pairing = BadBtPairingJustWorks;
        bad_bt_profile_change_text(&jw, &before, body, sizeof(body));
        screen(canvas, title, body, "Cancel", action, NULL);
        return;
    }
    case 5:
        title = "Restore BLE defaults?";
        after.mac[0] ^= 3;
        strcpy(after.name, "BadBT P2 Uenty");
        break;
    case 6:
        screen(canvas, "Delete profile?", "\"Derrywilligan\" and its pairing keys are erased. Its phones and PCs must forget this Flipper.", "Cancel", "Delete", NULL);
        return;
    case 7:
        screen(canvas, "Unpair all devices?", "Every phone or PC paired with \"Derrywilligan\" must forget this Flipper and pair again.", "Cancel", "Unpair", NULL);
        return;
    case 8:
        screen(canvas, "Exported", "Saved in apps_data/bad_kb/profiles. Copy it there on another Flipper and Import it.", NULL, NULL, "OK");
        return;
    default:
        screen(canvas, "Not imported", "\"Derrywilligan\" already uses this MAC. Delete it first to import this copy.", NULL, NULL, "OK");
        return;
    }
    bad_bt_profile_change_text(&before, &after, body, sizeof(body));
    if(bad_bt_profile_change_impact(&before, &after) == BadBtChangeUnpairs) action = "Unpair";
    screen(canvas, title, body, "Cancel", action, NULL);
}
