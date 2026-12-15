#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "applications/system/esp_backup/lib/esp-serial-flasher/private_include/md5_hash.h"
#ifdef _WIN32
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

#define ESP_BACKUP_WRITE_BLOCK 1024U
#define ESP_BACKUP_READ_RETRIES 3
#define ESP_BACKUP_FOLDER "/backup"
#define ESP_BACKUP_EXTENSION ".bin"
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define FURI_LOG_W(...) ((void)0)
#define furi_stream_buffer_reset(...) ((void)0)
#define esp_backup_progress(...) ((void)0)
#define esp_backup_status(...) ((void)0)
#define storage_simply_mkdir(...) ((void)0)
typedef char FuriString;
#define furi_string_get_cstr(p) (p)
#define furi_string_free(p) free(p)
static char* furi_string_alloc_printf(const char* fmt, ...) {
    char* s = malloc(192);
    va_list args;
    va_start(args, fmt);
    vsnprintf(s, 192, fmt, args);
    va_end(args);
    return s;
}
#define furi_string_cat_printf(p, fmt, h) snprintf(p + strlen(p), 192 - strlen(p), fmt, h)
typedef struct { unsigned year, month, day, hour, minute, second; } DateTime;
#define furi_hal_rtc_get_datetime(p) (*(p) = (DateTime){0})
typedef struct { bool cancel; char* restore_path; } EspBackupApp;
typedef struct { int chip; bool mac_valid; uint8_t mac[6]; uint32_t flash_size; } EspBackupChip;
typedef int esp_loader_error_t;
enum { ESP_LOADER_SUCCESS, ESP_LOADER_ERROR_FAIL, ESP8266_CHIP, FSAM_WRITE, FSAM_READ };
#define FSE_OK 0
static EspBackupChip board = {.flash_size = 2048};
#define esp_backup_connect(a, c) ((*(c) = board), true)
#define esp_backup_chip_name(c) "ESP32"
typedef struct { uint8_t data[2048]; uint64_t size; size_t pos; } File;
static File disk;
static bool collision, sync_fail, bad_md5, short_write, rename_fail;
static int removals, publications, erases, writes, reads, fail_read;
static char published[192];
#define storage_file_alloc(s) (&disk)
#define storage_file_free(s) ((void)0)
#define storage_file_open(f, p, mode, flags) open_fake(f, mode)
static bool open_fake(File* f, int mode) {
    if(mode == FSAM_WRITE && collision) return false;
    f->pos = 0;
    if(mode == FSAM_WRITE) f->size = 0;
    reads = 0;
    return true;
}
#define storage_file_close(f) true
#define storage_file_sync(f) (!sync_fail)
#define storage_file_size(f) ((f)->size)
#define storage_file_seek(f, p, b) (((f)->pos = (p)), true)
static size_t storage_file_read(File* f, uint8_t* buf, size_t n) {
    if(++reads == fail_read) return n - 1;
    assert(f->pos + n <= sizeof(f->data));
    memcpy(buf, f->data + f->pos, n);
    f->pos += n;
    return n;
}
static size_t storage_file_write(File* f, uint8_t* buf, size_t n) {
    if(short_write) return n - 1;
    assert(f->pos + n <= sizeof(f->data));
    memcpy(f->data + f->pos, buf, n);
    f->pos += n;
    f->size += n;
    return n;
}
#define storage_common_rename_safe(s, p, dest) publish(p, dest)
static int publish(const char* path, const char* dest) {
    assert(strstr(path, ".part") && strstr(dest, ".bin"));
    if(rename_fail) return 1;
    publications++;
    strcpy(published, dest);
    return 0;
}
#define storage_simply_remove(s, p) do { assert(strstr(p, ".part")); removals++; } while(0)
#define esp_loader_flash_read(b, a, n) (memset(b, 0, n), 0)
#define esp_loader_flash_start(a, s, b) (erases++, 0)
#define esp_loader_flash_write(b, n) (writes++, 0)
#define esp_loader_flash_finish(r) ((void)0)
static int esp_loader_flash_verify_known_md5(int addr, uint32_t size, const uint8_t* md5) {
    assert(!addr && size == 2048);
    assert(!strcmp((const char*)md5, "c99a74c555371a433d121f551d6c6398"));
    return bad_md5;
}
