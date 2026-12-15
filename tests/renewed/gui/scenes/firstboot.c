/* Rebuild the seven first-run slides using the firmware's own fonts and icons. */
#include "host_scene.h"
#include "brand_art.h"

static void tour_caption(Canvas* canvas, const char* title, const Icon* icon) {
    canvas_draw_rbox(canvas, 1, 1, 126, 18, 4);
    canvas_set_color(canvas, ColorWhite);
    canvas_draw_icon(canvas, 5, 3, icon);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 24, 14, title);
    canvas_set_color(canvas, ColorBlack);
}

static void tour_lines(Canvas* canvas, const char* first, const char* second) {
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 4, 32, first);
    canvas_draw_str(canvas, 4, 43, second);
}

HOST_SCENE(firstboot, 7) {
    switch(state) {
    case 0:
        canvas_draw_xbm(canvas, 7, 6, BRAND_MARK_30_W, BRAND_MARK_30_H, brand_mark_30);
        canvas_draw_xbm(canvas, 44, 11, BRAND_CAPTION_W, BRAND_CAPTION_H, brand_caption);
        canvas_draw_xbm(canvas, 44, 20, BRAND_WORDMARK_W, BRAND_WORDMARK_H, brand_wordmark);
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 8, 46, "Press Back to skip the tour.");
        break;
    case 1:
        tour_caption(canvas, "Ribbon menu", &A_Plugins_14);
        tour_lines(canvas, "Left or Right picks an app.", "Down shows recent files.");
        break;
    case 2:
        tour_caption(canvas, "Security Key", &A_U2F_14);
        tour_lines(canvas, "Hold Up on the desktop.", "Plug in via USB to sign in.");
        break;
    case 3:
        tour_caption(canvas, "BadBT devices", &A_BadUsb_14);
        tour_lines(canvas, "In Bluetooth mode, press", "Down to switch profiles.");
        break;
    case 4:
        tour_caption(canvas, "IR sequences", &A_Infrared_14);
        tour_lines(canvas, "Record remote buttons.", "Press Back to stop and save.");
        break;
    case 5:
        tour_caption(canvas, "Sub-GHz", &A_Sub1ghz_14);
        tour_lines(canvas, "Try Find frequency.", "Press OK to start Read.");
        break;
    default:
        tour_caption(canvas, "Make it yours", &A_Settings_14);
        tour_lines(canvas, "Tap Up for quick controls.", "Pick a style in Renewed.");
        break;
    }
    for(int i = 0; i < 7; ++i) {
        if(i == state)
            canvas_draw_rbox(canvas, 5 + 10 * i, 55, 8, 5, 2);
        else
            canvas_draw_box(canvas, 8 + 10 * i, 57, 3, 2);
    }
    canvas_draw_rbox(canvas, 81, 50, 46, 13, 3);
    canvas_set_color(canvas, ColorWhite);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_icon(canvas, 85, 52, &I_Ok_btn_9x9);
    canvas_draw_str(canvas, 98, 60, state == 6 ? "Start" : "Next");
    canvas_set_color(canvas, ColorBlack);
}
