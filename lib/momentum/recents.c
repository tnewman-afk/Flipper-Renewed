#include "recents.h"

#include <furi.h>
#include <furi_hal_rtc.h>
#include <inttypes.h>
#include <stdlib.h>
#include <storage/storage.h>
#include <toolbox/stream/buffered_file_stream.h>

#define RECENTS_PATH     EXT_PATH(".recents")
#define RECENTS_TEMP     EXT_PATH(".recents.tmp")
#define RECENTS_HITS_MAX 9999u
#define RECENTS_HALF_H   672u // hours for an open to count half as much: four weeks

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

// A line is "opens last-opened-unix-time path"; older firmware wrote the path alone
static const char* recents_parse(const char* line, uint32_t* hits, uint32_t* last) {
    *hits = 1;
    *last = 0;
    if(*line != '/') {
        char* end;
        *hits = strtoul(line, &end, 10);
        *last = strtoul(end, &end, 10);
        while(*end == ' ')
            end++;
        line = end;
    }
    return line;
}

// Each open counts for less as it ages, half after four weeks and a quarter after twelve, so
// files used often lead for months and the newest of equally used files comes first.
// 500 per open keeps the largest product, 9999 opens now, within 32 bits.
static uint32_t recents_score(uint32_t hits, uint32_t last, uint32_t now) {
    const uint32_t hours = now > last ? (now - last) / 3600 : 0;
    return MIN(hits, RECENTS_HITS_MAX) * (RECENTS_HALF_H * 500u) / (hours + RECENTS_HALF_H);
}

// Copy the list through a temporary file so memory use stays flat however long it is. The path
// moves to the front with one more open, or leaves; past RECENTS_MAX the oldest go.
static void recents_update(const char* path, bool add) {
    FuriMutex* mutex = recents_lock();
    Storage* storage = furi_record_open(RECORD_STORAGE);
    Stream* in = buffered_file_stream_alloc(storage);
    Stream* out = buffered_file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();
    uint32_t hits = 0, last;

    bool found = false;
    const bool listed = buffered_file_stream_open(in, RECENTS_PATH, FSAM_READ, FSOM_OPEN_EXISTING);
    while(listed && !found && stream_read_line(in, line)) {
        furi_string_trim(line);
        found = !strcmp(recents_parse(furi_string_get_cstr(line), &hits, &last), path);
    }
    if(!found) hits = 0;

    // Nothing to forget leaves the file alone
    if((add || found) &&
       buffered_file_stream_open(out, RECENTS_TEMP, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        bool ok = true;
        size_t kept = 0;
        if(add) {
            ok = stream_write_format(
                out,
                "%" PRIu32 " %" PRIu32 " %s\n",
                MIN(hits + 1, RECENTS_HITS_MAX),
                furi_hal_rtc_get_timestamp(),
                path);
            kept++;
        }
        if(listed) stream_rewind(in);
        while(ok && listed && kept < RECENTS_MAX && stream_read_line(in, line)) {
            furi_string_trim(line);
            const char* entry = recents_parse(furi_string_get_cstr(line), &hits, &last);
            if(*entry != '/' || !strcmp(entry, path)) continue;
            ok = stream_write_format(out, "%" PRIu32 " %" PRIu32 " %s\n", hits, last, entry);
            kept++;
        }
        buffered_file_stream_close(in);
        // A failed write keeps the previous list rather than a cut-short one
        if(buffered_file_stream_close(out) && ok) {
            storage_common_rename(storage, RECENTS_TEMP, RECENTS_PATH);
        }
    }

    stream_free(in);
    stream_free(out);
    furi_string_free(line);
    furi_record_close(RECORD_STORAGE);
    furi_mutex_release(mutex);
}

void recents_add(const char* path) {
    if(path && recents_wanted(path)) recents_update(path, true);
}

void recents_remove(const char* path) {
    if(path) recents_update(path, false);
}

void recents_foreach(
    bool (*callback)(const char* path, uint32_t score, void* context),
    void* context) {
    FuriMutex* mutex = recents_lock();
    Storage* storage = furi_record_open(RECORD_STORAGE);
    Stream* stream = buffered_file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();
    const uint32_t now = furi_hal_rtc_get_timestamp();
    uint32_t hits, last;

    if(buffered_file_stream_open(stream, RECENTS_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            const char* path = recents_parse(furi_string_get_cstr(line), &hits, &last);
            if(*path == '/' && !callback(path, recents_score(hits, last, now), context)) break;
        }
    }

    stream_free(stream);
    furi_string_free(line);
    furi_record_close(RECORD_STORAGE);
    furi_mutex_release(mutex);
}
