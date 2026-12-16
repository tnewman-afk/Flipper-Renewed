#include "../wifi_marauder_app_i.h"
#include "../helpers/wifi_marauder_ep_storage.h"

// Entries in the Evil Portal menu. Keep in sync with the submenu_add_item
// calls below.
typedef enum {
    EvilPortalMenuStart,
    EvilPortalMenuStop,
    EvilPortalMenuSetAp,
    EvilPortalMenuSelectHtml,
    EvilPortalMenuSelectProfile,
    EvilPortalMenuSaveProfile,
} EvilPortalMenuIndex;

static void wifi_marauder_scene_evil_portal_callback(void* context, uint32_t index) {
    WifiMarauderApp* app = context;

    // Remember which row we were on so BACK restores the cursor.
    scene_manager_set_scene_state(app->scene_manager, WifiMarauderSceneEvilPortal, index);

    switch(index) {
    case EvilPortalMenuStart:
        // Stream the active AP name + HTML first (ep_prestart), then let the
        // normal console flow send "evilportal -c start" (with -serial/dump
        // saving handled as usual). This is what stops the board complaining
        // that it "needs an AP config".
        app->selected_tx_string = "evilportal -c start";
        app->is_command = true;
        app->is_custom_tx_string = false;
        app->focus_console_start = false;
        app->show_stopscan_tip = true;
        app->ep_prestart = true;
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneConsoleOutput);
        break;
    case EvilPortalMenuStop:
        app->selected_tx_string = "stopscan";
        app->is_command = true;
        app->is_custom_tx_string = false;
        app->focus_console_start = true;
        app->show_stopscan_tip = false;
        app->ep_prestart = false;
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneConsoleOutput);
        break;
    case EvilPortalMenuSetAp:
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneEpSetAp);
        break;
    case EvilPortalMenuSelectHtml:
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneEpSelectHtml);
        break;
    case EvilPortalMenuSelectProfile:
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneEpSelectProfile);
        break;
    case EvilPortalMenuSaveProfile:
        scene_manager_next_scene(app->scene_manager, WifiMarauderSceneEpSaveProfile);
        break;
    default:
        break;
    }
}

void wifi_marauder_scene_evil_portal_on_enter(void* context) {
    WifiMarauderApp* app = context;
    Submenu* submenu = app->submenu;

    wifi_marauder_ep_create_folders(app);

    submenu_reset(submenu);

    // Show the AP name that "Start portal" will use, so the current setup is
    // visible at a glance.
    FuriString* ap_name = furi_string_alloc();
    wifi_marauder_ep_read_ap_name(app, ap_name);
    FuriString* header = furi_string_alloc();
    furi_string_printf(header, "Evil Portal (AP: %s)", furi_string_get_cstr(ap_name));
    submenu_set_header(submenu, furi_string_get_cstr(header));
    furi_string_free(header);
    furi_string_free(ap_name);

    submenu_add_item(
        submenu, "Start portal", EvilPortalMenuStart, wifi_marauder_scene_evil_portal_callback, app);
    submenu_add_item(
        submenu, "Stop portal", EvilPortalMenuStop, wifi_marauder_scene_evil_portal_callback, app);
    submenu_add_item(
        submenu, "Set AP name", EvilPortalMenuSetAp, wifi_marauder_scene_evil_portal_callback, app);
    submenu_add_item(
        submenu,
        "Select HTML",
        EvilPortalMenuSelectHtml,
        wifi_marauder_scene_evil_portal_callback,
        app);
    submenu_add_item(
        submenu,
        "Select profile",
        EvilPortalMenuSelectProfile,
        wifi_marauder_scene_evil_portal_callback,
        app);
    submenu_add_item(
        submenu,
        "Save as profile",
        EvilPortalMenuSaveProfile,
        wifi_marauder_scene_evil_portal_callback,
        app);

    submenu_set_selected_item(
        submenu, scene_manager_get_scene_state(app->scene_manager, WifiMarauderSceneEvilPortal));

    view_dispatcher_switch_to_view(app->view_dispatcher, WifiMarauderAppViewSubmenu);
}

bool wifi_marauder_scene_evil_portal_on_event(void* context, SceneManagerEvent event) {
    UNUSED(context);
    UNUSED(event);
    return false;
}

void wifi_marauder_scene_evil_portal_on_exit(void* context) {
    WifiMarauderApp* app = context;
    submenu_reset(app->submenu);
}
