#include "u2f_view.h"
#include <gui/elements.h>
#include <assets_icons.h>
#include "u2f_site.h"

#define SITE_LEN 48

struct U2fView {
    View* view;
    U2fOkCallback callback;
    void* context;
};

typedef struct {
    U2fViewMsg display_msg;
    char site[SITE_LEN];
    char account[SITE_LEN];
    uint16_t passkeys;
    bool store_error;
} U2fModel;

// A request from a site: what it wants, which site, which account, and how to answer
static void u2f_view_draw_request(Canvas* canvas, U2fModel* model) {
    const char* title = "Sign in?";
    const char* action = "Sign in";
    switch(model->display_msg) {
    case U2fMsgAskChoose:
        title = "Choose account";
        action = "Select";
        break;
    case U2fMsgAskRegister:
        title = "Add security key?";
        action = "Add";
        break;
    case U2fMsgAskPasskey:
        title = "Save passkey?";
        action = "Save";
        break;
    case U2fMsgAskTouch:
        title = "Use this key?";
        action = "Use";
        break;
    case U2fMsgAskReset:
        title = "Erase all keys?";
        action = "Erase";
        break;
    default:
        break;
    }

    canvas_draw_rbox(canvas, 0, 0, 128, 13, 3);
    canvas_set_color(canvas, ColorWhite);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 64, 2, AlignCenter, AlignTop, title);
    canvas_set_color(canvas, ColorBlack);

    if(model->display_msg == U2fMsgAskReset) {
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(canvas, 64, 17, AlignCenter, AlignTop, "Every passkey and every");
        canvas_draw_str_aligned(
            canvas, 64, 27, AlignCenter, AlignTop, "site using this key stops");
        canvas_draw_str_aligned(canvas, 64, 37, AlignCenter, AlignTop, "working. No undo.");
    } else if(model->display_msg == U2fMsgAskTouch) {
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(canvas, 64, 20, AlignCenter, AlignTop, "The computer is choosing");
        canvas_draw_str_aligned(canvas, 64, 31, AlignCenter, AlignTop, "a security key");
    } else {
        canvas_set_font(canvas, FontPrimary);
        u2f_draw_site(canvas, 17, model->site[0] ? model->site : "Unknown site");
        canvas_set_font(canvas, FontSecondary);
        if(model->account[0]) {
            FuriString* line = furi_string_alloc_printf("as %s", model->account);
            elements_string_fit_width(canvas, line, 124);
            canvas_draw_str_aligned(
                canvas, 64, 30, AlignCenter, AlignTop, furi_string_get_cstr(line));
            furi_string_free(line);
        }
    }

    canvas_set_font(canvas, FontBatteryPercent);
    canvas_draw_icon(canvas, 1, 54, &I_Pin_back_arrow_10x8);
    canvas_draw_str(canvas, 13, 61, "NO");
    elements_button_center(canvas, action);
}

static void u2f_view_draw_callback(Canvas* canvas, void* _model) {
    U2fModel* model = _model;

    if(model->display_msg >= U2fMsgAskRegister) {
        u2f_view_draw_request(canvas, model);
        return;
    }

    if(model->display_msg == U2fMsgPinLocked) {
        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str_aligned(canvas, 64, 5, AlignCenter, AlignTop, "PIN limit reached");
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(canvas, 64, 24, AlignCenter, AlignTop, "Lock with PIN, then");
        canvas_draw_str_aligned(canvas, 64, 36, AlignCenter, AlignTop, "unlock to try again.");
        canvas_draw_icon(canvas, 1, 54, &I_Pin_back_arrow_10x8);
        canvas_draw_str(canvas, 13, 61, "Exit");
        return;
    }

    canvas_draw_icon(canvas, 8, 14, &I_Drive_112x35);
    canvas_set_font(canvas, FontSecondary);

    if(model->display_msg == U2fMsgNotConnected) {
        canvas_draw_icon(canvas, 22, 15, &I_Connect_me_62x31);
        canvas_draw_str_aligned(canvas, 128 / 2, 3, AlignCenter, AlignTop, "Plug into a computer");
    } else if(model->display_msg == U2fMsgIdle) {
        canvas_draw_icon(canvas, 22, 15, &I_Connected_62x31);
        canvas_draw_str_aligned(canvas, 128 / 2, 3, AlignCenter, AlignTop, "Security key ready");
    } else if(model->display_msg == U2fMsgRegister) {
        elements_button_center(canvas, "OK");
        canvas_draw_icon(canvas, 22, 15, &I_Auth_62x31);
        canvas_draw_str_aligned(canvas, 128 / 2, 3, AlignCenter, AlignTop, "Press OK to register");
    } else if(model->display_msg == U2fMsgAuth) {
        elements_button_center(canvas, "OK");
        canvas_draw_icon(canvas, 22, 15, &I_Auth_62x31);
        canvas_draw_str_aligned(
            canvas, 128 / 2, 3, AlignCenter, AlignTop, "Press OK to authenticate");
    } else if(model->display_msg == U2fMsgSuccess) {
        canvas_draw_icon(canvas, 22, 15, &I_Connected_62x31);
        canvas_draw_str_aligned(canvas, 128 / 2, 3, AlignCenter, AlignTop, "Done!");
    } else if(model->display_msg == U2fMsgSaveError) {
        canvas_draw_icon(canvas, 22, 15, &I_Error_62x31);
        canvas_draw_str_aligned(canvas, 64, 3, AlignCenter, AlignTop, "Key or storage error");
    } else if(model->display_msg == U2fMsgError) {
        canvas_draw_icon(canvas, 22, 15, &I_Error_62x31);
        canvas_draw_str_aligned(
            canvas, 128 / 2, 3, AlignCenter, AlignTop, "Check key files on SD");
    }

    if(model->display_msg == U2fMsgNotConnected || model->display_msg == U2fMsgIdle) {
        if(model->store_error) {
            canvas_draw_str_aligned(
                canvas, 64, 53, AlignCenter, AlignTop, "Passkey file unreadable");
            return;
        }
        // The way to the stored passkeys
        canvas_set_font(canvas, FontBatteryPercent);
        char hint[24];
        snprintf(
            hint,
            sizeof(hint),
            model->passkeys == 1 ? "1 PASSKEY" : "%u PASSKEYS",
            (unsigned)model->passkeys);
        canvas_draw_icon(
            canvas, 64 - (canvas_string_width(canvas, hint) + 10) / 2, 56, &I_ButtonDown_7x4);
        canvas_draw_str(canvas, 64 - (canvas_string_width(canvas, hint) + 10) / 2 + 10, 61, hint);
    }
}

static bool u2f_view_input_callback(InputEvent* event, void* context) {
    furi_assert(context);
    U2fView* u2f = context;
    bool consumed = false;

    if(event->type == InputTypeShort) {
        if(event->key == InputKeyOk || event->key == InputKeyDown) {
            consumed = true;
            if(u2f->callback != NULL) u2f->callback(event->key, u2f->context);
        }
    }

    return consumed;
}

U2fView* u2f_view_alloc(void) {
    U2fView* u2f = malloc(sizeof(U2fView));

    u2f->view = view_alloc();
    view_allocate_model(u2f->view, ViewModelTypeLocking, sizeof(U2fModel));
    view_set_context(u2f->view, u2f);
    view_set_draw_callback(u2f->view, u2f_view_draw_callback);
    view_set_input_callback(u2f->view, u2f_view_input_callback);

    return u2f;
}

void u2f_view_free(U2fView* u2f) {
    furi_assert(u2f);
    view_free(u2f->view);
    free(u2f);
}

View* u2f_view_get_view(U2fView* u2f) {
    furi_assert(u2f);
    return u2f->view;
}

void u2f_view_set_ok_callback(U2fView* u2f, U2fOkCallback callback, void* context) {
    furi_assert(u2f);
    furi_assert(callback);
    with_view_model(
        u2f->view,
        U2fModel * model,
        {
            UNUSED(model);
            u2f->callback = callback;
            u2f->context = context;
        },
        false);
}

void u2f_view_set_state(U2fView* u2f, U2fViewMsg msg) {
    with_view_model(u2f->view, U2fModel * model, { model->display_msg = msg; }, true);
}

void u2f_view_set_request(U2fView* u2f, const char* site, const char* account) {
    with_view_model(
        u2f->view,
        U2fModel * model,
        {
            strlcpy(model->site, site ? site : "", sizeof(model->site));
            strlcpy(model->account, account ? account : "", sizeof(model->account));
        },
        true);
}

void u2f_view_set_info(U2fView* u2f, size_t passkeys, bool store_error) {
    with_view_model(
        u2f->view,
        U2fModel * model,
        {
            model->passkeys = passkeys;
            model->store_error = store_error;
        },
        true);
}
