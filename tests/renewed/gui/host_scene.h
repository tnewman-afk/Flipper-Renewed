#pragma once
/* A screen to render on the host: draw(canvas, state) for state in [0, states). */
#include <gui/canvas.h>
#include <gui/elements.h>
#include <assets_icons.h>

typedef struct {
    const char* name;
    int states;
    void (*draw)(Canvas* canvas, int state);
} HostScene;

/* Scenes register with HOST_SCENE(name, states); render.py collects them. */
#define HOST_SCENE(scene_name, scene_states)                       \
    static void scene_name##_draw(Canvas* canvas, int state);      \
    const HostScene host_scene_##scene_name = {                    \
        .name = #scene_name,                                       \
        .states = (scene_states),                                  \
        .draw = scene_name##_draw,                                 \
    };                                                             \
    static void scene_name##_draw(Canvas* canvas, int state)
