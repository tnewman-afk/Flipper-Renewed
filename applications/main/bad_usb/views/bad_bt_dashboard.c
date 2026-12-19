#include "bad_bt_dashboard.h"
#include <gui/elements.h>
#include <assets_icons.h>
#include <furi.h>

typedef struct {
    char profile[32];
    char host[32];
    char recent[32];
    char details[36];
    bool linked;
    bool scrollable;
    const char* shortcut;
} DashboardModel;

static void dashboard_line(Canvas* canvas, int x, int y, int width, const char* text) {
    FuriString* line = furi_string_alloc_set(text);
    elements_string_fit_width(canvas, line, width);
    canvas_draw_str(canvas, x, y, furi_string_get_cstr(line));
    furi_string_free(line);
}

static void dashboard_draw(Canvas* canvas, void* context) {
    DashboardModel* model = context;
    canvas_set_font(canvas, FontSecondary);
    dashboard_line(canvas, 1, 9, 80, model->profile);
    canvas_draw_rbox(canvas, 83, 0, 45, 12, 3);
    canvas_set_color(canvas, ColorWhite);
    canvas_draw_str_aligned(
        canvas, 105, 6, AlignCenter, AlignCenter, model->linked ? "LINKED" : "WAITING");
    canvas_set_color(canvas, ColorBlack);
    canvas_set_font(canvas, FontPrimary);
    dashboard_line(canvas, 1, 23, 126, model->host);
    canvas_draw_line(canvas, 1, 26, 126, 26);
    canvas_set_font(canvas, FontSecondary);
    dashboard_line(canvas, 1, 36, model->scrollable ? 116 : 126, model->recent);
    if(model->scrollable) {
        canvas_draw_icon(canvas, 120, 29, &I_ButtonUp_7x4);
        canvas_draw_icon(canvas, 120, 35, &I_ButtonDown_7x4);
    }
    dashboard_line(canvas, 1, 47, 126, model->details);
    elements_button_left(canvas, "All");
    elements_button_center(canvas, model->shortcut);
    elements_button_right(canvas, "Set");
}

View* bad_bt_dashboard_alloc(void) {
    View* view = view_alloc();
    view_allocate_model(view, ViewModelTypeLocking, sizeof(DashboardModel));
    view_set_draw_callback(view, dashboard_draw);
    return view;
}

void bad_bt_dashboard_update(
    View* view,
    const BadBtProfile* profile,
    uint8_t number,
    const BadBtDevices* devices,
    bool linked,
    int connected,
    uint8_t position,
    uint32_t now,
    const char* shortcut) {
    size_t indices[BAD_BT_DEVICES_MAX];
    const size_t count =
        bad_bt_devices_of_profile(devices, profile->id, indices, COUNT_OF(indices));
    if(position >= count) position = 0;
    const bool known = connected >= 0 && (size_t)connected < devices->count &&
                       devices->devices[connected].profile == profile->id;
    const char* host = !linked ? "Waiting for device" :
                       known   ? devices->devices[connected].name :
                                 "Device connected";
    with_view_model(
        view,
        DashboardModel * model,
        {
            model->linked = linked;
            model->scrollable = count > 1;
            model->shortcut = shortcut;
            snprintf(model->profile, sizeof(model->profile), "P%u  %s", number, profile->label);
            strlcpy(model->host, host, sizeof(model->host));
            if(count) {
                const BadBtDevice* device = &devices->devices[indices[position]];
                char age[10];
                bad_bt_devices_age(device->last_seen, now, age, sizeof(age));
                snprintf(
                    model->recent,
                    sizeof(model->recent),
                    "%u/%u  %s",
                    position + 1,
                    (unsigned)count,
                    linked && known && indices[position] == (size_t)connected ? "Current device" :
                                                                                device->name);
                snprintf(
                    model->details,
                    sizeof(model->details),
                    "%lu link%s   %s%s",
                    (unsigned long)device->connections,
                    device->connections == 1 ? "" : "s",
                    age,
                    strcmp(age, "now") ? " ago" : "");
            } else {
                strlcpy(model->recent, "No history yet", sizeof(model->recent));
                strlcpy(
                    model->details,
                    profile->bonding ? "Save pairing on" : "Save pairing off",
                    sizeof(model->details));
            }
        },
        true);
}
