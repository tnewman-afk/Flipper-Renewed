#include "host_scene.h"
#include "host_view.h"
#include "applications/main/u2f/views/u2f_view.c"
#include "applications/main/u2f/views/u2f_pin_view.c"

HOST_SCENE(security_key, 10) {
    if(state < 7 || state == 9) {
        const U2fViewMsg messages[] = {
            U2fMsgNotConnected,
            U2fMsgIdle,
            U2fMsgAskPasskey,
            U2fMsgAskSignIn,
            U2fMsgAskRegister,
            U2fMsgSuccess,
            U2fMsgAskChoose};
        U2fView* view = u2f_view_alloc();
        u2f_view_set_info(view, 3, false);
        u2f_view_set_state(view, state == 9 ? U2fMsgPinLocked : messages[state]);
        u2f_view_set_request(
            view,
            state == 4 ? "accounts.research.example.org" : "example.org",
            state == 6 ? NULL : "alex@example.org");
        host_view_draw(u2f_view_get_view(view), canvas);
        u2f_view_free(view);
    } else {
        U2fPinView* pin = u2f_pin_view_alloc();
        View* view = u2f_pin_view_get_view(pin);
        u2f_pin_view_reset(
            pin, "example.org", state == 7 ? "Use the arrow keys" : "Wrong PIN, last try");
        host_view_press(view, InputKeyUp);
        host_view_press(view, InputKeyRight);
        host_view_press(view, InputKeyLeft);
        host_view_press(view, InputKeyDown);
        if(u2f_pin_view_get_packed(pin) !=
           (4U << 28 | InputKeyDown << 6 | InputKeyLeft << 4 | InputKeyRight << 2 | InputKeyUp))
            abort();
        if(state == 8) host_view_press(view, InputKeyBack);
        if(state == 8 && u2f_pin_view_get_packed(pin)) abort();
        host_view_draw(view, canvas);
        u2f_pin_view_free(pin);
    }
}
