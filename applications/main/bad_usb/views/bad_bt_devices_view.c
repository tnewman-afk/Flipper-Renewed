#include "bad_bt_devices_view.h"

#include <gui/elements.h>
#include <assets_icons.h>
#include <furi.h>

#define ROWS_MAX     (BAD_BT_PROFILE_COUNT + BAD_BT_DEVICES_MAX)
#define ROWS_VISIBLE 5
#define ROW_HEIGHT   12

typedef struct {
    uint8_t profile;
    int8_t device; // -1 for the profile itself
    char label[BAD_BT_DEVICE_NAME_LEN];
    char detail[8];
} Row;

typedef struct {
    Row rows[ROWS_MAX];
    uint8_t count;
    uint8_t selected;
    uint8_t scroll;
    uint8_t active_profile;
    int8_t connected;
} Model;

struct BadBtDevicesView {
    View* view;
    BadBtDevicesCallback callback;
    void* context;
};

static void bad_bt_devices_view_draw(Canvas* canvas, void* _model) {
    Model* model = _model;
    const bool bar = model->count > ROWS_VISIBLE;
    const int32_t width = bar ? 123 : 128;

    for(uint8_t i = 0; i < ROWS_VISIBLE && model->scroll + i < model->count; i++) {
        const Row* row = &model->rows[model->scroll + i];
        const int32_t y = 2 + i * ROW_HEIGHT;
        const bool selected = model->scroll + i == model->selected;
        const bool profile = row->device < 0;

        if(selected) {
            canvas_draw_rbox(canvas, 0, y, width, ROW_HEIGHT, 3);
            canvas_set_color(canvas, ColorWhite);
        }
        canvas_set_font(canvas, FontBatteryPercent);
        if(profile) {
            // Profile chip: filled when it is the one in use
            char chip[3] = {'P', '1' + row->profile, '\0'};
            if(row->profile == model->active_profile) {
                canvas_draw_rbox(canvas, 2, y + 1, 13, 10, 2);
                canvas_invert_color(canvas);
                canvas_draw_str_aligned(canvas, 9, y + 3, AlignCenter, AlignTop, chip);
                canvas_invert_color(canvas);
            } else {
                canvas_draw_rframe(canvas, 2, y + 1, 13, 10, 2);
                canvas_draw_str_aligned(canvas, 9, y + 3, AlignCenter, AlignTop, chip);
            }
        } else if(row->device == model->connected) {
            canvas_draw_disc(canvas, 10, y + 6, 2);
        } else {
            canvas_draw_circle(canvas, 10, y + 6, 2);
        }
        canvas_draw_str_aligned(canvas, width - 3, y + 3, AlignRight, AlignTop, row->detail);

        canvas_set_font(canvas, FontSecondary);
        FuriString* label = furi_string_alloc_set(row->label);
        const int32_t x = profile ? 19 : 17;
        elements_string_fit_width(
            canvas, label, width - x - 4 - canvas_string_width(canvas, row->detail) - 4);
        canvas_draw_str(canvas, x, y + 9, furi_string_get_cstr(label));
        furi_string_free(label);
        canvas_set_color(canvas, ColorBlack);
    }
    if(bar) elements_scrollbar_pos(canvas, 127, 2, 60, model->selected, model->count);
}

static bool bad_bt_devices_view_input(InputEvent* event, void* context) {
    BadBtDevicesView* view = context;
    if(event->type != InputTypeShort && event->type != InputTypeRepeat) return false;

    bool consumed = true;
    uint8_t profile = 0;
    int device = -1;
    bool act = false;
    with_view_model(
        view->view,
        Model * model,
        {
            if(!model->count) {
                consumed = false;
            } else if(event->key == InputKeyUp || event->key == InputKeyDown) {
                const int8_t step = event->key == InputKeyUp ? -1 : 1;
                model->selected = (model->selected + model->count + step) % model->count;
                if(model->selected < model->scroll) {
                    model->scroll = model->selected;
                } else if(model->selected >= model->scroll + ROWS_VISIBLE) {
                    model->scroll = model->selected - (ROWS_VISIBLE - 1);
                }
            } else if(
                (event->key == InputKeyOk || event->key == InputKeyRight) &&
                event->type == InputTypeShort) {
                profile = model->rows[model->selected].profile;
                device = model->rows[model->selected].device;
                act = true;
            } else {
                consumed = false;
            }
        },
        true);

    if(act && view->callback) {
        view->callback(
            event->key == InputKeyOk ? BadBtDevicesActionChoose : BadBtDevicesActionOptions,
            profile,
            device,
            view->context);
    }
    return consumed;
}

BadBtDevicesView* bad_bt_devices_view_alloc(void) {
    BadBtDevicesView* view = malloc(sizeof(BadBtDevicesView));
    view->callback = NULL;
    view->context = NULL;
    view->view = view_alloc();
    view_allocate_model(view->view, ViewModelTypeLocking, sizeof(Model));
    view_set_context(view->view, view);
    view_set_draw_callback(view->view, bad_bt_devices_view_draw);
    view_set_input_callback(view->view, bad_bt_devices_view_input);
    return view;
}

void bad_bt_devices_view_free(BadBtDevicesView* view) {
    view_free(view->view);
    free(view);
}

View* bad_bt_devices_view_get_view(BadBtDevicesView* view) {
    return view->view;
}

void bad_bt_devices_view_set_callback(
    BadBtDevicesView* view,
    BadBtDevicesCallback callback,
    void* context) {
    view->callback = callback;
    view->context = context;
}

void bad_bt_devices_view_update(
    BadBtDevicesView* view,
    const BadBtDevices* devices,
    const char profile_labels[BAD_BT_PROFILE_COUNT][BAD_BT_PROFILE_LABEL_LEN],
    uint8_t active_profile,
    int connected,
    uint32_t now) {
    with_view_model(
        view->view,
        Model * model,
        {
            const Row previous = model->count ? model->rows[model->selected] : (Row){0};
            model->count = 0;
            model->active_profile = active_profile;
            model->connected = connected;
            for(uint8_t p = 0; p < BAD_BT_PROFILE_COUNT; p++) {
                size_t indices[BAD_BT_DEVICES_MAX];
                const size_t n = bad_bt_devices_of_profile(devices, p, indices, COUNT_OF(indices));
                Row* row = &model->rows[model->count++];
                row->profile = p;
                row->device = -1;
                strlcpy(row->label, profile_labels[p], sizeof(row->label));
                if(p == active_profile) {
                    strlcpy(row->detail, "IN USE", sizeof(row->detail));
                } else if(n) {
                    snprintf(row->detail, sizeof(row->detail), "%u", (uint8_t)n);
                } else {
                    strlcpy(row->detail, "-", sizeof(row->detail));
                }
                for(size_t i = 0; i < n; i++) {
                    const BadBtDevice* device = &devices->devices[indices[i]];
                    row = &model->rows[model->count++];
                    row->profile = p;
                    row->device = indices[i];
                    strlcpy(row->label, device->name, sizeof(row->label));
                    if((int)indices[i] == connected) {
                        strlcpy(row->detail, "LINKED", sizeof(row->detail));
                    } else {
                        bad_bt_devices_age(device->last_seen, now, row->detail, sizeof(row->detail));
                    }
                }
            }
            // Stay on the same profile or device across updates
            model->selected = 0;
            for(uint8_t i = 0; i < model->count; i++) {
                if(model->rows[i].profile == previous.profile &&
                   model->rows[i].device == previous.device) {
                    model->selected = i;
                }
            }
            if(model->scroll > model->selected) model->scroll = model->selected;
            if(model->selected >= model->scroll + ROWS_VISIBLE) {
                model->scroll = model->selected - (ROWS_VISIBLE - 1);
            }
        },
        true);
}

void bad_bt_devices_view_select(BadBtDevicesView* view, uint8_t profile, int device) {
    with_view_model(
        view->view,
        Model * model,
        {
            for(uint8_t i = 0; i < model->count; i++) {
                if(model->rows[i].profile == profile && model->rows[i].device == device) {
                    model->selected = i;
                }
            }
            if(model->selected < model->scroll) model->scroll = model->selected;
            if(model->selected >= model->scroll + ROWS_VISIBLE) {
                model->scroll = model->selected - (ROWS_VISIBLE - 1);
            }
        },
        true);
}
