#include "host_scene.h"

HOST_SCENE(smoke, 2) {
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 2, 10, "Primary helvB08");
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 2, 21, "Secondary haxrcorp 4089");
    canvas_set_font(canvas, FontKeyboard);
    canvas_draw_str(canvas, 2, 31, "Keyboard profont");
    canvas_set_font(canvas, FontBatteryPercent);
    canvas_draw_str(canvas, 2, 40, "BATTERY 82%");
    canvas_draw_icon(canvas, 100, 2, &I_CC_Momentum_16x16);
    elements_button_center(canvas, state ? "Open" : "OK");
    elements_bold_rounded_frame(canvas, 96, 22, 28, 20);
}
