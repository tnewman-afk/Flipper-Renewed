#include "../bad_usb_app_i.h"

enum {
    HomeDashboard = 0x300
};

static void bad_usb_home_select(void* context, uint32_t index) {
    BadUsbApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

void bad_usb_scene_home_on_enter(void* context) {
    BadUsbApp* app = context;
    Submenu* menu = app->submenu;
    char label[40];
    snprintf(
        label,
        sizeof(label),
        "BadBT  P%u  %s",
        bad_usb_profiles_number(app, app->ble_profile),
        bad_bt_app_profile_label(app, app->ble_profile));
    submenu_set_header(menu, label);
    submenu_add_item(menu, "Scripts", BadUsbSceneFileSelect, bad_usb_home_select, app);
    submenu_add_item(menu, "BT Dashboard", HomeDashboard, bad_usb_home_select, app);
    submenu_add_item(menu, "BT Remote", BadUsbSceneRemote, bad_usb_home_select, app);
    submenu_add_item(menu, "Profiles & Devices", BadUsbSceneDevices, bad_usb_home_select, app);
    uint32_t selected = scene_manager_get_scene_state(app->scene_manager, BadUsbSceneHome);
    submenu_set_selected_item(menu, selected ? selected : BadUsbSceneFileSelect);
    view_dispatcher_switch_to_view(app->view_dispatcher, BadUsbAppViewSubmenu);
}

bool bad_usb_scene_home_on_event(void* context, SceneManagerEvent event) {
    BadUsbApp* app = context;
    if(event.type != SceneManagerEventTypeCustom) return false;
    if(event.event != BadUsbSceneRemote && event.event != BadUsbSceneFileSelect &&
       event.event != BadUsbSceneDevices && event.event != HomeDashboard)
        return false;
    scene_manager_set_scene_state(app->scene_manager, BadUsbSceneHome, event.event);
    scene_manager_set_scene_state(app->scene_manager, BadUsbSceneDevices, 0);
    app->dashboard_direct = event.event == HomeDashboard;
    scene_manager_next_scene(
        app->scene_manager, app->dashboard_direct ? BadUsbSceneRemote : event.event);
    return true;
}

void bad_usb_scene_home_on_exit(void* context) {
    BadUsbApp* app = context;
    submenu_reset(app->submenu);
}
