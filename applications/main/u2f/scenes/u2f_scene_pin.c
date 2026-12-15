#include "../u2f_app_i.h"
#include <furi_hal.h>

static void pin_callback(U2fPinEvent event, void* context) {
    U2fApp* app = context;
    view_dispatcher_send_custom_event(
        app->view_dispatcher,
        event == U2fPinEventSubmit ? U2fCustomEventPin : U2fCustomEventCancel);
}

void u2f_scene_pin_on_enter(void* context) {
    U2fApp* app = context;
    u2f_pin_view_set_callback(app->pin_view, pin_callback, app);
    u2f_pin_view_reset(
        app->pin_view,
        app->request.site,
        furi_hal_rtc_get_register(FuriHalRtcRegisterKeyPinFails) >= U2F_PIN_FAIL_LIMIT ?
            "Lock & unlock to retry" :
            "Use the arrow keys");
    view_dispatcher_switch_to_view(app->view_dispatcher, U2fAppViewPin);
}

bool u2f_scene_pin_on_event(void* context, SceneManagerEvent event) {
    U2fApp* app = context;
    bool verified = false;
    if(event.type == SceneManagerEventTypeCustom && event.event == U2fCustomEventPin) {
        uint32_t fails = furi_hal_rtc_get_register(FuriHalRtcRegisterKeyPinFails);
        if(fails < U2F_PIN_FAIL_LIMIT) {
            const uint32_t pin = u2f_pin_view_get_packed(app->pin_view);
            verified = pin && pin == furi_hal_rtc_get_pin_value();
            if(verified) {
                furi_hal_rtc_set_register(FuriHalRtcRegisterKeyPinFails, 0);
            } else {
                furi_hal_rtc_set_register(FuriHalRtcRegisterKeyPinFails, ++fails);
                notification_message(app->notifications, &sequence_error);
                u2f_pin_view_reset(
                    app->pin_view,
                    app->request.site,
                    fails >= U2F_PIN_FAIL_LIMIT ? "Lock & unlock to retry" :
                    fails == 1                  ? "Wrong PIN, 2 tries left" :
                                                  "Wrong PIN, last try");
                if(fails < U2F_PIN_FAIL_LIMIT) return true;
            }
        }
    } else if(
        event.type != SceneManagerEventTypeBack &&
        !(event.type == SceneManagerEventTypeCustom && event.event == U2fCustomEventCancel)) {
        return false;
    }
    u2f_app_answer(app, verified ? CtapAnswerYes : CtapAnswerNo, verified);
    u2f_app_back_to_main(app);
    return true;
}

void u2f_scene_pin_on_exit(void* context) {
    U2fApp* app = context;
    u2f_pin_view_reset(app->pin_view, NULL, NULL);
}
