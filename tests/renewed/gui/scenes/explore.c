/* Main menu concepts for the Flipper Renewed UI exploration. Each concept draws the same
 * default menu (and the same recent files) so they can be compared side by side. */
#include "host_scene.h"

typedef struct {
    const char* name;
    const char* shortname;
    const Icon* icon;
    const char* blurb;
    const char* recent[3];
} SampleApp;

static const SampleApp apps[] = {
    {"Sub-GHz", "SubGHz", &A_Sub1ghz_14, "Read, save, replay", {"Garage", "Gate left", "Doorbell"}},
    {"125 kHz RFID", "RFID", &A_125khz_14, "Low frequency tags", {"Gym fob", NULL, NULL}},
    {"NFC", "NFC", &A_NFC_14, "Cards and tags", {"Office badge", "Hotel 412", NULL}},
    {"Infrared", "IR", &A_Infrared_14, "Remotes", {"Living room TV", "Soundbar", "Movie night"}},
    {"GPIO", "GPIO", &A_GPIO_14, "Pins and modules", {NULL, NULL, NULL}},
    {"iButton", "iButton", &A_iButton_14, "Dallas keys", {"Intercom", NULL, NULL}},
    {"BadBT", "BadBT", &A_BadUsb_14, "Keystroke scripts", {"Unlock Mac", "Wi-Fi report", NULL}},
    {"Security Key", "Key", &A_U2F_14, "Passkeys, 2FA", {NULL, NULL, NULL}},
    {"Apps", "Apps", &A_Plugins_14, "Everything else", {"Clock", "Snake", NULL}},
    {"Renewed", "RNWD", &A_Momentum_14, "Look and feel", {NULL, NULL, NULL}},
    {"Settings", "Settings", &A_Settings_14, "System", {NULL, NULL, NULL}},
};
#define APPS_COUNT ((int)COUNT_OF(apps))

static const SampleApp* app_at(int i) {
    return &apps[((i % APPS_COUNT) + APPS_COUNT) % APPS_COUNT];
}

static int recent_count(const SampleApp* app) {
    int n = 0;
    while(n < 3 && app->recent[n])
        n++;
    return n;
}

static void icon_center(Canvas* canvas, const Icon* icon, int x, int y) {
    canvas_draw_icon(canvas, x - icon_get_width(icon) / 2, y - icon_get_height(icon) / 2, icon);
}

/* 1. Shelf: today's default carousel (DSi style). Up/Down do nothing. */
HOST_SCENE(c01_shelf, 2) {
    int pos = state ? 3 : 0;
    for(int i = -2; i <= 2; i++) {
        const SampleApp* app = app_at(pos + i);
        int w = i ? 24 : 30, h = i ? 26 : 30;
        int x = 64 + (i ? (24 + 6) * i : 0), y = 36 + (i ? 2 : 0);
        if(i == 0) {
            elements_bold_rounded_frame(canvas, x - w / 2, y - h / 2, w, h + 5);
            canvas_draw_rframe(canvas, 0, 0, 128, 18, 3);
            canvas_set_font(canvas, FontPrimary);
            canvas_draw_str_aligned(canvas, 64, 5, AlignCenter, AlignTop, app->name);
        } else {
            elements_slightly_rounded_frame(canvas, x - w / 2, y - h / 2, w, h);
        }
        icon_center(canvas, app->icon, x, y);
    }
    elements_scrollbar_horizontal(canvas, 0, 64, 128, pos, APPS_COUNT);
}

/* 2. Ribbon: apps across, the selected app's actions and recent files down. */
HOST_SCENE(c02_ribbon, 3) {
    int pos = state == 2 ? 3 : 0;
    int row = state == 1 ? 1 : (state == 2 ? 3 : 0);
    for(int i = -3; i <= 3; i++) {
        const SampleApp* app = app_at(pos + i);
        int x = 64 + i * 20;
        if(i == 0) {
            canvas_draw_rbox(canvas, x - 10, 1, 20, 18, 3);
            canvas_set_color(canvas, ColorWhite);
            icon_center(canvas, app->icon, x, 10);
            canvas_set_color(canvas, ColorBlack);
        } else {
            icon_center(canvas, app->icon, x, 10);
        }
    }
    const SampleApp* app = app_at(pos);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 4, 30, app->name);
    canvas_set_font(canvas, FontSecondary);
    const char* items[4] = {"Open", app->recent[0], app->recent[1], app->recent[2]};
    for(int i = 0; i < 4 && items[i]; i++) {
        int y = 33 + i * 10;
        if(i == row) {
            canvas_draw_rbox(canvas, 2, y, 120, 10, 2);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_str(canvas, 6, y + 8, items[i]);
        canvas_set_color(canvas, ColorBlack);
    }
}

/* 3. Columns: app list left, the selected app's actions and files right. */
HOST_SCENE(c03_columns, 3) {
    int pos = state == 2 ? 3 : 0;
    bool right = state >= 1;
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 5; i++) {
        const SampleApp* app = app_at(pos - 1 + i);
        int y = 2 + i * 12;
        bool sel = i == 1;
        if(sel) {
            if(right)
                canvas_draw_rframe(canvas, 0, y - 1, 62, 12, 2);
            else
                canvas_draw_rbox(canvas, 0, y - 1, 62, 12, 2);
        }
        if(sel && !right) canvas_set_color(canvas, ColorWhite);
        canvas_draw_str(canvas, 4, y + 8, app->shortname);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_draw_line(canvas, 64, 0, 64, 63);
    const SampleApp* app = app_at(pos);
    const char* items[4] = {"Open", app->recent[0], app->recent[1], app->recent[2]};
    for(int i = 0; i < 4 && items[i]; i++) {
        int y = 2 + i * 12;
        if(right && i == (state == 2 ? 2 : 1)) {
            canvas_draw_rbox(canvas, 66, y - 1, 62, 12, 2);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_str(canvas, 70, y + 8, items[i]);
        canvas_set_color(canvas, ColorBlack);
    }
}

/* 4. Home: six pinned tiles, the rest behind "All apps". */
HOST_SCENE(c04_home, 2) {
    int sel = state ? 4 : 0;
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 6; i++) {
        int x = 2 + (i % 3) * 42, y = 2 + (i / 3) * 26;
        const SampleApp* app = app_at(i);
        if(i == sel) {
            canvas_draw_rbox(canvas, x, y, 40, 24, 3);
            canvas_set_color(canvas, ColorWhite);
        } else {
            canvas_draw_rframe(canvas, x, y, 40, 24, 3);
        }
        icon_center(canvas, app->icon, x + 20, y + 9);
        canvas_draw_str_aligned(canvas, x + 20, y + 22, AlignCenter, AlignBottom, app->shortname);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_draw_str_aligned(canvas, 64, 63, AlignCenter, AlignBottom, "All apps v");
}

/* 5. Deck: one large card per app, neighbours peeking above and below. */
HOST_SCENE(c05_deck, 2) {
    int pos = state ? 3 : 0;
    canvas_draw_rframe(canvas, 16, 0, 96, 6, 2);
    canvas_draw_rframe(canvas, 16, 58, 96, 6, 2);
    elements_bold_rounded_frame(canvas, 8, 7, 111, 49);
    const SampleApp* app = app_at(pos);
    icon_center(canvas, app->icon, 26, 31);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 40, 27, app->name);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 40, 39, app->blurb);
}

/* 6. Dial: apps on a ring, turned with Left and Right. */
HOST_SCENE(c06_dial, 2) {
    int pos = state ? 3 : 0;
    for(int i = -3; i <= 3; i++) {
        float a = (float)i * 0.42f;
        int x = 64 + (int)(52 * sinf(a));
        int y = 52 - (int)(40 * cosf(a));
        if(i == 0) canvas_draw_circle(canvas, x, y, 11);
        icon_center(canvas, app_at(pos + i)->icon, x, y);
    }
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 62, AlignCenter, AlignBottom, app_at(pos)->name);
}

/* 7. Tabs: categories across the top, apps in the category below. */
HOST_SCENE(c07_tabs, 2) {
    static const char* tabs[] = {"Radio", "Access", "Tools", "Sys"};
    int tab = state ? 1 : 0;
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 4; i++) {
        int x = i * 32;
        if(i == tab) {
            canvas_draw_box(canvas, x, 0, 32, 11);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_str_aligned(canvas, x + 16, 9, AlignCenter, AlignBottom, tabs[i]);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_draw_line(canvas, 0, 11, 127, 11);
    static const int radio[] = {0, 3, 4}, access[] = {1, 2, 5, 7};
    const int* list = tab ? access : radio;
    int n = tab ? 4 : 3;
    for(int i = 0; i < n; i++) {
        int y = 14 + i * 12;
        if(i == 0) {
            canvas_draw_rbox(canvas, 0, y, 124, 12, 2);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_icon(canvas, 3, y + 1, apps[list[i]].icon);
        canvas_draw_str(canvas, 20, y + 10, apps[list[i]].name);
        canvas_set_color(canvas, ColorBlack);
    }
}

/* 8. Index: a dense list with a letter rail for jumping. */
HOST_SCENE(c08_index, 2) {
    int pos = state ? 5 : 0;
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 6; i++) {
        const SampleApp* app = app_at(pos + i);
        int y = 1 + i * 10;
        if(i == 0) {
            canvas_draw_box(canvas, 0, y, 112, 10);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_str(canvas, 3, y + 8, app->name);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_set_font(canvas, FontBatteryPercent);
    static const char* letters[] = {"A", "B", "G", "I", "N", "R", "S"};
    for(int i = 0; i < 7; i++)
        canvas_draw_str_aligned(canvas, 121, 2 + i * 9, AlignCenter, AlignTop, letters[i]);
    canvas_draw_rframe(canvas, 115, 0, 13, 64, 2);
}

/* 9. Spotlight: list on the left, the selection explained on the right. */
HOST_SCENE(c09_spotlight, 2) {
    int pos = state ? 3 : 0;
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 5; i++) {
        const SampleApp* app = app_at(pos - 2 + i);
        int y = 2 + i * 12;
        if(i == 2) {
            canvas_draw_rbox(canvas, 0, y - 1, 66, 12, 2);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_draw_str(canvas, 4, y + 8, app->shortname);
        canvas_set_color(canvas, ColorBlack);
    }
    const SampleApp* app = app_at(pos);
    canvas_draw_rframe(canvas, 70, 2, 56, 60, 3);
    icon_center(canvas, app->icon, 98, 17);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 98, 38, AlignCenter, AlignBottom, app->shortname);
    canvas_set_font(canvas, FontBatteryPercent);
    char line[24];
    snprintf(line, sizeof(line), "%d RECENT", recent_count(app));
    canvas_draw_str_aligned(canvas, 98, 50, AlignCenter, AlignBottom, line);
}

/* 10. Tiles: a 4x2 icon grid with the name in a bar. */
HOST_SCENE(c10_tiles, 2) {
    int sel = state ? 5 : 0;
    for(int i = 0; i < 8; i++) {
        int x = 2 + (i % 4) * 31, y = 1 + (i / 4) * 25;
        if(i == sel)
            canvas_draw_rbox(canvas, x, y, 29, 23, 3);
        else
            canvas_draw_rframe(canvas, x, y, 29, 23, 3);
        if(i == sel) canvas_set_color(canvas, ColorWhite);
        icon_center(canvas, app_at(i)->icon, x + 14, y + 11);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_draw_box(canvas, 0, 52, 128, 12);
    canvas_set_color(canvas, ColorWhite);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 62, AlignCenter, AlignBottom, app_at(sel)->name);
    canvas_set_color(canvas, ColorBlack);
}
