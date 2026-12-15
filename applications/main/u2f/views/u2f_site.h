#pragma once
#include <gui/canvas.h>
#include <furi.h>

// The suffix of a long domain matters. Trim on the left, never after a
// plausible-looking prefix. CTAP's site_label only supplies printable ASCII.
static inline void u2f_draw_site(Canvas* canvas, int32_t y, const char* site) {
    if(canvas_string_width(canvas, site) > 124) canvas_set_font(canvas, FontSecondary);
    if(canvas_string_width(canvas, site) <= 124) {
        canvas_draw_str_aligned(canvas, 64, y, AlignCenter, AlignTop, site);
        return;
    }
    const uint16_t available = 124 - canvas_string_width(canvas, "...");
    while(*site && canvas_string_width(canvas, site) > available)
        ++site;
    canvas_draw_str_aligned(canvas, 2, y, AlignLeft, AlignTop, "...");
    canvas_draw_str_aligned(canvas, 126, y, AlignRight, AlignTop, site);
}
