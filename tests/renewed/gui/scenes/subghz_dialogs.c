/* Sub-GHz "Transmission is blocked" dialog, laid out as dialog_message_show draws it. */
#include "host_scene.h"

static const char* const texts[] = {
    "Frequency outside\nyour region.\nTo allow: Renewed\n> Protocols >\nBypass Region",
    "Outside region.\nTo allow it, open\nRenewed > Protocols\n> Bypass Region",
    "Frequency outside\nof region range.\nAllow in Renewed:\nProtocols > Bypass",
    "Frequency outside\nof default range.\nAllow in Renewed:\nProtocols > Extend",
};

HOST_SCENE(subghz_blocked, 4) {
    canvas_set_font(canvas, FontPrimary);
    elements_multiline_text_aligned(
        canvas, 64, 3, AlignCenter, AlignTop, "Transmission is blocked");
    canvas_set_font(canvas, FontSecondary);
    elements_multiline_text_aligned(canvas, 3, 20, AlignLeft, AlignTop, texts[state]);
    canvas_draw_icon(canvas, 83, 22, &I_WarningDolphinFlip_45x42);
    static const char* const probes[] = {
        "Allow in Renewed:", "Protocols > Bypass", "Protocols > Extend", "Frequency outside"};
    if(state == 0) {
        for(size_t i = 0; i < COUNT_OF(probes); i++)
            fprintf(stderr, "%-20s %u px\n", probes[i], (unsigned)canvas_string_width(canvas, probes[i]));
    }
}
