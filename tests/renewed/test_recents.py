"""Recent files: counting opens, ranking by use and age, old lists, the cap, and Ribbon rows."""
from host import ROOT, section, exercise

RECENTS = (ROOT / "lib/momentum/recents.c").read_text(encoding="utf-8")
MENU = "applications/services/loader/loader_menu.c"

# Portable stand-ins for POSIX names that -std=c11 hides on some hosts
PORTABLE = r"""
#include <ctype.h>
__attribute__((unused)) static int test_strcasecmp(const char* a, const char* b) {
    while(*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}
#define strcasecmp test_strcasecmp
__attribute__((unused)) static char* test_strdup(const char* s) {
    char* d = malloc(strlen(s) + 1);
    return strcpy(d, s);
}
#define strdup test_strdup
"""

# The production list code against a real file, with the RTOS and storage service faked
exercise(r"""
#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
""" + PORTABLE + r"""
#define COUNT_OF(x) (sizeof(x) / sizeof((x)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define EXT_PATH(p) "/ext/" p
#define furi_check assert
typedef int FuriMutex;
static FuriMutex the_mutex;
#define FuriMutexTypeNormal 0
#define FuriWaitForever 0
#define FuriStatusOk 0
#define furi_mutex_alloc(t) ((void)(t), &the_mutex)
#define furi_mutex_free(m) ((void)(m))
static int held;
static int furi_mutex_acquire(FuriMutex* m, int w) { (void)m; (void)w; assert(!held++); return 0; }
static void furi_mutex_release(FuriMutex* m) { (void)m; assert(held--); }
#define FURI_CRITICAL_ENTER()
#define FURI_CRITICAL_EXIT()
typedef int Storage;
static Storage the_storage;
#define RECORD_STORAGE "storage"
#define furi_record_open(r) ((void)(r), &the_storage)
#define furi_record_close(r) ((void)(r))
static uint32_t rtc_now;
#define furi_hal_rtc_get_timestamp() rtc_now

typedef struct { char s[512]; } FuriString;
static FuriString* furi_string_alloc(void) { return calloc(1, sizeof(FuriString)); }
static void furi_string_free(FuriString* s) { free(s); }
static const char* furi_string_get_cstr(FuriString* s) { return s->s; }
static void furi_string_trim(FuriString* s) {
    size_t n = strlen(s->s), b = 0;
    while(n && strchr(" \r\n\t", s->s[n - 1])) s->s[--n] = 0;
    while(s->s[b] && strchr(" \r\n\t", s->s[b])) b++;
    memmove(s->s, s->s + b, n - b + 1);
}

// /ext lives in the system temporary folder
static char dir[400];
static void real_path(const char* path, char* out) {
    assert(!strncmp(path, "/ext/", 5));
    snprintf(out, 512, "%s/renewed-test%s", dir, path + 5);
}
typedef struct { FILE* f; } Stream;
typedef enum { FSAM_READ, FSAM_WRITE } FS_AccessMode;
typedef enum { FSOM_OPEN_EXISTING, FSOM_CREATE_ALWAYS } FS_OpenMode;
static Stream* buffered_file_stream_alloc(Storage* s) { (void)s; return calloc(1, sizeof(Stream)); }
static bool buffered_file_stream_open(Stream* s, const char* path, FS_AccessMode a, FS_OpenMode o) {
    char p[512];
    real_path(path, p);
    assert((a == FSAM_READ) == (o == FSOM_OPEN_EXISTING));
    s->f = fopen(p, a == FSAM_READ ? "rb" : "wb");
    return s->f != NULL;
}
static bool buffered_file_stream_close(Stream* s) {
    bool ok = !s->f || !fclose(s->f);
    s->f = NULL;
    return ok;
}
static void stream_free(Stream* s) { buffered_file_stream_close(s); free(s); }
static bool stream_read_line(Stream* s, FuriString* line) {
    line->s[0] = 0;
    return fgets(line->s, sizeof(line->s), s->f) && line->s[0];
}
static void stream_rewind(Stream* s) { rewind(s->f); }
static int writes_fail;
static size_t stream_write_format(Stream* s, const char* format, ...) {
    if(writes_fail) return 0;
    va_list args;
    va_start(args, format);
    int n = vfprintf(s->f, format, args);
    va_end(args);
    return n > 0 ? (size_t)n : 0;
}
static int renames;
static int storage_common_rename(Storage* st, const char* from, const char* to) {
    (void)st;
    char a[512], b[512];
    real_path(from, a);
    real_path(to, b);
    remove(b);
    renames++;
    return rename(a, b);
}
#define RECENTS_MAX 200
""" + RECENTS.split("#include <toolbox/stream/buffered_file_stream.h>")[1] + r"""
static char* slurp(void) {
    static char buf[65536];
    char p[512];
    real_path("/ext/.recents", p);
    FILE* f = fopen(p, "rb");
    size_t n = f ? fread(buf, 1, sizeof(buf) - 1, f) : 0;
    if(f) fclose(f);
    buf[n] = 0;
    return buf;
}
static void put(const char* text) {
    char p[512];
    real_path("/ext/.recents", p);
    FILE* f = fopen(p, "wb");
    fputs(text, f);
    fclose(f);
}
typedef struct { char path[8][128]; uint32_t score[8]; size_t n; } Seen;
static bool collect(const char* path, uint32_t score, void* context) {
    Seen* seen = context;
    strcpy(seen->path[seen->n], path);
    seen->score[seen->n] = score;
    return ++seen->n < 8;
}

int main(void) {
    const char* tmp = getenv("TMPDIR") ? getenv("TMPDIR") : getenv("TEMP") ? getenv("TEMP") : "/tmp";
    snprintf(dir, sizeof dir, "%s", tmp);
    char p[512];
    real_path("/ext/.recents", p);
    remove(p);
    rtc_now = 1800000000u;

    // Only files an app opens directly, and nothing is written for them
    recents_add("/ext/subghz/assets/setting_user");
    recents_add("/ext/notes.txt");
    recents_add(NULL);
    assert(!*slurp() && renames == 0);
    recents_add("/ext/badusb/Unlock.txt");
    assert(!strcmp(slurp(), "1 1800000000 /ext/badusb/Unlock.txt\n"));

    // Opening again counts once more and moves the file to the front
    recents_add("/ext/subghz/Garage.sub");
    rtc_now += 60;
    recents_add("/ext/badusb/Unlock.txt");
    assert(!strcmp(slurp(), "2 1800000060 /ext/badusb/Unlock.txt\n1 1800000000 /ext/subghz/Garage.sub\n"));

    // Opens count fully rtc_now, half after four weeks and a quarter after twelve
    assert(recents_score(1, rtc_now, rtc_now) == 500);
    assert(recents_score(4, rtc_now - 28 * 86400, rtc_now) == 1000);
    assert(recents_score(4, rtc_now - 84 * 86400, rtc_now) == 500);
    // Three opens a month ago outrank one today; one open a year ago ranks low
    assert(recents_score(3, rtc_now - 30 * 86400, rtc_now) > recents_score(1, rtc_now, rtc_now));
    assert(recents_score(1, rtc_now - 365 * 86400, rtc_now) < 50);
    assert(recents_score(1, rtc_now + 3600, rtc_now) == 500); // a clock that went backwards
    assert(recents_score(4000000000u, rtc_now, rtc_now) == 4999500u); // capped, no overflow
    assert(recents_score(1, 0, rtc_now) == 0);

    Seen seen = {0};
    recents_foreach(collect, &seen);
    assert(seen.n == 2 && seen.score[0] == 1000 && seen.score[1] == 500);
    assert(!strcmp(seen.path[0], "/ext/badusb/Unlock.txt"));

    // Lists from older firmware hold bare paths: they rank last, newest first, and convert
    put("/ext/nfc/Badge.nfc\r\n\n  /ext/infrared/TV.ir  \ngarbage\n7 1799000000\n");
    seen = (Seen){0};
    recents_foreach(collect, &seen);
    assert(seen.n == 2 && !seen.score[0] && !seen.score[1]);
    assert(!strcmp(seen.path[0], "/ext/nfc/Badge.nfc") && !strcmp(seen.path[1], "/ext/infrared/TV.ir"));
    rtc_now = 1800000000u;
    recents_add("/ext/infrared/TV.ir");
    assert(!strcmp(slurp(), "2 1800000000 /ext/infrared/TV.ir\n1 0 /ext/nfc/Badge.nfc\n"));

    // Forgetting a file that is not listed leaves the file alone
    int before = renames;
    recents_remove("/ext/subghz/Missing.sub");
    assert(renames == before);
    recents_remove("/ext/nfc/Badge.nfc");
    assert(!strcmp(slurp(), "2 1800000000 /ext/infrared/TV.ir\n"));

    // A failed write keeps the previous list
    writes_fail = 1;
    before = renames;
    recents_add("/ext/nfc/New.nfc");
    assert(renames == before && !strcmp(slurp(), "2 1800000000 /ext/infrared/TV.ir\n"));
    writes_fail = 0;

    // Past the cap, the files opened longest ago go
    for(int i = 0; i < RECENTS_MAX + 5; i++) {
        char q[64];
        snprintf(q, sizeof q, "/ext/subghz/%03d.sub", i);
        recents_add(q);
    }
    size_t lines = 0;
    for(const char* c = slurp(); *c; c++) lines += *c == '\n';
    assert(lines == RECENTS_MAX);
    assert(!strncmp(slurp(), "1 1800000000 /ext/subghz/204.sub\n", 33));
    assert(!strstr(slurp(), "TV.ir") && !strstr(slurp(), "/004.sub") && strstr(slurp(), "/005.sub"));

    assert(!held);
    remove(p);
    puts("recents: counting, ranking, old lists, forgetting, failed writes and the cap passed");
    return 0;
}
""")

# The Ribbon's real grouping, ranking, per-app limit and labels, with the archive helpers faked
exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
""" + PORTABLE + r"""
typedef struct LoaderMenu LoaderMenu;
typedef struct Menu Menu;
typedef struct Submenu Submenu;
typedef int Storage;
typedef struct { int unused; } Icon;
typedef struct { char s[256]; } FuriString;
static FuriString* furi_string_alloc(void) { return calloc(1, sizeof(FuriString)); }
static void furi_string_set(FuriString* s, const char* v) { snprintf(s->s, sizeof s->s, "%s", v); }
#define furi_string_get_cstr(x) ((const char*)(x)->s)
#define furi_string_size(x) strlen((x)->s)
#define furi_check assert
typedef struct { const char* name; const Icon* icon; const char* path; } MenuApp;
typedef struct { MenuApp items[4]; size_t size; } MenuAppList_t[1];
#define MenuAppList_size(l) ((l)->size)
#define MenuAppList_get(l, i) (&(l)->items[i])
#define LoaderMenuIndexApplications ((uint32_t)-1)
#define LoaderMenuIndexSettings ((uint32_t)-3)
#define FLIPPER_SETTINGS_APPS_COUNT 0

enum { ArchiveFileTypeApplication, ArchiveFileTypeSubGhz, ArchiveFileTypeNFC, ArchiveFileTypeUnknown };
typedef struct { FuriString* path; int type; } ArchiveFile_t;
static const Icon icons[4];
static const Icon* const ArchiveItemIcons[] = {&icons[0], &icons[1], &icons[2], &icons[3]};
static void archive_set_file_type(ArchiveFile_t* file, const char* path, bool folder, bool app) {
    (void)folder, (void)app;
    const char* ext = strrchr(path, '.');
    file->type = !strcmp(ext, ".fap") ? ArchiveFileTypeApplication :
                 !strcmp(ext, ".sub") ? ArchiveFileTypeSubGhz :
                 !strcmp(ext, ".nfc") ? ArchiveFileTypeNFC : ArchiveFileTypeUnknown;
}
static const char* archive_get_flipper_app_name(int type) {
    return type == ArchiveFileTypeSubGhz ? "Sub-GHz" : type == ArchiveFileTypeNFC ? "NFC" : NULL;
}
static int metas;
static bool loader_menu_load_fap_meta(Storage* s, FuriString* path, FuriString* name, const Icon** icon) {
    (void)s;
    metas++;
    const char* base = strrchr(path->s, '/') + 1;
    char label[64];
    snprintf(label, sizeof label, "Name %.*s", (int)(strrchr(base, '.') - base), base);
    furi_string_set(name, label);
    *icon = calloc(1, sizeof(Icon));
    return true;
}
static void path_extract_filename_no_ext(const char* path, FuriString* out) {
    const char* base = strrchr(path, '/') + 1;
    snprintf(out->s, sizeof out->s, "%.*s", (int)(strrchr(base, '.') - base), base);
}
""" + section(MENU, "// A file listed under the app that opens it", "static void loader_menu_start(")
    + section(MENU, "static const char* loader_menu_item_key(", "static void loader_menu_rows_get(")
    + r"""
typedef struct {
    LoaderMenuApp* app;
    ArchiveFile_t file;
} RibbonScan;
""" + section(MENU, "static bool loader_menu_ribbon_scan(", "static void loader_menu_build_ribbon(") + r"""
static LoaderMenuApp app;
static const char* row_label(uint32_t item, size_t row) {
    RibbonFile* file = loader_menu_ribbon_file(&app, item, row);
    assert(file);
    return file->path + strlen(file->path) + 1;
}

int main(void) {
    app.apps_list->items[0] = (MenuApp){"Sub-GHz", NULL, NULL};
    app.apps_list->items[1] = (MenuApp){"NFC", NULL, NULL};
    app.apps_list->size = 2;
    RibbonScan scan = {.app = &app, .file = {.path = furi_string_alloc()}};
    char p[64];

    // Visited newest first. Older Sub-GHz files were opened more: the most used lead
    for(int i = 0; i < 45; i++) {
        snprintf(p, sizeof p, "/ext/subghz/s%02d.sub", i);
        assert(loader_menu_ribbon_scan(p, (uint32_t)i, &scan));
    }
    // Equally used files keep newest first
    assert(loader_menu_ribbon_scan("/ext/nfc/Newer.nfc", 500, &scan));
    assert(loader_menu_ribbon_scan("/ext/nfc/Older.nfc", 500, &scan));
    assert(loader_menu_ribbon_scan("/ext/nfc/Rare.nfc", 2, &scan));
    // Files no listed app opens are skipped
    assert(loader_menu_ribbon_scan("/ext/notes.txt", 9999, &scan) && app.ribbon_count == 48);
    // Twelve apps, the first visited the most used
    for(int i = 0; i < 12; i++) {
        snprintf(p, sizeof p, "/ext/apps/Tools/a%02d.fap", i);
        assert(loader_menu_ribbon_scan(p, (uint32_t)(100 - i), &scan));
    }

    FuriString* text = furi_string_alloc();
    loader_menu_ribbon_label(&app, NULL, text);

    // At most 40 per app, most used first; the least used five were dropped
    assert(loader_menu_rows_count(&app, 0) == 40);
    assert(!strcmp(row_label(0, 0), "s44") && !strcmp(row_label(0, 39), "s05"));
    assert(!strcmp(loader_menu_ribbon_file(&app, 0, 0)->path, "/ext/subghz/s44.sub"));
    assert(loader_menu_ribbon_file(&app, 0, 0)->icon == &icons[ArchiveFileTypeSubGhz]);
    assert(!loader_menu_ribbon_file(&app, 0, 40));

    assert(loader_menu_rows_count(&app, 1) == 3);
    assert(!strcmp(row_label(1, 0), "Newer") && !strcmp(row_label(1, 1), "Older"));
    assert(!strcmp(row_label(1, 2), "Rare"));

    // Only the ten most used apps are opened for their name and icon
    assert(loader_menu_rows_count(&app, LoaderMenuIndexApplications) == 12 && metas == 10);
    assert(!strcmp(row_label(LoaderMenuIndexApplications, 0), "Name a00"));
    assert(loader_menu_ribbon_file(&app, LoaderMenuIndexApplications, 9)->own_icon);
    assert(!strcmp(row_label(LoaderMenuIndexApplications, 10), "a10"));
    assert(!loader_menu_ribbon_file(&app, LoaderMenuIndexApplications, 11)->own_icon);
    assert(app.ribbon_count == 55);

    for(size_t i = 0; i < app.ribbon_count; i++) {
        if(app.ribbon[i].own_icon) free((void*)app.ribbon[i].icon);
        free(app.ribbon[i].path);
    }
    free(app.ribbon);
    free(text);
    free(scan.file.path);
    puts("Ribbon: 40 most used per app, ties newest first, ten app names, labels in place");
    return 0;
}
""")
