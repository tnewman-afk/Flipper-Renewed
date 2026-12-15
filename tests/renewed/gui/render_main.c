/* Renders every registered scene state into <outdir>/<scene>_<state>.raw (1024-byte u8g2 page buffer). */
#include <gui/canvas_i.h>
#include <furi_hal.h>
#include "host_scene.h"

extern const HostScene* const host_scenes[];
extern const size_t host_scene_count;

int main(int argc, char** argv) {
    if(argc < 2) {
        fprintf(stderr, "usage: %s <outdir> [scene-filter]\n", argv[0]);
        return 1;
    }
    const char* outdir = argv[1];
    const char* filter = argc > 2 ? argv[2] : NULL;

    Canvas* canvas = canvas_init();
    for(size_t i = 0; i < host_scene_count; i++) {
        const HostScene* scene = host_scenes[i];
        if(filter && !strstr(scene->name, filter)) continue;
        for(int state = 0; state < scene->states; state++) {
            canvas_reset(canvas);
            canvas_frame_set(canvas, 0, 0, 128, 64);
            scene->draw(canvas, state);
            char path[512];
            snprintf(path, sizeof(path), "%s/%s_%02d.raw", outdir, scene->name, state);
            FILE* file = fopen(path, "wb");
            if(!file) {
                fprintf(stderr, "cannot write %s\n", path);
                return 1;
            }
            fwrite(canvas_get_buffer(canvas), 1, canvas_get_buffer_size(canvas), file);
            fclose(file);
        }
    }
    canvas_free(canvas);
    return 0;
}
