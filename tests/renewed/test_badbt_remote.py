"""Exercise the remote scene with fake BLE and UI boundaries, including borrowed links."""
from host import ROOT, exercise, section

base = "applications/main/bad_usb/"
remote = (ROOT / base / "scenes/bad_usb_scene_remote.c").read_text()
idle = section(base + "helpers/ducky_script.c", "void* bad_usb_script_idle_ble", "void bad_usb_script_close")
states = section(base + "helpers/ducky_script.h", "typedef enum {", "typedef struct {")

exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
""" + states + r"""
enum { BadUsbHidInterfaceBle, HidSceneStart, BadUsbAppViewLoading,
       SceneManagerEventTypeBack, SceneManagerEventTypeCustom, SceneManagerEventTypeTick };
typedef struct { int type, event; } SceneManagerEvent;
typedef struct { int profile; } BadUsbHidConfig;
typedef void FuriHalBleProfileBase;
typedef struct {
    void* (*init)(BadUsbHidConfig*);
    bool (*is_connected)(void*);
    void (*release_all)(void*);
    void (*deinit)(void*);
} BadUsbHidApi;
typedef struct {
    bool start_pending, hid_initialized;
    const BadUsbHidApi* hid;
    struct { BadUsbWorkerState state; } st;
    void* hid_inst;
} BadUsbScript;
typedef struct { void *submenu, *scene_manager, *ble_hid_profile; } Hid;
typedef struct {
    int connected_device, ble_profile;
    void *remote_ble, *scene_manager, *view_dispatcher;
    bool remote_connected, dashboard_direct, dashboard_active;
    unsigned int dashboard_updated, history_position;
    struct { struct { char* name; } devices[1]; } devices;
    Hid* remote;
    BadUsbScript* bad_usb_script;
    BadUsbHidConfig user_hid_cfg;
} BadUsbApp;

static Hid ui;
static int radio, starts, stops, releases, rejected;
static bool linked, active, displayed;
static char title[48];
static void* start(BadUsbHidConfig* cfg) {
    assert(cfg->profile == 7);
    starts++;
    return &radio;
}
static bool connected(void* p) { assert(p == &radio); return linked; }
static void release(void* p) { assert(p == &radio); releases++; }
static void stop(void* p) { assert(p == &radio && releases > stops); stops++; }
static const BadUsbHidApi api = {start, connected, release, stop};
static const BadUsbHidApi* bad_usb_hid_get_interface(int mode) {
    assert(mode == BadUsbHidInterfaceBle);
    return &api;
}
static void* bad_usb_hid_remote_mode(void* p, bool on) { active = on; return p; }
static void hid_set_connected(Hid* h, bool on) { assert(h == &ui); displayed = on; }
static void hid_free(Hid* h) { assert(h == &ui); }
static void submenu_set_header(void* menu, const char* text) {
    (void)menu;
    snprintf(title, sizeof(title), "%s", text);
}
static bool bad_bt_app_take_connection(BadUsbApp* app) {
    if(linked) app->connected_device = 0;
    return linked;
}
#define bad_usb_profiles_number(app, id) 2u
#define HID_EVENT_PRESETS 0x401
#define bad_bt_presets_link(app, linked) ((void)0)
#define bad_bt_presets_open(app, direct) ((void)0)
#define bad_bt_presets_close(app) ((void)0)
#define HID_EVENT_DASHBOARD 0x400
#define DASHBOARD_KEY_BASE 0x500
#define InputKeyLeft 0
#define furi_hal_rtc_get_timestamp() 0u
#define dashboard_open(app) ((app)->dashboard_active = true)
#define dashboard_close(app) ((app)->dashboard_active = false)
#define dashboard_refresh(app) ((void)0)
#define dashboard_action(app, key) ((app)->dashboard_active = false)
#define hid_alloc(dispatcher) (&ui)
#define scene_manager_next_scene(manager, scene) ((void)0)
#define scene_manager_previous_scene(manager) (++rejected)
#define scene_manager_handle_back_event(manager) false
#define scene_manager_handle_custom_event(manager, event) true
#define view_dispatcher_switch_to_view(dispatcher, view) ((void)0)
""" + idle + remote[remote.index("static void bad_usb_remote_update"):] + r"""
int main(void) {
    BadUsbApp app = {.user_hid_cfg.profile = 7};
    app.devices.devices[0].name = "Laptop";
    app.dashboard_direct = true;
    bad_usb_scene_remote_on_enter(&app);
    assert(app.dashboard_active);
    SceneManagerEvent back = {.type = SceneManagerEventTypeBack};
    assert(!bad_usb_scene_remote_on_event(&app, back));
    app.dashboard_direct = false;
    assert(bad_usb_scene_remote_on_event(&app, back));
    assert(!app.dashboard_active && !stops);
    assert(starts == 1 && active && !displayed && strstr(title, "Waiting"));
    linked = true;
    SceneManagerEvent tick = {.type = SceneManagerEventTypeTick};
    bad_usb_scene_remote_on_event(&app, tick);
    assert(displayed && !strcmp(title, "P2  Laptop"));
    linked = false;
    bad_usb_scene_remote_on_event(&app, tick);
    assert(!displayed && app.connected_device == -1);
    bad_usb_scene_remote_on_exit(&app);
    bad_usb_remote_close(&app);
    assert(stops == 1 && releases == 1 && !app.remote);

    BadUsbScript s = {.hid_initialized = true, .hid = &api, .hid_inst = &radio};
    app.bad_usb_script = &s;
    for(int state = BadUsbStateInit; state <= BadUsbStateFileError; ++state) {
        s.st.state = state;
        bool idle = state == BadUsbStateIdle || state == BadUsbStateDone ||
                    state == BadUsbStateNotConnected;
        assert(!!bad_usb_script_idle_ble(&s) == idle);
    }
    s.st.state = BadUsbStateIdle;
    s.start_pending = true;
    bad_usb_scene_remote_on_enter(&app);
    assert(rejected == 1 && !app.remote);
    s.start_pending = false;
    s.hid = NULL;
    assert(!bad_usb_script_idle_ble(&s));
    s.hid = &api;
    linked = true;
    bad_usb_scene_remote_on_enter(&app);
    assert(app.remote->ble_hid_profile == &radio && displayed && starts == 1);
    bad_usb_scene_remote_on_exit(&app);
    assert(!active && releases == 2 && stops == 1 && !app.remote_ble);
    puts("BadBT remote connection ownership and idle guards passed");
}
""")

# Exercise the real navigation and shortcut table separately from the radio lifetime.
menu = section("applications/system/hid_app/hid.h", "enum HidSubmenuIndex", "#ifdef HID_EMBEDDED")
table = remote[remote.index("static const struct"):remote.index("#define DASHBOARD_KEY_BASE")]
shortcut = remote[remote.index("static uint8_t dashboard_shortcut"):remote.index("static void dashboard_refresh")]
action = remote[remote.index("static void dashboard_action"):remote.index("static void bad_usb_remote_update")]
exercise(r"""
#include <assert.h>
#include <stdio.h>
#include "applications/main/bad_usb/helpers/bad_bt_devices.h"
#include "applications/main/bad_usb/helpers/bad_bt_profile_list.h"
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))
typedef enum {InputKeyLeft, InputKeyOk, InputKeyUp, InputKeyDown, InputKeyRight} InputKey;
typedef struct {
    BadBtProfileList profiles;
    BadBtDevices devices;
    uint8_t ble_profile, history_position;
    bool dashboard_active, dashboard_direct;
} BadUsbApp;
static BadBtProfile* bad_usb_profiles_active(BadUsbApp* app) {
    return &app->profiles.items[bad_bt_profile_list_find(&app->profiles, app->ble_profile)];
}
static int selected;
#define scene_manager_handle_custom_event(manager, choice) (selected = (choice))
#define view_dispatcher_switch_to_view(dispatcher, view) (selected = -1)
#define HID_EVENT_PRESETS 0x401
#define bad_bt_presets_open(app, direct) (selected = HID_EVENT_PRESETS)
#define dashboard_refresh(app) ((void)0)
""" + menu + table + shortcut + action + r"""
int main(void) {
    BadUsbApp app = {.ble_profile = 7, .dashboard_active = true, .dashboard_direct = true};
    BadBtProfile first = {.id = 3}, other = {.id = 7, .shortcut = 255};
    bad_bt_profile_list_add(&app.profiles, &first);
    bad_bt_profile_list_add(&app.profiles, &other);
    assert(dashboard_shortcut(&app) == 0);
    dashboard_action(&app, InputKeyRight);
    assert(dashboard_shortcut(&app) == 1 && !app.profiles.items[0].shortcut);
    dashboard_action(&app, InputKeyUp);
    assert(app.history_position == 0);
    app.devices.count = 3;
    app.devices.devices[0].profile = 3;
    app.devices.devices[1].profile = app.devices.devices[2].profile = 7;
    dashboard_action(&app, InputKeyUp);
    assert(app.history_position == 1);
    dashboard_action(&app, InputKeyDown);
    assert(app.history_position == 0);
    bad_bt_profile_list_remove(&app.profiles, 3);
    dashboard_action(&app, InputKeyOk);
    assert(!app.dashboard_active && !app.dashboard_direct && selected == HidSubmenuIndexKeyboard);
    for(size_t i = 2; i < COUNT_OF(shortcuts); ++i) dashboard_action(&app, InputKeyRight);
    dashboard_action(&app, InputKeyOk);
    assert(selected == HID_EVENT_PRESETS);
    dashboard_action(&app, InputKeyRight);
    assert(dashboard_shortcut(&app) == 0);
    dashboard_action(&app, InputKeyLeft);
    assert(selected == -1);
    puts("Dashboard shortcut isolation, invalid settings and history wrap passed");
}
""", base + "helpers/bad_bt_profile_list.c", base + "helpers/bad_bt_devices.c")
