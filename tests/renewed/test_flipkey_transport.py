"""Flipkey shows a transport switch at once, runs it once and ignores presses meanwhile."""
from host import exercise, section

views = "applications/main/u2f/ui/views.c"
types = section("applications/main/u2f/zerofido_app_i.h", "typedef enum {\n    ZfTransportSwitchIdle",
                "typedef enum {\n    ZfEvent")
exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <string.h>
#define ZF_HAS_TRANSPORT_SETTING 1
""" + types + r"""
typedef enum { ZfTransportModeUsbHid, ZfTransportModeNfc } ZfTransportMode;
typedef int Submenu;
typedef struct {
    ZfTransportSwitch transport_switch;
    struct { ZfTransportMode transport_mode; } runtime_config;
    void* storage;
    Submenu* settings_menu;
} ZerofidoApp;
static int switches, buzzes, errors, shown_pending;
static bool works = true;
static const char *header, *status;
static void zerofido_refresh_settings_menu(ZerofidoApp* app) {
    header = "Settings";
    if(app->transport_switch == ZfTransportSwitchRequested) shown_pending++;
}
static void submenu_set_header(Submenu* menu, const char* text) { assert(menu); header = text; }
static bool zf_app_lifecycle_set_transport_mode(ZerofidoApp* app, void* storage, ZfTransportMode m) {
    (void)storage;
    assert(shown_pending); // drawn before the slow part starts
    switches++;
    if(works) app->runtime_config.transport_mode = m;
    return works;
}
static void zerofido_notify_success(ZerofidoApp* app) { (void)app; buzzes++; }
static void zerofido_notify_error(ZerofidoApp* app) { (void)app; errors++; }
static void zerofido_ui_set_status(ZerofidoApp* app, const char* text) { (void)app; status = text; }
static void zerofido_ui_refresh_status_line(ZerofidoApp* app) { (void)app; }
""" + section(views, "static void zerofido_transport_switch_request", "#endif") + r"""
// The first lines of the settings callback, then its transport case
static void press(ZerofidoApp* app) {
    do {
""" + section(views, "    if (app->transport_switch != ZfTransportSwitchIdle) {", "#endif")
    .replace("return;", "break;") + r"""
        zerofido_transport_switch_request(app);
    } while(0);
}
int main(void) {
    Submenu menu = 0;
    ZerofidoApp app = {.settings_menu = &menu};
    zerofido_transport_switch_tick(&app);
    assert(!switches);

    press(&app);
    assert(!switches && shown_pending == 1);
    press(&app); // before the switch
    zerofido_transport_switch_tick(&app);
    assert(switches == 1 && buzzes == 1 && !strcmp(status, "Transport: NFC"));
    press(&app); // queued up during the switch
    press(&app);
    zerofido_transport_switch_tick(&app);
    zerofido_transport_switch_tick(&app);
    assert(switches == 1 && app.runtime_config.transport_mode == ZfTransportModeNfc);

    press(&app); // a new, deliberate press
    zerofido_transport_switch_tick(&app);
    assert(switches == 2 && app.runtime_config.transport_mode == ZfTransportModeUsbHid);
    assert(!strcmp(status, "Transport: USB HID") && !strcmp(header, "Settings"));
    zerofido_transport_switch_tick(&app);

    works = false;
    press(&app);
    zerofido_transport_switch_tick(&app);
    assert(errors == 1 && buzzes == 2 && !strcmp(header, "Switch failed"));
    assert(app.runtime_config.transport_mode == ZfTransportModeUsbHid);
    zerofido_transport_switch_tick(&app);
    assert(app.transport_switch == ZfTransportSwitchIdle && switches == 3);
}
""")
print("Flipkey transport switch shows at once, runs once and reports failure.")
