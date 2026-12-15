/* Host View: enough of gui/view.c for modules (menu, submenu, ...) to run unchanged.
 * Scenes call host_view_input() to press keys and host_view_draw() to render. */
#include <furi.h>
#include <gui/view.h>
#include <locale/locale.h>
#include <dolphin/dolphin_i.h>
#include "host_view.h"

struct View {
    ViewDrawCallback draw;
    ViewInputCallback input;
    ViewCallback enter;
    ViewCallback exit;
    void* context;
    void* model;
};

View* view_alloc(void) {
    return calloc(1, sizeof(View));
}

void view_free(View* view) {
    free(view->model);
    free(view);
}

void view_tie_icon_animation(View* view, IconAnimation* icon_animation) {
    (void)view;
    (void)icon_animation;
}

void view_set_draw_callback(View* view, ViewDrawCallback callback) {
    view->draw = callback;
}

void view_set_input_callback(View* view, ViewInputCallback callback) {
    view->input = callback;
}

void view_set_enter_callback(View* view, ViewCallback callback) {
    view->enter = callback;
}

void view_set_exit_callback(View* view, ViewCallback callback) {
    view->exit = callback;
}

void view_set_context(View* view, void* context) {
    view->context = context;
}

void view_set_previous_callback(View* view, ViewNavigationCallback callback) {
    (void)view;
    (void)callback;
}

void view_set_orientation(View* view, ViewOrientation orientation) {
    (void)view;
    (void)orientation;
}

void view_allocate_model(View* view, ViewModelType type, size_t size) {
    (void)type;
    view->model = calloc(1, size);
}

void view_free_model(View* view) {
    free(view->model);
    view->model = NULL;
}

void* view_get_model(View* view) {
    return view->model;
}

void view_commit_model(View* view, bool update) {
    (void)view;
    (void)update;
}

void host_view_enter(View* view) {
    if(view->enter) view->enter(view->context);
}

bool host_view_input(View* view, InputKey key, InputType type) {
    InputEvent event = {.key = key, .type = type};
    return view->input ? view->input(&event, view->context) : false;
}

void host_view_press(View* view, InputKey key) {
    host_view_input(view, key, InputTypePress);
    host_view_input(view, key, InputTypeShort);
    host_view_input(view, key, InputTypeRelease);
}

void host_view_draw(View* view, Canvas* canvas) {
    if(view->draw) view->draw(canvas, view->model);
}

LocaleTimeFormat locale_get_time_format(void) {
    return LocaleTimeFormat24h;
}

uint8_t dolphin_get_level(uint32_t icounter) {
    (void)icounter;
    return 7;
}
