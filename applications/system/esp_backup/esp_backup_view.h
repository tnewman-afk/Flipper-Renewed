#pragma once

#include <gui/view.h>

typedef struct EspBackupView EspBackupView;

/** Called on Back. Return true to stay on the view (e.g. to cancel running work instead) */
typedef bool (*EspBackupViewBackCallback)(void* context);

EspBackupView* esp_backup_view_alloc(void);

void esp_backup_view_free(EspBackupView* view);

View* esp_backup_view_get_view(EspBackupView* view);

void esp_backup_view_set_back_callback(
    EspBackupView* view,
    EspBackupViewBackCallback callback,
    void* context);

/** Start a new task: sets the title, clears the status, hides the bar */
void esp_backup_view_reset(EspBackupView* view, const char* title);

/** Two short status lines; either may be NULL to leave it unchanged */
void esp_backup_view_set_status(EspBackupView* view, const char* line1, const char* line2);

/** 0..1 shows the bar, negative hides it */
void esp_backup_view_set_progress(EspBackupView* view, float progress);

/** Mark the task finished, so the footer says Back returns */
void esp_backup_view_set_done(EspBackupView* view);
