#include "bad_bt_presets.h"
#include "../bad_usb_app_i.h"
#include "../helpers/bad_bt_pad.h"
#include <gui/elements.h>
#include "views.h"

typedef enum {
    PadList,
    PadEdit,
    PadLive
} PadMode;
typedef struct {
    BadBtMappings map;
    PadMode mode;
    uint8_t row;
    uint8_t held;
    bool linked;
    bool failed;
} PadModel;

static const char* const names[] = {"Study", "Slides", "Music"};
static const char* const buttons[] = {"Up", "Down", "Left", "Right", "OK"};

static int pad_button(InputKey key) {
    switch(key) {
    case InputKeyUp:
        return 0;
    case InputKeyDown:
        return 1;
    case InputKeyLeft:
        return 2;
    case InputKeyRight:
        return 3;
    case InputKeyOk:
        return 4;
    default:
        return -1;
    }
}

static void pad_draw(Canvas* c, void* context) {
    PadModel* m = context;
    const uint8_t slot = m->map.selected;
    canvas_set_font(c, FontSecondary);
    if(m->mode == PadList) {
        canvas_draw_str(c, 1, 9, "Custom presets");
        for(unsigned i = 0; i < BAD_BT_PADS; ++i) {
            int y = 12 + i * 12;
            if(slot == i) {
                canvas_draw_rbox(c, 0, y, 128, 12, 3);
                canvas_invert_color(c);
            }
            canvas_draw_str(c, 5, y + 9, names[i]);
            if(slot == i) canvas_invert_color(c);
        }
        elements_button_center(c, "Use");
        elements_button_right(c, "Edit");
        return;
    }
    if(m->mode == PadEdit) {
        canvas_draw_str(c, 1, 9, names[slot]);
        canvas_draw_str_aligned(
            c, 127, 9, AlignRight, AlignBottom, m->failed ? "Save failed" : "OK saves");
        for(unsigned i = 0; i < BAD_BT_BUTTONS; ++i) {
            int y = 10 + 10 * i;
            if(i == m->row) {
                canvas_draw_box(c, 0, y, 128, 10);
                canvas_invert_color(c);
                canvas_draw_str(c, 61, y + 8, "<");
                canvas_draw_str(c, 119, y + 8, ">");
            }
            canvas_draw_str(c, 2, y + 8, buttons[i]);
            if(!m->map.action[slot][i]) canvas_draw_str(c, 39, y + 8, "auto");
            canvas_draw_str_aligned(
                c, 92, y + 8, AlignCenter, AlignBottom, pad_actions[pad_binding(&m->map, i)].label);
            if(i == m->row) canvas_invert_color(c);
        }
        return;
    }
    canvas_draw_str(c, 1, 9, names[slot]);
    canvas_draw_str_aligned(c, 127, 9, AlignRight, AlignBottom, m->linked ? "Linked" : "Waiting");
    static const uint8_t x[] = {64, 64, 21, 107, 64}, y[] = {20, 54, 37, 37, 37};
    for(unsigned i = 0; i < BAD_BT_BUTTONS; ++i) {
        bool pressed = m->held == i + 1;
        if(pressed) {
            canvas_draw_rbox(c, x[i] - 20, y[i] - 7, 40, 15, 3);
            canvas_invert_color(c);
        } else {
            canvas_draw_rframe(c, x[i] - 20, y[i] - 7, 40, 15, 3);
        }
        canvas_draw_str_aligned(
            c, x[i], y[i], AlignCenter, AlignCenter, pad_actions[pad_binding(&m->map, i)].label);
        if(pressed) canvas_invert_color(c);
    }
}

static void pad_send(BadUsbApp* app, uint8_t id, bool press) {
    const BadUsbHidApi* api = bad_usb_hid_get_interface(BadUsbHidInterfaceBle);
    const BadBtAction* action = &pad_actions[id];
    if(!action->code) return;
    if(press && !api->is_connected(app->remote_ble)) return;
    if(action->media) {
        if(press)
            api->consumer_press(app->remote_ble, action->code);
        else
            api->consumer_release(app->remote_ble, action->code);
    } else {
        if(press)
            api->kb_press(app->remote_ble, action->code);
        else
            api->kb_release(app->remote_ble, action->code);
    }
}

static bool pad_input(InputEvent* event, void* context) {
    BadUsbApp* app = context;
    const int button = pad_button(event->key);
    const bool tap = event->type == InputTypeShort;
    bool consumed = true;
    bool apply = false;
    bool stop = false;
    uint8_t send = 0;
    BadBtProfile* profile = bad_usb_profiles_active(app);
    BadBtMappings before = profile->mappings;
    with_view_model(
        app->pad_view,
        PadModel * m,
        {
            uint8_t slot = m->map.selected;
            if(event->key == InputKeyBack) {
                if(m->mode == PadList)
                    consumed = false;
                else if(tap) {
                    stop = m->mode == PadLive;
                    m->held = 0;
                    m->map = before;
                    pad_validate(&m->map);
                    m->map.selected = slot;
                    m->mode = PadList;
                    m->failed = false;
                }
            } else if(m->mode == PadLive && button >= 0) {
                // One physical press owns the report until its matching release.
                if(event->type == InputTypePress && m->linked && !m->held) {
                    m->held = button + 1;
                    send = pad_binding(&m->map, button);
                } else if(event->type == InputTypeRelease && m->held == button + 1) {
                    m->held = 0;
                    send = pad_binding(&m->map, button);
                }
            } else if(m->mode == PadList && tap) {
                if(event->key == InputKeyUp)
                    m->map.selected = (slot + BAD_BT_PADS - 1) % BAD_BT_PADS;
                if(event->key == InputKeyDown) m->map.selected = (slot + 1) % BAD_BT_PADS;
                if(event->key == InputKeyRight) {
                    m->row = 0;
                    m->mode = PadEdit;
                }
                if(event->key == InputKeyOk) {
                    profile->mappings.selected = slot;
                    m->mode = PadLive;
                }
            } else if(m->mode == PadEdit && (tap || event->type == InputTypeRepeat)) {
                uint8_t* value = &m->map.action[slot][m->row];
                if(event->key == InputKeyUp)
                    m->row = (m->row + BAD_BT_BUTTONS - 1) % BAD_BT_BUTTONS;
                if(event->key == InputKeyDown) m->row = (m->row + 1) % BAD_BT_BUTTONS;
                if(event->key == InputKeyLeft)
                    *value = (*value + PAD_ACTION_COUNT - 1) % PAD_ACTION_COUNT;
                if(event->key == InputKeyRight) *value = (*value + 1) % PAD_ACTION_COUNT;
                if(tap && event->key == InputKeyOk) {
                    profile->mappings = m->map;
                    apply = true;
                }
            }
        },
        true);
    if(apply) {
        bool ok = bad_usb_profiles_save(app);
        if(!ok) profile->mappings = before;
        with_view_model(
            app->pad_view,
            PadModel * m,
            {
                m->failed = !ok;
                if(ok) m->mode = PadList;
            },
            true);
    }
    if(send) pad_send(app, send, event->type == InputTypePress);
    if(stop) bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->release_all(app->remote_ble);
    return consumed;
}

static uint32_t pad_previous(void* context) {
    UNUSED(context);
    return HidViewSubmenu;
}

void bad_bt_presets_open(BadUsbApp* app, bool direct) {
    if(!app->pad_view) {
        View* view = view_alloc();
        app->pad_view = view;
        view_allocate_model(view, ViewModelTypeLocking, sizeof(PadModel));
        view_set_context(view, app);
        view_set_draw_callback(view, pad_draw);
        view_set_input_callback(view, pad_input);
        view_set_previous_callback(view, pad_previous);
        view_dispatcher_add_view(app->view_dispatcher, BadUsbAppViewPads, view);
    }
    with_view_model(
        app->pad_view,
        PadModel * m,
        {
            *m = (PadModel){0};
            m->linked = app->remote_connected;
            m->map = bad_usb_profiles_active(app)->mappings;
            pad_validate(&m->map);
            m->mode = direct ? PadLive : PadList;
        },
        false);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewPads);
}

void bad_bt_presets_link(BadUsbApp* app, bool linked) {
    if(!app->pad_view) return;
    bool release = false;
    with_view_model(
        app->pad_view,
        PadModel * m,
        {
            release = m->held && !linked;
            if(!linked) m->held = 0;
            m->linked = linked;
        },
        true);
    if(release) bad_usb_hid_get_interface(BadUsbHidInterfaceBle)->release_all(app->remote_ble);
}

void bad_bt_presets_close(BadUsbApp* app) {
    if(app->pad_view) {
        view_dispatcher_remove_view(app->view_dispatcher, BadUsbAppViewPads);
        view_free(app->pad_view);
        app->pad_view = NULL;
    }
}
