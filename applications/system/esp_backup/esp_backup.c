#include "esp_backup_i.h"

#include <esp_backup_icons.h>

typedef enum {
    EspBackupMenuDetect,
    EspBackupMenuBackup,
    EspBackupMenuRestore,
    EspBackupMenuHelp,
} EspBackupMenuIndex;

static const char* const esp_backup_help_text =
    "\e#Connect\e#\n"
    "3.3V UART, shared GND.\n"
    "ESP RX to 13, TX to 14.\n"
    "LPUART: RX to 15, TX to 16.\n"
    "Use 5V supply only on boards\n"
    "designed for 5V power.\n"
    "\e#Download mode\e#\n"
    "Hold BOOT, tap RESET, let go\n"
    "of BOOT before each job.\n"
    "\e#Backups\e#\n"
    "Keep the RN1 file name for\n"
    "integrity checks. Saved in\n"
    "apps_data/esp_backup.\n"
    "Restore replaces all ESP data.\n"
    "Do not interrupt a restore.";

static void esp_backup_start_job(EspBackupApp* app, EspBackupJob job, const char* title) {
    esp_backup_worker_stop(app);
    app->job = job;
    esp_backup_view_reset(app->progress, title);
    view_dispatcher_switch_to_view(app->view_dispatcher, EspBackupViewProgress);
    esp_backup_worker_start(app);
}

static bool esp_backup_choose_restore(EspBackupApp* app) {
    DialogsFileBrowserOptions options;
    dialog_file_browser_set_basic_options(&options, ESP_BACKUP_EXTENSION, &I_esp_chip_10px);
    options.base_path = ESP_BACKUP_FOLDER;
    options.hide_ext = false;
    furi_string_set(app->restore_path, ESP_BACKUP_FOLDER);
    if(!dialog_file_browser_show(app->dialogs, app->restore_path, app->restore_path, &options)) {
        return false;
    }

    const char* name = strrchr(furi_string_get_cstr(app->restore_path), '/');
    const bool tagged = name && !strncasecmp(name + 1, "RN1_", 4);
    DialogMessage* message = dialog_message_alloc();
    dialog_message_set_header(message, "Restore this backup?", 64, 0, AlignCenter, AlignTop);
    dialog_message_set_text(
        message,
        tagged ? "Replaces all ESP data.\nKeep power connected." :
                 "No saved checksum or\nchip ID. Replaces ALL\nESP data. Trusted file?",
        64,
        34,
        AlignCenter,
        AlignCenter);
    dialog_message_set_buttons(message, "Cancel", NULL, "Restore");
    const bool confirmed = dialog_message_show(app->dialogs, message) == DialogMessageButtonRight;
    dialog_message_free(message);
    return confirmed;
}

static void esp_backup_menu_callback(void* context, uint32_t index) {
    EspBackupApp* app = context;
    switch(index) {
    case EspBackupMenuDetect:
        esp_backup_start_job(app, EspBackupJobDetect, "Detect Board");
        break;
    case EspBackupMenuBackup:
        esp_backup_start_job(app, EspBackupJobBackup, "Back Up Firmware");
        break;
    case EspBackupMenuRestore:
        if(esp_backup_choose_restore(app)) {
            esp_backup_start_job(app, EspBackupJobRestore, "Restore Backup");
        }
        break;
    case EspBackupMenuHelp:
        view_dispatcher_switch_to_view(app->view_dispatcher, EspBackupViewHelp);
        break;
    default:
        break;
    }
}

// Back on the progress screen cancels running work instead of leaving it
static bool esp_backup_progress_back(void* context) {
    EspBackupApp* app = context;
    if(app->busy) {
        app->cancel = true;
        return true;
    }
    return false;
}

static uint32_t esp_backup_exit(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

static uint32_t esp_backup_back_to_menu(void* context) {
    UNUSED(context);
    return EspBackupViewMenu;
}

static EspBackupApp* esp_backup_app_alloc(void) {
    EspBackupApp* app = malloc(sizeof(EspBackupApp));

    app->gui = furi_record_open(RECORD_GUI);
    app->dialogs = furi_record_open(RECORD_DIALOGS);
    app->storage = furi_record_open(RECORD_STORAGE);
    app->notification = furi_record_open(RECORD_NOTIFICATION);
    // The expansion service listens on the same UART for modules
    app->expansion = furi_record_open(RECORD_EXPANSION);
    expansion_disable(app->expansion);

    app->restore_path = furi_string_alloc();
    app->worker = NULL;
    app->busy = false;
    app->cancel = false;

    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->menu = submenu_alloc();
    submenu_set_header(app->menu, "ESP Backup & Restore");
    submenu_add_item(
        app->menu, "Detect Board", EspBackupMenuDetect, esp_backup_menu_callback, app);
    submenu_add_item(
        app->menu, "Back Up Firmware", EspBackupMenuBackup, esp_backup_menu_callback, app);
    submenu_add_item(
        app->menu, "Restore Backup", EspBackupMenuRestore, esp_backup_menu_callback, app);
    submenu_add_item(
        app->menu, "How to Connect", EspBackupMenuHelp, esp_backup_menu_callback, app);
    view_set_previous_callback(submenu_get_view(app->menu), esp_backup_exit);
    view_dispatcher_add_view(app->view_dispatcher, EspBackupViewMenu, submenu_get_view(app->menu));

    app->progress = esp_backup_view_alloc();
    esp_backup_view_set_back_callback(app->progress, esp_backup_progress_back, app);
    view_set_previous_callback(esp_backup_view_get_view(app->progress), esp_backup_back_to_menu);
    view_dispatcher_add_view(
        app->view_dispatcher, EspBackupViewProgress, esp_backup_view_get_view(app->progress));

    app->help = widget_alloc();
    widget_add_text_scroll_element(app->help, 0, 0, 128, 64, esp_backup_help_text);
    view_set_previous_callback(widget_get_view(app->help), esp_backup_back_to_menu);
    view_dispatcher_add_view(app->view_dispatcher, EspBackupViewHelp, widget_get_view(app->help));

    view_dispatcher_switch_to_view(app->view_dispatcher, EspBackupViewMenu);
    return app;
}

static void esp_backup_app_free(EspBackupApp* app) {
    esp_backup_worker_stop(app);

    view_dispatcher_remove_view(app->view_dispatcher, EspBackupViewMenu);
    view_dispatcher_remove_view(app->view_dispatcher, EspBackupViewProgress);
    view_dispatcher_remove_view(app->view_dispatcher, EspBackupViewHelp);
    submenu_free(app->menu);
    esp_backup_view_free(app->progress);
    widget_free(app->help);
    view_dispatcher_free(app->view_dispatcher);

    furi_string_free(app->restore_path);

    expansion_enable(app->expansion);
    furi_record_close(RECORD_EXPANSION);
    furi_record_close(RECORD_NOTIFICATION);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_GUI);

    free(app);
}

int32_t esp_backup_app(void* p) {
    UNUSED(p);
    EspBackupApp* app = esp_backup_app_alloc();
    view_dispatcher_run(app->view_dispatcher);
    esp_backup_app_free(app);
    return 0;
}
