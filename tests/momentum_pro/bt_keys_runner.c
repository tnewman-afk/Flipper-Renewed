#include <furi.h>
#include <furi_hal_bt.h>
#include <storage/storage.h>
#include <toolbox/saved_struct.h>
#include "bt_keys_storage.h"
#include <stdio.h>

typedef struct {
    char path[128];
    uint8_t bytes[256], magic, version;
    size_t size;
    bool corrupt;
} Saved;
static Saved files[16];
static size_t file_count;
static uint8_t ram[128], rng;
static unsigned lock;
static Saved* lookup(const char* path) {
    for(size_t i = 0; i < file_count; i++)
        if(!strcmp(files[i].path, path)) return &files[i];
    return NULL;
}
FuriString* furi_string_alloc(void) {
    return calloc(1, sizeof(FuriString));
}
void furi_string_free(FuriString* s) {
    free(s);
}
void furi_string_set_str(FuriString* s, const char* text) {
    assert(strlen(text) < sizeof(s->text));
    strcpy(s->text, text);
}
const char* furi_string_get_cstr(FuriString* s) {
    return s->text;
}
void* furi_record_open(const char* record) {
    (void)record;
    return files;
}
void furi_record_close(const char* record) {
    (void)record;
}
void furi_hal_bt_nvm_sram_sem_acquire(void) {
    assert(!lock);
    lock++;
}
void furi_hal_bt_nvm_sram_sem_release(void) {
    assert(lock == 1);
    lock--;
}
void furi_hal_bt_get_key_storage_buff(uint8_t** buffer, uint16_t* size) {
    *buffer = ram;
    *size = sizeof(ram);
}
bool furi_hal_bt_is_active(void) {
    return false;
}
void furi_hal_bt_stop_advertising(void) {
}
void furi_hal_bt_start_advertising(void) {
}
bool furi_hal_bt_clear_white_list(void) {
    memset(ram, 0, sizeof(ram));
    return true;
}
void furi_hal_random_fill_buf(void* buffer, size_t size) {
    memset(buffer, ++rng, size);
}
FS_Error storage_common_stat(Storage* storage, const char* path, FileInfo* info) {
    (void)storage;
    Saved* file = lookup(path);
    if(!file) return FSE_NOT_EXIST;
    info->size = file->size;
    return FSE_OK;
}
bool saved_struct_save(
    const char* path,
    const void* data,
    size_t size,
    uint8_t magic,
    uint8_t version) {
    Saved* file = lookup(path);
    if(!file) {
        assert(file_count < 16);
        file = &files[file_count++];
        snprintf(file->path, sizeof(file->path), "%s", path);
    }
    assert(size <= sizeof(file->bytes));
    memcpy(file->bytes, data, size);
    file->size = size;
    file->magic = magic;
    file->version = version;
    file->corrupt = false;
    return true;
}
bool saved_struct_load(const char* path, void* data, size_t size, uint8_t magic, uint8_t version) {
    Saved* file = lookup(path);
    if(!file || file->corrupt || size != file->size || magic != file->magic ||
       version != file->version)
        return false;
    memcpy(data, file->bytes, size);
    return true;
}
bool saved_struct_get_metadata(const char* path, uint8_t* magic, uint8_t* version, size_t* size) {
    Saved* file = lookup(path);
    if(!file) return false;
    *magic = file->magic;
    *version = file->version;
    *size = file->size;
    return true;
}
static void empty_ram(void) {
    for(size_t i = 0; i < sizeof(ram); i++)
        assert(ram[i] == 0);
}
int main(void) {
    BtKeysStorage* store = bt_keys_storage_alloc("profile1");
    memset(ram, 0xee, sizeof(ram));
    assert(!bt_keys_storage_load(store));
    empty_ram();
    GapRootSecurityKeys first = *bt_keys_storage_get_root_keys(store);
    memset(ram, 0xa1, 8);
    assert(bt_keys_storage_update(store, ram, 8));
    assert(!bt_keys_storage_is_changed(store));

    bt_keys_storage_set_file_path(store, "profile2");
    assert(!bt_keys_storage_load(store));
    empty_ram();
    GapRootSecurityKeys second = *bt_keys_storage_get_root_keys(store);
    assert(memcmp(&first, &second, sizeof(first)) != 0);
    memset(ram, 0xb2, 4);
    assert(bt_keys_storage_update(store, ram, 4));

    bt_keys_storage_set_file_path(store, "profile1");
    assert(bt_keys_storage_load(store));
    assert(!memcmp(&first, bt_keys_storage_get_root_keys(store), sizeof(first)));
    for(size_t i = 0; i < sizeof(ram); i++)
        assert(ram[i] == (i < 8 ? 0xa1 : 0));
    assert(bt_keys_storage_delete(store));
    empty_ram();
    assert(memcmp(&first, bt_keys_storage_get_root_keys(store), sizeof(first)) != 0);
    bt_keys_storage_set_file_path(store, "profile2");
    assert(bt_keys_storage_load(store));
    assert(!memcmp(&second, bt_keys_storage_get_root_keys(store), sizeof(second)));
    for(size_t i = 0; i < sizeof(ram); i++)
        assert(ram[i] == (i < 4 ? 0xb2 : 0));

    lookup("profile1")->corrupt = true;
    bt_keys_storage_set_file_path(store, "profile1");
    assert(!bt_keys_storage_load(store));
    empty_ram();
    assert(memcmp(&second, bt_keys_storage_get_root_keys(store), sizeof(second)) != 0);

    const uint8_t legacy[] = {1, 2, 3, 4};
    assert(saved_struct_save("legacy", legacy, sizeof(legacy), 0x18, 0));
    bt_keys_storage_set_file_path(store, "legacy");
    assert(bt_keys_storage_load(store));
    assert(!memcmp(ram, legacy, sizeof(legacy)));
    assert(lookup("legacy")->version == 1);
    assert(bt_keys_storage_get_root_keys(store)->irk[0] == 0x12);

    assert(saved_struct_save("truncated", legacy, sizeof(legacy), 0x18, 1));
    bt_keys_storage_set_file_path(store, "truncated");
    assert(!bt_keys_storage_load(store));
    empty_ram();
    uint8_t oversized[161] = {0};
    assert(saved_struct_save("oversized", oversized, sizeof(oversized), 0x18, 1));
    bt_keys_storage_set_file_path(store, "oversized");
    assert(!bt_keys_storage_load(store));
    empty_ram();
    assert(!bt_keys_storage_update(store, ram + sizeof(ram), 1));

    assert(saved_struct_save("wrongmagic", legacy, sizeof(legacy), 0xff, 1));
    bt_keys_storage_set_file_path(store, "wrongmagic");
    memset(ram, 0xbb, sizeof(ram));
    assert(!bt_keys_storage_load(store));
    empty_ram();
    bt_keys_storage_free(store);
    assert(!lock);
    puts(
        "Bluetooth isolation, root-key persistence, unpair scope, legacy upgrade and corrupt-file checks passed.");
    return 0;
}
