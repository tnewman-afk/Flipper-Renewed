#include "esp_backup_view.h"

#include <furi.h>
#include <gui/elements.h>

#define ESP_BACKUP_VIEW_LINE_LEN 40

struct EspBackupView {
    View* view;
    EspBackupViewBackCallback back_callback;
    void* back_context;
};

typedef struct {
    char title[24];
    char line1[ESP_BACKUP_VIEW_LINE_LEN];
    char line2[ESP_BACKUP_VIEW_LINE_LEN];
    float progress;
    bool done;
} EspBackupViewModel;

static void esp_backup_view_draw(Canvas* canvas, void* context) {
    EspBackupViewModel* model = context;

    canvas_clear(canvas);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 64, 1, AlignCenter, AlignTop, model->title);

    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 17, AlignCenter, AlignTop, model->line1);
    canvas_draw_str_aligned(canvas, 64, 28, AlignCenter, AlignTop, model->line2);
    if(model->progress >= 0.0f) {
        elements_progress_bar(canvas, 4, 40, 120, model->progress);
    }
    canvas_draw_str_aligned(
        canvas, 64, 63, AlignCenter, AlignBottom, model->done ? "Back: return" : "Back: cancel");
}

static bool esp_backup_view_input(InputEvent* event, void* context) {
    EspBackupView* instance = context;
    if(event->key == InputKeyBack && event->type == InputTypeShort) {
        // Consumed: the owner keeps us on screen. Otherwise the dispatcher goes back
        return instance->back_callback && instance->back_callback(instance->back_context);
    }
    return false;
}

EspBackupView* esp_backup_view_alloc(void) {
    EspBackupView* instance = malloc(sizeof(EspBackupView));
    instance->view = view_alloc();
    view_allocate_model(instance->view, ViewModelTypeLocking, sizeof(EspBackupViewModel));
    view_set_context(instance->view, instance);
    view_set_draw_callback(instance->view, esp_backup_view_draw);
    view_set_input_callback(instance->view, esp_backup_view_input);
    esp_backup_view_reset(instance, "");
    return instance;
}

void esp_backup_view_free(EspBackupView* instance) {
    furi_check(instance);
    view_free(instance->view);
    free(instance);
}

View* esp_backup_view_get_view(EspBackupView* instance) {
    furi_check(instance);
    return instance->view;
}

void esp_backup_view_set_back_callback(
    EspBackupView* instance,
    EspBackupViewBackCallback callback,
    void* context) {
    furi_check(instance);
    instance->back_callback = callback;
    instance->back_context = context;
}

void esp_backup_view_reset(EspBackupView* instance, const char* title) {
    furi_check(instance);
    with_view_model(
        instance->view,
        EspBackupViewModel * model,
        {
            strlcpy(model->title, title, sizeof(model->title));
            model->line1[0] = '\0';
            model->line2[0] = '\0';
            model->progress = -1.0f;
            model->done = false;
        },
        true);
}

void esp_backup_view_set_status(EspBackupView* instance, const char* line1, const char* line2) {
    furi_check(instance);
    with_view_model(
        instance->view,
        EspBackupViewModel * model,
        {
            if(line1) strlcpy(model->line1, line1, sizeof(model->line1));
            if(line2) strlcpy(model->line2, line2, sizeof(model->line2));
        },
        true);
}

void esp_backup_view_set_progress(EspBackupView* instance, float progress) {
    furi_check(instance);
    with_view_model(
        instance->view,
        EspBackupViewModel * model,
        { model->progress = progress > 1.0f ? 1.0f : progress; },
        true);
}

void esp_backup_view_set_done(EspBackupView* instance) {
    furi_check(instance);
    with_view_model(instance->view, EspBackupViewModel * model, { model->done = true; }, true);
}
