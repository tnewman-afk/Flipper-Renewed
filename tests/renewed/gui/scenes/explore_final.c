/* Round 5: the Ribbon finalist. States:
 * 0 Sub-GHz, Open selected      1 Sub-GHz, a recent file selected   2 Infrared, scrolled rows
 * 3 125 kHz RFID (long name)    4 GPIO (no files)                   5 Settings pages as rows */
#include "host_scene.h"

typedef struct {
    const char* name;
    const Icon* icon;
    const Icon* file_icon;
    const char* rows[8];
} App;

static const App apps[] = {
    {"Apps", &A_Plugins_14, &I_Apps_10px, {"Clock", "Snake"}},
    {"Sub-GHz", &A_Sub1ghz_14, &I_sub1_10px, {"Garage", "Gate left", "Doorbell"}},
    {"125 kHz RFID", &A_125khz_14, &I_125_10px, {"Gym fob"}},
    {"NFC", &A_NFC_14, &I_Nfc_10px, {"Office badge", "Hotel 412"}},
    {"Infrared", &A_Infrared_14, &I_ir_10px, {"Living room TV", "Soundbar", "Movie night", "Fan"}},
    {"GPIO", &A_GPIO_14, NULL, {0}},
    {"iButton", &A_iButton_14, &I_ibutt_10px, {"Intercom"}},
    {"BadBT", &A_BadUsb_14, &I_badusb_10px, {"Unlock Mac", "Wi-Fi report"}},
    {"Security Key", &A_U2F_14, NULL, {0}},
    {"Renewed", &A_Momentum_14, NULL, {0}},
    {"Settings",
     &A_Settings_14,
     NULL,
     {"Bluetooth", "Desktop", "Display", "Notifications", "Power", "Storage", "System"}},
};
#define N ((int)COUNT_OF(apps))

static const App* at(int i) {
    return &apps[((i % N) + N) % N];
}

static int row_count(const App* app) {
    int n = 1;
    while(n - 1 < 8 && app->rows[n - 1])
        n++;
    return n;
}

static void icon_at(Canvas* canvas, const Icon* icon, int cx, int cy) {
    canvas_draw_icon(canvas, cx - icon_get_width(icon) / 2, cy - icon_get_height(icon) / 2, icon);
}

static void ribbon(Canvas* canvas, int pos, int row, int scroll) {
    const App* app = at(pos);
    /* Neighbours peek in from the edges: the carousel continues both ways. */
    icon_at(canvas, at(pos - 1)->icon, 5, 8);
    icon_at(canvas, at(pos + 1)->icon, 122, 8);
    /* The selected app, named. */
    canvas_draw_rbox(canvas, 15, 0, 98, 17, 4);
    canvas_set_color(canvas, ColorWhite);
    icon_at(canvas, app->icon, 26, 8);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 37, 12, app->name);
    canvas_set_color(canvas, ColorBlack);

    /* What this app can open, newest first. */
    const int count = row_count(app);
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < 4 && scroll + i < count; i++) {
        const int r = scroll + i;
        const int y = 19 + i * 11;
        const char* label = r ? app->rows[r - 1] : "Open";
        if(r == row) {
            canvas_draw_rbox(canvas, 0, y, count > 4 ? 123 : 128, 11, 3);
            canvas_set_color(canvas, ColorWhite);
        }
        if(r == 0)
            canvas_draw_icon(canvas, 3, y + 1, &I_Ok_btn_9x9);
        else if(app->file_icon)
            canvas_draw_icon(canvas, 2, y + 1, app->file_icon);
        else
            canvas_draw_icon(canvas, 4, y + 2, &I_ButtonRight_4x7);
        canvas_draw_str(canvas, 16, y + 9, label);
        canvas_set_color(canvas, ColorBlack);
    }
    if(count == 1) {
        /* Nothing to list yet: teach the two axes instead. */
        canvas_set_font(canvas, FontBatteryPercent);
        canvas_draw_icon(canvas, 16, 36, &I_ButtonLeft_4x7);
        canvas_draw_icon(canvas, 22, 36, &I_ButtonRight_4x7);
        canvas_draw_str(canvas, 31, 43, "OTHER APPS");
        canvas_draw_icon(canvas, 17, 49, &I_ButtonUp_7x4);
        canvas_draw_icon(canvas, 17, 54, &I_ButtonDown_7x4);
        canvas_draw_str(canvas, 31, 57, app->file_icon ? "FILES YOU OPEN" : "SHORTCUTS");
    }
    if(count > 4) elements_scrollbar_pos(canvas, 127, 19, 45, row, count);
}

HOST_SCENE(final_ribbon, 6) {
    switch(state) {
    case 0:
        ribbon(canvas, 1, 0, 0);
        break;
    case 1:
        ribbon(canvas, 1, 2, 0);
        break;
    case 2:
        ribbon(canvas, 4, 4, 1);
        break;
    case 3:
        ribbon(canvas, 2, 0, 0);
        break;
    case 4:
        ribbon(canvas, 5, 0, 0);
        break;
    default:
        ribbon(canvas, 10, 3, 1);
        break;
    }
}
