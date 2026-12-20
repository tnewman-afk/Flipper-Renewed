#include "../helpers/ducky_script.h"
#include "../bad_usb_app_i.h"
#include "../views/bad_usb_view.h"
#include <furi_hal.h>
#include "toolbox/path.h"

void bad_usb_scene_work_button_callback(InputKey key, void* context) {
    furi_assert(context);
    BadUsbApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, key);
}

static void bad_usb_scene_work_update_target(BadUsbApp* app) {
    const char* device = app->connected_device >= 0 ?
                             app->devices.devices[app->connected_device].name :
                             NULL;
    // The view shows P1, P2... by position in the list
    bad_usb_view_set_ble_target(
        app->bad_usb_view, bad_usb_profiles_number(app, app->ble_profile) - 1, device);
}

bool bad_usb_scene_work_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == InputKeyUp) {
            if(app->interface == BadUsbHidInterfaceBle) {
                BadUsbState* state = bad_usb_script_get_state(app->bad_usb_script);
                if(state->state == BadUsbStateNotConnected ||
                   state->state == BadUsbStateWillRun) {
                    app->swift_pair_active = !app->swift_pair_active;
                    app->script_hid_cfg.ble_swift_pair = app->swift_pair_active;
                    gap_set_swift_pair(app->swift_pair_active);
                    bad_usb_view_set_swift_pair(app->bad_usb_view, app->swift_pair_active);
                }
            }
            consumed = true;
        } else if(event.event == InputKeyDown) {
            // Every paired device, and the profile each one needs
            if(app->interface == BadUsbHidInterfaceBle &&
               bad_usb_view_is_idle_state(app->bad_usb_view)) {
                bad_usb_script_close(app->bad_usb_script);
                app->bad_usb_script = NULL;
                scene_manager_set_scene_state(app->scene_manager, BadUsbSceneDevices, 0);
                scene_manager_next_scene(app->scene_manager, BadUsbSceneDevices);
            }
            consumed = true;
        } else if(event.event == InputKeyLeft) {
            if(bad_usb_view_is_idle_state(app->bad_usb_view)) {
                bad_usb_script_close(app->bad_usb_script);
                app->bad_usb_script = NULL;

                scene_manager_set_scene_state(app->scene_manager, BadUsbSceneConfig, 0);
                scene_manager_next_scene(app->scene_manager, BadUsbSceneConfig);
            }
            consumed = true;
        } else if(event.event == InputKeyOk) {
            bad_usb_script_start_stop(app->bad_usb_script);
            consumed = true;
        } else if(event.event == InputKeyRight) {
            if(bad_usb_view_is_idle_state(app->bad_usb_view)) {
                bad_usb_set_interface(
                    app,
                    app->interface == BadUsbHidInterfaceBle ? BadUsbHidInterfaceUsb :
                                                              BadUsbHidInterfaceBle);
                app->swift_pair_active = app->user_hid_cfg.ble_swift_pair;
                app->script_hid_cfg.ble_swift_pair = app->swift_pair_active;
                bad_usb_view_set_swift_pair(app->bad_usb_view, app->swift_pair_active);
                bad_usb_script_close(app->bad_usb_script);
                app->bad_usb_script = bad_usb_script_open(
                    app->file_path,
                    &app->interface,
                    &app->script_hid_cfg,
                    false,
                    app->keyboard_layout);
            } else {
                bad_usb_script_pause_resume(app->bad_usb_script);
            }
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeTick) {
        BadUsbState* state = bad_usb_script_get_state(app->bad_usb_script);
        bad_usb_view_set_state(app->bad_usb_view, state);
        bad_usb_view_set_interface(app->bad_usb_view, app->interface);
        if(state->state == BadUsbStateNotConnected) {
            app->connected_device = -1;
        } else if(
            app->interface == BadUsbHidInterfaceBle && state->state != BadUsbStateWillRun &&
            app->swift_pair_active && !app->user_hid_cfg.ble_swift_pair) {
            // Stop a one-shot Swift Pair prompt once the host connects
            app->swift_pair_active = false;
            app->script_hid_cfg.ble_swift_pair = false;
            gap_set_swift_pair(false);
            bad_usb_view_set_swift_pair(app->bad_usb_view, false);
        }
        bad_bt_app_take_connection(app);
        bad_usb_scene_work_update_target(app);
    }
    return consumed;
}

void bad_usb_scene_work_on_enter(void* context) {
    BadUsbApp* app = context;

    bad_usb_view_set_interface(app->bad_usb_view, app->interface);

    // Opening script the first time:
    // - copy user settings as base config
    // - load ID/BLE_ID/BT_ID config if present
    // Then disable this until next script selected so user can customize options
    bool first_script_load = scene_manager_get_scene_state(app->scene_manager, BadUsbSceneWork);
    if(first_script_load) {
        memcpy(&app->script_hid_cfg, &app->user_hid_cfg, sizeof(app->script_hid_cfg));
        scene_manager_set_scene_state(app->scene_manager, BadUsbSceneWork, false);
    }
    app->swift_pair_active = app->user_hid_cfg.ble_swift_pair;
    app->script_hid_cfg.ble_swift_pair = app->swift_pair_active;
    bad_usb_view_set_swift_pair(app->bad_usb_view, app->swift_pair_active);
    // Interface and config are passed as pointers as ID/BLE_ID/BT_ID config can modify them
    app->bad_usb_script = bad_usb_script_open(
        app->file_path,
        &app->interface,
        &app->script_hid_cfg,
        first_script_load,
        app->keyboard_layout);

    FuriString* file_name;
    file_name = furi_string_alloc();
    path_extract_filename(app->file_path, file_name, true);
    bad_usb_view_set_file_name(app->bad_usb_view, furi_string_get_cstr(file_name));
    furi_string_free(file_name);

    FuriString* layout;
    layout = furi_string_alloc();
    path_extract_filename(app->keyboard_layout, layout, true);
    bad_usb_view_set_layout(app->bad_usb_view, furi_string_get_cstr(layout));
    furi_string_free(layout);

    bad_usb_view_set_state(app->bad_usb_view, bad_usb_script_get_state(app->bad_usb_script));
    bad_usb_scene_work_update_target(app);

    bad_usb_view_set_button_callback(app->bad_usb_view, bad_usb_scene_work_button_callback, app);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewWork);
}

void bad_usb_scene_work_on_exit(void* context) {
    UNUSED(context);
}
