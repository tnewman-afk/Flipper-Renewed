#include "u2f_pin_view.h"
#include "u2f_site.h"

#include <gui/elements.h>
#include <assets_icons.h>
#include <furi.h>

#define PIN_MIN 4
#define PIN_MAX 10

struct U2fPinView {
    View* view;
    U2fPinCallback callback;
    void* context;
};

typedef struct {
    uint8_t digits[PIN_MAX];
    uint8_t length;
    char site[48];
    char note[32];
} U2fPinModel;

static void u2f_pin_view_draw(Canvas* canvas, void* _model) {
    U2fPinModel* model = _model;

    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 64, 1, AlignCenter, AlignTop, "Enter Flipper PIN");
    canvas_set_font(canvas, FontSecondary);
    u2f_draw_site(canvas, 13, model->site);

    // One box per press so far, plus the next one
    const uint8_t boxes = model->length < PIN_MAX ? model->length + 1 : PIN_MAX;
    const int32_t width = boxes * 12 - 2;
    int32_t x = 64 - width / 2;
    for(uint8_t i = 0; i < boxes; i++, x += 12) {
        if(i < model->length) {
            canvas_draw_rbox(canvas, x, 26, 10, 12, 2);
            canvas_set_color(canvas, ColorWhite);
            canvas_draw_disc(canvas, x + 4, 31, 2);
            canvas_set_color(canvas, ColorBlack);
        } else {
            canvas_draw_rframe(canvas, x, 26, 10, 12, 2);
        }
    }

    if(model->note[0]) {
        canvas_draw_str_aligned(canvas, 64, 41, AlignCenter, AlignTop, model->note);
    }

    canvas_set_font(canvas, FontBatteryPercent);
    canvas_draw_icon(canvas, 1, 54, &I_Pin_back_arrow_10x8);
    canvas_draw_str(canvas, 13, 61, model->length ? "ERASE" : "CANCEL");
    if(model->length >= PIN_MIN) elements_button_center(canvas, "Done");
}

static bool u2f_pin_view_input(InputEvent* event, void* context) {
    U2fPinView* pin = context;
    if(event->type != InputTypeShort && event->type != InputTypeLong) return false;

    bool consumed = true;
    U2fPinEvent action;
    bool act = false;
    with_view_model(
        pin->view,
        U2fPinModel * model,
        {
            switch(event->key) {
            case InputKeyUp:
            case InputKeyDown:
            case InputKeyLeft:
            case InputKeyRight:
                // The desktop stores each press as its InputKey value
                if(event->type == InputTypeShort && model->length < PIN_MAX) {
                    model->digits[model->length++] = event->key;
                }
                break;
            case InputKeyOk:
                if(event->type == InputTypeShort && model->length >= PIN_MIN) {
                    action = U2fPinEventSubmit;
                    act = true;
                }
                break;
            case InputKeyBack:
                if(model->length && event->type == InputTypeShort) {
                    model->length--;
                } else {
                    action = U2fPinEventCancel;
                    act = true;
                }
                break;
            default:
                consumed = false;
                break;
            }
        },
        true);
    if(act && pin->callback) pin->callback(action, pin->context);
    return consumed;
}

U2fPinView* u2f_pin_view_alloc(void) {
    U2fPinView* pin = malloc(sizeof(U2fPinView));
    pin->callback = NULL;
    pin->context = NULL;
    pin->view = view_alloc();
    view_allocate_model(pin->view, ViewModelTypeLocking, sizeof(U2fPinModel));
    view_set_context(pin->view, pin);
    view_set_draw_callback(pin->view, u2f_pin_view_draw);
    view_set_input_callback(pin->view, u2f_pin_view_input);
    return pin;
}

void u2f_pin_view_free(U2fPinView* pin) {
    with_view_model(pin->view, U2fPinModel * model, { memset(model, 0, sizeof(*model)); }, false);
    view_free(pin->view);
    free(pin);
}

View* u2f_pin_view_get_view(U2fPinView* pin) {
    return pin->view;
}

void u2f_pin_view_set_callback(U2fPinView* pin, U2fPinCallback callback, void* context) {
    pin->callback = callback;
    pin->context = context;
}

void u2f_pin_view_reset(U2fPinView* pin, const char* site, const char* note) {
    with_view_model(
        pin->view,
        U2fPinModel * model,
        {
            memset(model->digits, 0, sizeof(model->digits));
            model->length = 0;
            strlcpy(model->site, site ? site : "", sizeof(model->site));
            strlcpy(model->note, note ? note : "", sizeof(model->note));
        },
        true);
}

uint32_t u2f_pin_view_get_packed(U2fPinView* pin) {
    uint32_t packed = 0;
    with_view_model(
        pin->view,
        U2fPinModel * model,
        {
            if(model->length >= PIN_MIN) {
                for(uint8_t i = 0; i < model->length; i++)
                    packed |= (uint32_t)model->digits[i] << (i * 2);
                packed |= (uint32_t)model->length << 28;
            }
        },
        false);
    return packed;
}
