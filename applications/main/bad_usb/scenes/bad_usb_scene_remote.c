#include "../bad_usb_app_i.h"
#include "hid.h"
#include "../views/bad_bt_dashboard.h"
#include "views.h"
#include "../views/bad_bt_presets.h"

// The position in this table is saved per profile. Append new entries at the end.
static const struct {
    const char* label;
    uint32_t index;
} shortcuts[] = {
    {"Media", HidSubmenuIndexMedia},
    {"Keys", HidSubmenuIndexKeyboard},
    {"Mouse", HidSubmenuIndexMouse},
    {"Slides", HidSubmenuIndexKeynote},
    {"PTT", HidSubmenuIndexPushToTalk},
    {"Movie", HidSubmenuIndexMovie},
    {"Nums", HidSubmenuIndexNumpad},
    {"Pads", HID_EVENT_PRESETS},
};

#define DASHBOARD_KEY_BASE 0x500

static bool dashboard_input(InputEvent* event, void* context) {
    BadUsbApp* app = context;
    if(event->key == InputKeyBack || event->type != InputTypeShort) return false;
    view_dispatcher_send_custom_event(app->view_dispatcher, DASHBOARD_KEY_BASE + event->key);
    return true;
}

static uint8_t dashboard_shortcut(BadUsbApp* app) {
    const BadBtProfile* profile = bad_usb_profiles_active(app);
    return profile->shortcut < COUNT_OF(shortcuts) ? profile->shortcut : 0;
}

static void dashboard_refresh(BadUsbApp* app) {
    app->dashboard_updated = furi_hal_rtc_get_timestamp();
    bad_bt_dashboard_update(
        app->dashboard,
        bad_usb_profiles_active(app),
        bad_usb_profiles_number(app, app->ble_profile),
        &app->devices,
        app->remote_connected,
        app->connected_device,
        app->history_position,
        app->dashboard_updated,
        shortcuts[dashboard_shortcut(app)].label);
}

static void dashboard_open(BadUsbApp* app) {
    if(!app->dashboard) {
        app->dashboard = bad_bt_dashboard_alloc();
        view_set_context(app->dashboard, app);
        view_set_input_callback(app->dashboard, dashboard_input);
        view_dispatcher_add_view(app->view_dispatcher, BadUsbAppViewDashboard, app->dashboard);
    }
    app->history_position = 0;
    app->dashboard_active = true;
    dashboard_refresh(app);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewDashboard);
}

static void dashboard_close(BadUsbApp* app) {
    if(!app->dashboard) return;
    view_dispatcher_remove_view(app->view_dispatcher, BadUsbAppViewDashboard);
    view_free(app->dashboard);
    app->dashboard = NULL;
    app->dashboard_active = false;
    app->dashboard_direct = false;
}

static void dashboard_action(BadUsbApp* app, InputKey key) {
    if(key == InputKeyLeft || key == InputKeyOk) {
        app->dashboard_active = false;
        app->dashboard_direct = false;
        if(key == InputKeyLeft) {
            view_dispatcher_switch_to_view(app->view_dispatcher, HidViewSubmenu);
        } else if(shortcuts[dashboard_shortcut(app)].index == HID_EVENT_PRESETS) {
            bad_bt_presets_open(app, true);
        } else {
            scene_manager_handle_custom_event(
                app->remote->scene_manager, shortcuts[dashboard_shortcut(app)].index);
        }
        return;
    }
    if(key == InputKeyRight) {
        BadBtProfile* profile = bad_usb_profiles_active(app);
        profile->shortcut = (dashboard_shortcut(app) + 1) % COUNT_OF(shortcuts);
        // The normal profile save on app exit persists the choice.
    } else if(key == InputKeyUp || key == InputKeyDown) {
        size_t count = bad_bt_devices_count_profile(&app->devices, app->ble_profile);
        if(count) {
            size_t step = key == InputKeyUp ? count - 1 : 1;
            app->history_position = (app->history_position + step) % count;
        }
    }
    dashboard_refresh(app);
}

static void bad_usb_remote_update(BadUsbApp* app, bool force) {
    const BadUsbHidApi* api = bad_usb_hid_get_interface(BadUsbHidInterfaceBle);
    bool linked = api->is_connected(app->remote_ble);
    bool changed = bad_bt_app_take_connection(app);
    if(!linked) app->connected_device = -1;
    if(force || linked != app->remote_connected) {
        app->remote_connected = linked;
        bad_bt_presets_link(app, linked);
        hid_set_connected(app->remote, linked);
        changed = true;
    }
    if(changed) {
        const char* device = !linked ? "Waiting..." :
                             app->connected_device >= 0 ?
                                       app->devices.devices[app->connected_device].name :
                                       "Connected";
        char header[48];
        snprintf(
            header,
            sizeof(header),
            "P%u  %s",
            bad_usb_profiles_number(app, app->ble_profile),
            device);
        submenu_set_header(app->remote->submenu, header);
    }
    if(app->dashboard_active &&
       (changed || furi_hal_rtc_get_timestamp() - app->dashboard_updated >= 10)) {
        if(changed) app->history_position = 0;
        dashboard_refresh(app);
    }
}

void bad_usb_scene_remote_on_enter(void* context) {
    BadUsbApp* app = context;
    const BadUsbHidApi* api = bad_usb_hid_get_interface(BadUsbHidInterfaceBle);
    if(app->bad_usb_script) {
        app->remote_ble = bad_usb_script_idle_ble(app->bad_usb_script);
        if(!app->remote_ble) {
            scene_manager_previous_scene(app->scene_manager);
            return;
        }
    } else {
        app->connected_device = -1;
        BadUsbHidConfig cfg = app->user_hid_cfg;
        app->remote_ble = api->init(&cfg);
    }
    FuriHalBleProfileBase* profile = bad_usb_hid_remote_mode(app->remote_ble, true);
    app->remote = hid_alloc(app->view_dispatcher);
    app->remote->ble_hid_profile = profile;
    scene_manager_next_scene(app->remote->scene_manager, HidSceneStart);
    bad_usb_remote_update(app, true);
    if(app->dashboard_direct) dashboard_open(app);
}

bool bad_usb_scene_remote_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    if(event.type == SceneManagerEventTypeTick) {
        bad_usb_remote_update(app, false);
    } else if(event.type == SceneManagerEventTypeBack) {
        if(app->dashboard_active) {
            if(app->dashboard_direct) return false;
            dashboard_action(app, InputKeyLeft);
            return true;
        }
        bool handled = scene_manager_handle_back_event(app->remote->scene_manager);
        if(handled) bad_usb_remote_update(app, true);
        return handled;
    } else if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == HID_EVENT_PRESETS) {
            bad_bt_presets_open(app, false);
            return true;
        }
        if(event.event == HID_EVENT_DASHBOARD) {
            dashboard_open(app);
            return true;
        }
        if(event.event >= DASHBOARD_KEY_BASE) {
            if(app->dashboard_active) dashboard_action(app, event.event - DASHBOARD_KEY_BASE);
            return true;
        }
        return scene_manager_handle_custom_event(app->remote->scene_manager, event.event);
    }
    return false;
}

void bad_usb_remote_close(BadUsbApp* app) {
    if(!app->remote) return;
    // Leave any active control and stop its timers before releasing the link.
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewLoading);
    bad_bt_presets_close(app);
    dashboard_close(app);
    hid_free(app->remote);
    app->remote = NULL;
    const BadUsbHidApi* api = bad_usb_hid_get_interface(BadUsbHidInterfaceBle);
    api->release_all(app->remote_ble);
    if(app->bad_usb_script) {
        bad_usb_hid_remote_mode(app->remote_ble, false);
    } else {
        api->deinit(app->remote_ble);
        app->connected_device = -1;
    }
    app->remote_ble = NULL;
}

void bad_usb_scene_remote_on_exit(void* context) {
    bad_usb_remote_close(context);
}
