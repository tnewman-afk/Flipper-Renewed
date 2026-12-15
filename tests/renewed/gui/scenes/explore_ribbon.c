/* Round 4: refining the Ribbon. Three layouts, same states:
 * 0 = Sub-GHz with Open selected, 1 = a recent file selected, 2 = an app without files. */
#include "host_scene.h"

typedef struct {
    const char* name;
    const Icon* icon;
    const Icon* file_icon;
    const char* recent[3];
} RibbonApp;

static const RibbonApp apps[] = {
    {"Apps", &A_Plugins_14, &I_Apps_10px, {"Clock", "Snake", NULL}},
    {"Sub-GHz", &A_Sub1ghz_14, &I_sub1_10px, {"Garage", "Gate left", "Doorbell"}},
    {"125 kHz RFID", &A_125khz_14, &I_125_10px, {"Gym fob", NULL, NULL}},
    {"NFC", &A_NFC_14, &I_Nfc_10px, {"Office badge", "Hotel 412", NULL}},
    {"Infrared", &A_Infrared_14, &I_ir_10px, {"Living room TV", "Soundbar", "Movie night"}},
    {"GPIO", &A_GPIO_14, NULL, {NULL, NULL, NULL}},
    {"iButton", &A_iButton_14, &I_ibutt_10px, {"Intercom", NULL, NULL}},
    {"BadBT", &A_BadUsb_14, &I_badusb_10px, {"Unlock Mac", "Wi-Fi report", NULL}},
    {"Security Key", &A_U2F_14, NULL, {NULL, NULL, NULL}},
    {"Renewed", &A_Momentum_14, NULL, {NULL, NULL, NULL}},
    {"Settings", &A_Settings_14, NULL, {NULL, NULL, NULL}},
};
#define N ((int)COUNT_OF(apps))

static const RibbonApp* at(int i) {
    return &apps[((i % N) + N) % N];
}

static void state_of(int state, int* pos, int* row) {
    *pos = state == 2 ? 8 : (state == 1 ? 4 : 1);
    *row = state == 1 ? 2 : 0;
}

static void icon_at(Canvas* canvas, const Icon* icon, int cx, int cy) {
    canvas_draw_icon(canvas, cx - icon_get_width(icon) / 2, cy - icon_get_height(icon) / 2, icon);
}

static void rows(Canvas* canvas, const RibbonApp* app, int row, int y0, int pitch, int max) {
    canvas_set_font(canvas, FontSecondary);
    for(int i = 0; i < max; i++) {
        const char* label = i ? app->recent[i - 1] : "Open";
        if(!label) {
            if(i == 1) {
                canvas_draw_str(canvas, 16, y0 + 8, "No recent files");
                canvas_draw_line(canvas, 16, y0 + 10, 92, y0 + 10);
            }
            break;
        }
        int y = y0 + i * pitch;
        if(i == row) {
            canvas_draw_rbox(canvas, 0, y, 125, pitch, 3);
            canvas_set_color(canvas, ColorWhite);
        }
        if(i == 0)
            canvas_draw_icon(canvas, 3, y + (pitch - 9) / 2, &I_Ok_btn_9x9);
        else if(app->file_icon)
            canvas_draw_icon(canvas, 2, y + (pitch - 10) / 2, app->file_icon);
        canvas_draw_str(canvas, 16, y + pitch - 2, label);
        canvas_set_color(canvas, ColorBlack);
    }
}

/* A: neighbours as an icon strip, title, then rows. */
HOST_SCENE(r1_strip, 3) {
    int pos, row;
    state_of(state, &pos, &row);
    for(int i = -2; i <= 2; i++) {
        int x = 64 + i * 26;
        if(i == 0) {
            canvas_draw_rbox(canvas, x - 11, 0, 22, 18, 4);
            canvas_set_color(canvas, ColorWhite);
        }
        icon_at(canvas, at(pos + i)->icon, x, 9);
        canvas_set_color(canvas, ColorBlack);
    }
    canvas_draw_icon(canvas, 0, 5, &I_ButtonLeft_4x7);
    canvas_draw_icon(canvas, 124, 5, &I_ButtonRight_4x7);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 2, 28, at(pos)->name);
    rows(canvas, at(pos), row, 31, 11, 3);
}

/* B: the selected app named inside the strip, four rows below. */
HOST_SCENE(r2_named, 3) {
    int pos, row;
    state_of(state, &pos, &row);
    canvas_draw_rbox(canvas, 22, 0, 84, 17, 4);
    canvas_set_color(canvas, ColorWhite);
    icon_at(canvas, at(pos)->icon, 32, 8);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 42, 12, at(pos)->name);
    canvas_set_color(canvas, ColorBlack);
    icon_at(canvas, at(pos - 1)->icon, 9, 8);
    icon_at(canvas, at(pos + 1)->icon, 118, 8);
    rows(canvas, at(pos), row, 19, 11, 4);
}

/* C: a title bar with arrows and position dots, four rows below. */
HOST_SCENE(r3_titlebar, 3) {
    int pos, row;
    state_of(state, &pos, &row);
    canvas_draw_box(canvas, 0, 0, 128, 16);
    canvas_set_color(canvas, ColorWhite);
    icon_at(canvas, at(pos)->icon, 14, 8);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 25, 12, at(pos)->name);
    canvas_draw_icon(canvas, 115, 5, &I_ButtonLeft_4x7);
    canvas_draw_icon(canvas, 121, 5, &I_ButtonRight_4x7);
    canvas_set_color(canvas, ColorBlack);
    for(int i = 0; i < N; i++) {
        int x = 64 - N * 2 + i * 4;
        if(i == pos)
            canvas_draw_box(canvas, x, 17, 3, 2);
        else
            canvas_draw_dot(canvas, x + 1, 18);
    }
    rows(canvas, at(pos), row, 20, 11, 4);
}
