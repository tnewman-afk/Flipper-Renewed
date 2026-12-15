/* Brand screens: the updater in progress and the post-update splash. */
#include "host_scene.h"
#include "brand_art.h"

/* Same layout as applications/system/updater/views/updater_main.c, with the new wordmark. */
HOST_SCENE(brand_updater, 2) {
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 82, 5, AlignCenter, AlignTop, "Installing");
    canvas_draw_str_aligned(
        canvas, 64, 51, AlignCenter, AlignTop, state ? "Writing firmware" : "Verifying package");
    canvas_draw_icon(canvas, 4, 5, &I_Updating_32x40);
    canvas_draw_xbm(
        canvas, 50, 16, BRAND_UPDATER_LOGO_W, BRAND_UPDATER_LOGO_H, brand_updater_logo);
    elements_progress_bar(canvas, 42, 36, 80, state ? 0.62f : 0.18f);
}

/* Shown once after an update: mark, wordmark, and the OK prompt. */
HOST_SCENE(brand_updated, 1) {
    UNUSED(state);
    canvas_draw_xbm(canvas, 6, 6, BRAND_MARK_30_W, BRAND_MARK_30_H, brand_mark_30);
    canvas_draw_xbm(canvas, 42, 10, BRAND_CAPTION_W, BRAND_CAPTION_H, brand_caption);
    canvas_draw_xbm(canvas, 42, 18, BRAND_WORDMARK_W, BRAND_WORDMARK_H, brand_wordmark);
    canvas_draw_line(canvas, 42, 31, 121, 31);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 6, 50, "Update installed.");
    canvas_draw_rbox(canvas, 88, 50, 36, 12, 3);
    canvas_set_color(canvas, ColorWhite);
    canvas_draw_icon(canvas, 91, 52, &I_Ok_btn_9x9);
    canvas_draw_str(canvas, 103, 59, "Go");
    canvas_set_color(canvas, ColorBlack);
}
