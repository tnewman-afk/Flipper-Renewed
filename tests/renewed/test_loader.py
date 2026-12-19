"""Check loader rejection, progress and animated view lifetime on a simulated pack reload."""
from host import ROOT, section, exercise

LOADER = "applications/services/loader/loader.c"
FAP = "lib/flipper_application/flipper_application.c"
GUI = "applications/services/gui/"

exercise(r"""
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAX(a, b) ((a) > (b) ? (a) : (b))
typedef struct { int loading; } Loader;
static size_t updates, titles, available, largest;
static float last;
#define loading_set_text(x,y) ((void)(x), (void)(y), ++titles)
#define loading_set_progress(x,y) ((void)(x), ++updates, last=(y))
#define memmgr_get_free_heap() available
#define memmgr_heap_get_max_free_block() largest
""" + section(LOADER, "static void loader_assets_progress(", "static LoaderMessageLoaderStatusResult loader_start_external_app(")
    + r"""
typedef struct { uint16_t stack_size; char name[32]; } FlipperApplicationManifestOfw;
typedef struct { uint16_t stack_size; char name[32]; uint16_t flags; } FlipperApplicationManifestEx;
typedef FlipperApplicationManifestEx FlipperApplicationManifest;
#define FlipperApplicationFlagDefault 0
typedef FlipperApplicationManifest File;
#define storage_file_seek(f,o,t) ((o)==0)
#define storage_file_read(f,m,s) (memcpy(m,f,s), (s))
""" + section(FAP, "static bool flipper_application_process_manifest_section(", "// we can't use")
    + r"""
typedef struct { uint16_t width, height; uint8_t frame_count, frame_rate; } Icon;
typedef Icon AssetIconInfo;
typedef struct IconAnimation IconAnimation;
typedef void (*IconAnimationCallback)(IconAnimation*, void*);
typedef int FuriTimer;
static Icon* replacement;
static uint32_t delay;
static AssetIconInfo asset_packs_icon_info(const Icon* original) {
    return replacement ? *replacement : *original;
}
#define furi_assert assert
#define furi_check assert
#define furi_timer_alloc(...) NULL
#define furi_timer_free(x) ((void)(x))
#define furi_timer_start(t,n) ((void)(t), delay=(n), 0)
#define furi_timer_stop(t) ((void)(t))
#define furi_kernel_get_tick_frequency() 1000U
#define FuriStatusOk 0
void icon_animation_stop(IconAnimation*);
#define malloc(n) calloc(1, n)
""" + section(GUI + "icon_animation_i.h", "struct IconAnimation {", "/** Advance to next frame")
    + (ROOT / (GUI + "icon_animation.c")).read_text(encoding="utf-8").split("#include <momentum/asset_packs_i.h>")[1]
    + r"""
int main(void) {
    Loader l = {0};
    loader_assets_progress(&l, 0, 0);
    assert(updates == 0);
    for(size_t i = 0; i <= 1000; i++) loader_assets_progress(&l, i, 1000);
    assert(updates == 101 && titles == 1 && last == 1);
    available = 5120; largest = 4112;
    assert(loader_has_thread_memory(4096, NULL));
    assert(!loader_has_thread_memory(4096, "argument"));
    largest = 4000; available = 65000;
    assert(!loader_has_thread_memory(4096, NULL));
    assert(!loader_has_thread_memory(65532, NULL));
    File file = {.stack_size = 1025, .flags = 3}, out = {0};
    memset(file.name, 'x', sizeof(file.name));
    assert(!flipper_application_process_manifest_section(&file, 0, sizeof(file), &out));
    file.stack_size = 1024;
    assert(flipper_application_process_manifest_section(&file, 0, sizeof(file), &out));
    assert(out.name[31] == 0 && out.flags == 3);
    assert(flipper_application_process_manifest_section(&file, 0, sizeof(FlipperApplicationManifestOfw), &out));
    assert(out.flags == 0);
    assert(!flipper_application_process_manifest_section(&file, 0, sizeof(file)+1, &out));
    const Icon base = {24,24,2,5};
    replacement = malloc(sizeof(Icon));
    *replacement = (Icon){16,16,9,20};
    IconAnimation* a = icon_animation_alloc(&base);
    icon_animation_start(a);
    assert(delay == 50 && icon_animation_get_width(a) == 16);
    free(replacement);
    replacement = NULL;
    for(size_t i=0;i<8;i++) icon_animation_timer_callback(a);
    assert(a->icon == &base && icon_animation_is_last_frame(a));
    assert(icon_animation_get_width(a) == 24 && a->frame % base.frame_count < 2);
    icon_animation_stop(a);
    icon_animation_start(a);
    assert(a->frame_count == 2 && delay == 200);
    icon_animation_free(a);
    puts("FAP memory, manifests, progress and animated icon pack reload passed");
}
""")

exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define furi_check assert
#define MIN(a,b) ((a)<(b)?(a):(b))
typedef char FuriString;
typedef struct { char line[64]; bool centered; } Canvas;
static struct { bool scroll_marquee; } momentum_settings;
static char scratch[64];
static unsigned allocations, releases;
static char* furi_string_alloc_set_str(const char* text) {
    assert(++allocations == releases+1);
    return strcpy(scratch, text);
}
#define furi_string_size strlen
#define furi_string_get_cstr(x) (x)
#define furi_string_get_char(s,i) ((s)[i])
#define furi_string_left(s,n) ((s)[n]=0)
#define furi_string_cat strcat
#define furi_string_free(s) (++releases)
#define canvas_string_width(c,s) strlen(s)
#define canvas_glyph_width(c,ch) 1U
#define canvas_draw_str(c,x,y,s) ((void)(x),(void)(y),(c)->centered=false,strcpy((c)->line,s))
#define canvas_draw_str_aligned(c,x,y,h,v,s) ((void)(x),(void)(y),(c)->centered=true,strcpy((c)->line,s))
static void furi_string_right(char* s, size_t n) {
    assert(n <= strlen(s));
    memmove(s, s+n, strlen(s)-n+1);
}
""" + section(GUI + "elements.c", "static void elements_draw_scrollable_line(", "void elements_text_box(")
    + r"""
int main(void) {
    Canvas c = {0};
    char label[] = "Menu";
    for(int i=0;i<1000;i++)
        elements_scrollable_text_line_centered(&c,0,0,4,label,i,true,true);
    assert(allocations == 0 && c.centered && !strcmp(c.line,label));
    for(int mode=0;mode<2;mode++) {
        momentum_settings.scroll_marquee = mode;
        for(size_t width=1;width<4;width++) {
            for(size_t offset=0;offset<32;offset++) {
                elements_draw_scrollable_line(&c,0,0,width,label,offset,true,false);
                assert(strlen(c.line)<=width && !strcmp(label,"Menu"));
            }
        }
    }
    assert(allocations == 192 && releases == allocations);
    puts("1000 fitting labels with no allocation and 192 clipping cases passed");
}
""")

# The menu editor previously filtered out old labels that still launched from Ribbon.
names = (ROOT / "lib/momentum/app_names.h").read_text(encoding="utf-8")
exercise(r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { const char* text; } FuriString;
#define furi_string_get_cstr(s) ((s)->text)
#define furi_string_set_str(s,v) ((s)->text=(v))
""" + names[names.index("static inline const char* renewed_app_name"):] + r"""
int main(void) {
    const char* old[] = {"Bad USB","Bad KB","Momentum","U2F","/ext/U2F.ir","Security Key","Flipkey","_"};
    const char* now[] = {"BadBT","BadBT","Renewed","Flipkey","/ext/U2F.ir","Flipkey","Flipkey","_"};
    for(size_t i = 0; i < sizeof(old)/sizeof(*old); i++) {
        FuriString entry = {old[i]};
        renewed_update_app_name(&entry);
        assert(!strcmp(entry.text, now[i]));
        renewed_update_app_name(&entry);
        assert(!strcmp(entry.text, now[i]));
    }
    puts("Old menu names and unrelated paths survive repeated migration");
}
""")
