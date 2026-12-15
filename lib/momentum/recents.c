#include "recents.h"

#include <furi.h>
#include <storage/storage.h>
#include <toolbox/stream/file_stream.h>

#define RECENTS_PATH EXT_PATH(".recents")

static FuriMutex* recents_lock(void) {
    static FuriMutex* mutex = NULL;
    if(!mutex) {
        FuriMutex* fresh = furi_mutex_alloc(FuriMutexTypeNormal);
        FURI_CRITICAL_ENTER();
        if(!mutex) {
            mutex = fresh;
            fresh = NULL;
        }
        FURI_CRITICAL_EXIT();
        if(fresh) furi_mutex_free(fresh);
    }
    furi_check(furi_mutex_acquire(mutex, FuriWaitForever) == FuriStatusOk);
    return mutex;
}

// Only files an app opens directly: settings files and keyboard layouts picked in dialogs stay out
static bool recents_wanted(const char* path) {
    const char* ext = strrchr(path, '.');
    if(!ext || strchr(ext, '/')) return false;
    static const char* const wanted[] = {".sub", ".nfc", ".rfid", ".ir", ".irs", ".ibtn", ".js", ".fap"};
    for(size_t i = 0; i < COUNT_OF(wanted); i++) {
        if(!strcasecmp(ext, wanted[i])) return true;
    }
    // BadBT scripts are plain text, so only count text in their own folder
    return !strcasecmp(ext, ".txt") &&
           !strncmp(path, EXT_PATH("badusb/"), sizeof(EXT_PATH("badusb/")) - 1);
}

// Rewrite the list with path first, or without it, keeping the newest RECENTS_MAX
static void recents_update(const char* path, bool add) {
    FuriMutex* mutex = recents_lock();
    Storage* storage = furi_record_open(RECORD_STORAGE);
    Stream* stream = file_stream_alloc(storage);
    FuriString* list = furi_string_alloc();
    FuriString* line = furi_string_alloc();

    size_t kept = 0;
    if(add) {
        furi_string_cat_printf(list, "%s\n", path);
        kept++;
    }
    if(file_stream_open(stream, RECENTS_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(kept < RECENTS_MAX && stream_read_line(stream, line)) {
            furi_string_trim(line);
            if(furi_string_empty(line) || furi_string_equal_str(line, path)) continue;
            furi_string_cat_printf(list, "%s\n", furi_string_get_cstr(line));
            kept++;
        }
    }
    file_stream_close(stream);
    if(file_stream_open(stream, RECENTS_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        stream_write_string(stream, list);
    }

    stream_free(stream);
    furi_string_free(line);
    furi_string_free(list);
    furi_record_close(RECORD_STORAGE);
    furi_mutex_release(mutex);
}

void recents_add(const char* path) {
    if(path && recents_wanted(path)) recents_update(path, true);
}

void recents_remove(const char* path) {
    if(path) recents_update(path, false);
}

void recents_foreach(bool (*callback)(const char* path, void* context), void* context) {
    FuriMutex* mutex = recents_lock();
    Storage* storage = furi_record_open(RECORD_STORAGE);
    Stream* stream = file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();

    if(file_stream_open(stream, RECENTS_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            if(!furi_string_empty(line) && !callback(furi_string_get_cstr(line), context)) break;
        }
    }

    stream_free(stream);
    furi_string_free(line);
    furi_record_close(RECORD_STORAGE);
    furi_mutex_release(mutex);
}
