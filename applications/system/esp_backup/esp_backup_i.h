#pragma once

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/widget.h>
#include <dialogs/dialogs.h>
#include <storage/storage.h>
#include <notification/notification_messages.h>
#include <expansion/expansion.h>

#include "esp_backup_view.h"

#define ESP_BACKUP_FOLDER    EXT_PATH("apps_data/esp_backup")
#define ESP_BACKUP_EXTENSION ".bin"

typedef enum {
    EspBackupViewMenu,
    EspBackupViewProgress,
    EspBackupViewHelp,
} EspBackupViewId;

typedef enum {
    EspBackupJobDetect,
    EspBackupJobBackup,
    EspBackupJobRestore,
} EspBackupJob;

typedef struct {
    Gui* gui;
    ViewDispatcher* view_dispatcher;
    Submenu* menu;
    Widget* help;
    EspBackupView* progress;

    DialogsApp* dialogs;
    Storage* storage;
    NotificationApp* notification;
    Expansion* expansion;

    FuriThread* worker;
    EspBackupJob job;
    FuriString* restore_path;
    volatile bool cancel;
    volatile bool busy;
} EspBackupApp;

/** Run app->job on the worker thread, reporting through app->progress */
void esp_backup_worker_start(EspBackupApp* app);

/** Ask the running job to stop and wait for it */
void esp_backup_worker_stop(EspBackupApp* app);
