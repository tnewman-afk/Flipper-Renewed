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
typedef enum { LoaderStatusOk, LoaderStatusErrorInternal } LoaderStatus;
typedef enum { LoaderStatusErrorUnknown, LoaderStatusErrorOutOfMemory } LoaderStatusError;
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
    assert(loader_should_reclaim_asset_packs(LoaderStatusErrorInternal, LoaderStatusErrorOutOfMemory, false, true));
    assert(!loader_should_reclaim_asset_packs(LoaderStatusErrorInternal, LoaderStatusErrorOutOfMemory, true, true));
    assert(!loader_should_reclaim_asset_packs(LoaderStatusErrorInternal, LoaderStatusErrorOutOfMemory, false, false));
    assert(!loader_should_reclaim_asset_packs(LoaderStatusErrorInternal, LoaderStatusErrorUnknown, false, true));
    assert(!loader_should_reclaim_asset_packs(LoaderStatusOk, LoaderStatusErrorOutOfMemory, false, true));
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
    const char* old[] = {"Bad USB","Bad KB","Momentum","U2F","/ext/U2F.ir","Security Key","_"};
    const char* now[] = {"BadBT","BadBT","Renewed","Security Key","/ext/U2F.ir","Security Key","_"};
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

# Streaming fast relocations must match the old in-RAM format across buffer refills and errors.
ELF = "lib/flipper_application/elf/elf_file.c"
exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define FAST_RELOCATION_VERSION 1
#define ELF_INVALID_ADDRESS 0xFFFFFFFFU
#define FURI_LOG_E(...) ((void)0)
#define FURI_LOG_D(...) ((void)0)
typedef uintptr_t Elf32_Addr;
typedef uint32_t Elf32_Word;
typedef uint32_t Elf32_Off;
typedef struct { const uint8_t* data; size_t size; size_t pos; } File;
typedef struct { void* data; Elf32_Off fast_rel_offset; Elf32_Word fast_rel_size; } ELFSection;
typedef struct { File* fd; ELFSection* sec1; } ELFFile;
typedef char FuriString;
static bool storage_file_seek(File* f, off_t off, bool from_start) {
    if(!from_start || off < 0 || (size_t)off > f->size) return false;
    f->pos = (size_t)off;
    return true;
}
static size_t storage_file_read(File* f, void* dst, size_t len) {
    size_t n = MIN(len, f->size - f->pos);
    memcpy(dst, f->data + f->pos, n);
    f->pos += n;
    return n;
}
static ELFSection* elf_section_of(ELFFile* elf, int idx) { return idx == 1 ? elf->sec1 : NULL; }
static Elf32_Addr elf_address_of_by_hash(ELFFile* elf, uint32_t hash) {
    (void)elf;
    if(hash == 0x11223344U) return 0x08001234U;
    return ELF_INVALID_ADDRESS;
}
static FuriString* furi_string_alloc(void) { return "missing"; }
static void furi_string_free(FuriString* s) { (void)s; }
#define furi_string_get_cstr(s) (s)
static bool elf_file_find_string_by_hash(ELFFile* elf, uint32_t hash, FuriString* out) {
    (void)hash; (void)out;
    // Deliberately disturb fd->pos to verify FastRelReader seeks cleanly on refill
    elf->fd->pos = 0;
    return true;
}
static size_t reloc_calls;
static uintptr_t last_offsets[64];
static uintptr_t last_addrs[64];
static uint8_t last_types[64];
static uint8_t target_buf[4096];
static bool elf_relocate_symbol(ELFFile* elf, Elf32_Addr relAddr, int type, Elf32_Addr symAddr) {
    (void)elf;
    assert(reloc_calls < 64);
    last_offsets[reloc_calls] = relAddr - (Elf32_Addr)target_buf;
    last_addrs[reloc_calls] = symAddr;
    last_types[reloc_calls] = (uint8_t)type;
    reloc_calls++;
    return true;
}
""" + section(ELF, "typedef struct {\n    File* fd;", "static bool elf_relocate_section(")
    + r"""
static void push_u8(uint8_t* b, size_t* n, uint8_t v) { b[(*n)++] = v; }
static void push_u32(uint8_t* b, size_t* n, uint32_t v) {
    memcpy(b + *n, &v, 4); *n += 4;
}
static void push_u24(uint8_t* b, size_t* n, uint32_t v) {
    b[(*n)++] = v & 0xFF; b[(*n)++] = (v >> 8) & 0xFF; b[(*n)++] = (v >> 16) & 0xFF;
}
int main(void) {
    uint8_t blob[512];
    size_t n = 0;
    // Header: version 1, 2 records (50 offsets * 3 = 150+ bytes to span >128B buffer)
    push_u8(blob, &n, 1);
    push_u32(blob, &n, 2);
    // Record 0: external symbol 0x11223344, type 2, 50 offsets
    push_u8(blob, &n, 2);
    push_u32(blob, &n, 0x11223344U);
    push_u32(blob, &n, 50);
    for(uint32_t i = 0; i < 50; i++) push_u24(blob, &n, i * 4);
    // Record 1: section 1 + 0x20, type 10, 2 offsets
    push_u8(blob, &n, 0x80 | 10);
    push_u32(blob, &n, 1);
    push_u32(blob, &n, 0x20);
    push_u32(blob, &n, 2);
    push_u24(blob, &n, 0x300);
    push_u24(blob, &n, 0x304);
    assert(n > 128);

    File f = {.data = blob, .size = n, .pos = 0};
    uint8_t sec1_data[64];
    ELFSection sec1 = {.data = sec1_data};
    ELFFile elf = {.fd = &f, .sec1 = &sec1};
    ELFSection target = {.data = target_buf, .fast_rel_offset = 0, .fast_rel_size = (Elf32_Word)n};

    assert(elf_relocate_fast(&elf, &target));
    assert(target.fast_rel_size == 0);
    assert(reloc_calls == 52);
    assert(last_offsets[0] == 0 && last_offsets[49] == 49 * 4 && last_addrs[49] == 0x08001234U && last_types[49] == 2);
    assert(last_offsets[50] == 0x300 && last_offsets[51] == 0x304 && last_types[50] == 10);
    assert(last_addrs[50] == (Elf32_Addr)sec1_data + 0x20);

    // Missing symbol record followed by valid record: returns false, still relocates valid record
    n = 0; reloc_calls = 0;
    push_u8(blob, &n, 1);
    push_u32(blob, &n, 2);
    push_u8(blob, &n, 2);
    push_u32(blob, &n, 0xDEADBEEFU);
    push_u32(blob, &n, 45);
    for(uint32_t i = 0; i < 45; i++) push_u24(blob, &n, i);
    push_u8(blob, &n, 2);
    push_u32(blob, &n, 0x11223344U);
    push_u32(blob, &n, 1);
    push_u24(blob, &n, 0x123);
    f = (File){.data = blob, .size = n, .pos = 0};
    target = (ELFSection){.data = target_buf, .fast_rel_offset = 0, .fast_rel_size = (Elf32_Word)n};
    assert(!elf_relocate_fast(&elf, &target));
    assert(reloc_calls == 1 && last_offsets[0] == 0x123);

    // Truncated stream and corrupt huge offsets_count must fail cleanly
    f = (File){.data = blob, .size = n - 1, .pos = 0};
    target = (ELFSection){.data = target_buf, .fast_rel_offset = 0, .fast_rel_size = (Elf32_Word)(n - 1)};
    assert(!elf_relocate_fast(&elf, &target));

    blob[0] = 2; // wrong version
    target = (ELFSection){.data = target_buf, .fast_rel_offset = 0, .fast_rel_size = (Elf32_Word)n};
    assert(!elf_relocate_fast(&elf, &target));

    n = 0;
    push_u8(blob, &n, 1);
    push_u32(blob, &n, 1);
    push_u8(blob, &n, 2);
    push_u32(blob, &n, 0xDEADBEEFU);
    push_u32(blob, &n, 0x7FFFFFFFU); // overflow attempt
    f = (File){.data = blob, .size = n, .pos = 0};
    target = (ELFSection){.data = target_buf, .fast_rel_offset = 0, .fast_rel_size = (Elf32_Word)n};
    assert(!elf_relocate_fast(&elf, &target));

    puts("Streaming fast relocations passed");
}
""")
