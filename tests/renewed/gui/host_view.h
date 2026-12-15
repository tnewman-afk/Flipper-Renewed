#pragma once
#include <gui/view.h>

/** Press and release a key as a short press, the way the input service reports it */
void host_view_press(View* view, InputKey key);
bool host_view_input(View* view, InputKey key, InputType type);
void host_view_enter(View* view);
void host_view_draw(View* view, Canvas* canvas);
