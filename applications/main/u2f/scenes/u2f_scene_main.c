#include "../u2f_app_i.h"
#include "../views/u2f_view.h"
#include <dolphin/dolphin.h>
#include <furi_hal.h>
#include "../u2f.h"

#define U2F_REQUEST_TIMEOUT 500
#define U2F_SUCCESS_TIMEOUT 3000

static void u2f_scene_main_key_callback(InputKey key, void* context) {
    furi_assert(context);
    U2fApp* app = context;
    view_dispatcher_send_custom_event(
        app->view_dispatcher, key == InputKeyOk ? U2fCustomEventConfirm : U2fCustomEventPasskeys);
}

static void u2f_scene_main_idle(U2fApp* app) {
    if(furi_mutex_acquire(app->passkeys_mutex, 0) == FuriStatusOk) {
        app->passkey_count = app->passkeys.count;
        furi_mutex_release(app->passkeys_mutex);
    }
    u2f_view_set_info(app->u2f_view, app->passkey_count, !app->store_ready);
    u2f_view_set_state(app->u2f_view, app->connected ? U2fMsgIdle : U2fMsgNotConnected);
}

// A site is asking: wake the screen and say who and what
static void u2f_scene_main_show_request(U2fApp* app) {
    const U2fRequest* request = &app->request;
    app->event_cur = U2fCustomEventNone;
    notification_message(app->notifications, &sequence_display_backlight_on);
    notification_message(app->notifications, &sequence_single_vibro);
    notification_message(app->notifications, &sequence_blink_magenta_10);
    furi_timer_stop(app->timer);

    u2f_view_set_request(app->u2f_view, request->site, request->account);
    switch(request->kind) {
    case CtapAskRegister:
        u2f_view_set_state(app->u2f_view, request->passkey ? U2fMsgAskPasskey : U2fMsgAskRegister);
        break;
    case CtapAskTouch:
        u2f_view_set_state(app->u2f_view, U2fMsgAskTouch);
        break;
    case CtapAskReset:
        u2f_view_set_state(app->u2f_view, U2fMsgAskReset);
        break;
    default:
        u2f_view_set_state(
            app->u2f_view, request->account_count > 1 ? U2fMsgAskChoose : U2fMsgAskSignIn);
        break;
    }
}

bool u2f_scene_main_on_event(void* context, SceneManagerEvent event) {
    furi_assert(context);
    U2fApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == U2fCustomEventCtapAsk) {
            if(app->request.need_uv &&
               furi_hal_rtc_get_register(FuriHalRtcRegisterKeyPinFails) >= U2F_PIN_FAIL_LIMIT) {
                u2f_app_answer(app, CtapAnswerNo, false);
            } else {
                u2f_scene_main_show_request(app);
            }
        } else if(event.event == U2fCustomEventCtapDone) {
            notification_message(app->notifications, &sequence_reset_rgb);
            if(app->request.need_uv &&
               furi_hal_rtc_get_register(FuriHalRtcRegisterKeyPinFails) >= U2F_PIN_FAIL_LIMIT) {
                u2f_view_set_state(app->u2f_view, U2fMsgPinLocked);
                furi_timer_start(app->timer, U2F_SUCCESS_TIMEOUT);
            } else {
                u2f_scene_main_idle(app);
            }
        } else if(event.event == U2fCustomEventCtapFailed) {
            notification_message(app->notifications, &sequence_set_red_255);
            u2f_view_set_state(app->u2f_view, U2fMsgSaveError);
            furi_timer_start(app->timer, U2F_SUCCESS_TIMEOUT);
        } else if(event.event == U2fCustomEventConfirm) {
            if(app->request.id) {
                if(app->request.account_count > 1) {
                    scene_manager_next_scene(app->scene_manager, U2fSceneAccounts);
                } else if(app->request.need_uv) {
                    scene_manager_next_scene(app->scene_manager, U2fScenePin);
                } else {
                    u2f_app_answer(app, CtapAnswerYes, false);
                }
            } else if(app->event_cur != U2fCustomEventNone) {
                u2f_confirm_user_present(app->u2f_instance);
            }
        } else if(event.event == U2fCustomEventPasskeys) {
            if(app->store_ready && app->event_cur == U2fCustomEventNone && !app->request.id) {
                scene_manager_next_scene(app->scene_manager, U2fScenePasskeys);
            }
        } else if(event.event == U2fCustomEventConnect) {
            furi_timer_stop(app->timer);
            u2f_view_set_state(app->u2f_view, U2fMsgIdle);
        } else if(event.event == U2fCustomEventDisconnect) {
            furi_timer_stop(app->timer);
            app->event_cur = U2fCustomEventNone;
            u2f_view_set_state(app->u2f_view, U2fMsgNotConnected);
        } else if((event.event == U2fCustomEventRegister) || (event.event == U2fCustomEventAuth)) {
            // U2F: the browser repeats the request until someone presses OK
            furi_timer_start(app->timer, U2F_REQUEST_TIMEOUT);
            if(app->event_cur == U2fCustomEventNone) {
                app->event_cur = event.event;
                if(event.event == U2fCustomEventRegister)
                    u2f_view_set_state(app->u2f_view, U2fMsgRegister);
                else if(event.event == U2fCustomEventAuth) //-V547
                    u2f_view_set_state(app->u2f_view, U2fMsgAuth);
                notification_message(app->notifications, &sequence_display_backlight_on);
                notification_message(app->notifications, &sequence_single_vibro);
            }
            notification_message(app->notifications, &sequence_blink_magenta_10);
        } else if(event.event == U2fCustomEventWink) {
            notification_message(app->notifications, &sequence_blink_magenta_10);
        } else if(
            event.event == U2fCustomEventAuthSuccess || event.event == U2fCustomEventCtapSuccess) {
            notification_message_block(app->notifications, &sequence_set_green_255);
            dolphin_deed(DolphinDeedU2fAuthorized);
            furi_timer_start(app->timer, U2F_SUCCESS_TIMEOUT);
            app->event_cur = U2fCustomEventNone;
            u2f_view_set_state(app->u2f_view, U2fMsgSuccess);
        } else if(event.event == U2fCustomEventTimeout) {
            notification_message_block(app->notifications, &sequence_reset_rgb);
            app->event_cur = U2fCustomEventNone;
            if(!app->request.id) u2f_scene_main_idle(app);
        } else if(event.event == U2fCustomEventDataError) {
            notification_message(app->notifications, &sequence_set_red_255);
            furi_timer_stop(app->timer);
            u2f_view_set_state(app->u2f_view, U2fMsgError);
        }
        consumed = true;
    } else if(event.type == SceneManagerEventTypeBack) {
        // Back refuses a request on screen; otherwise it leaves the app
        if(app->request.id) {
            u2f_app_answer(app, CtapAnswerNo, false);
            consumed = true;
        }
    }

    return consumed;
}

void u2f_scene_main_on_enter(void* context) {
    U2fApp* app = context;

    if(app->u2f_ready) {
        u2f_view_set_ok_callback(app->u2f_view, u2f_scene_main_key_callback, app);
        u2f_scene_main_idle(app);
    } else {
        u2f_view_set_state(app->u2f_view, U2fMsgError);
    }

    view_dispatcher_switch_to_view(app->view_dispatcher, U2fAppViewMain);
}

void u2f_scene_main_on_exit(void* context) {
    U2fApp* app = context;
    UNUSED(app);
}
