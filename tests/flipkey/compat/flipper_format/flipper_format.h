#pragma once
#include <furi.h>
#include <storage/storage.h>
typedef struct FlipperFormat FlipperFormat;
FlipperFormat* flipper_format_file_alloc(Storage* storage);
void flipper_format_free(FlipperFormat* format);
bool flipper_format_file_open_always(FlipperFormat* format, const char* path);
bool flipper_format_file_open_existing(FlipperFormat* format, const char* path);
bool flipper_format_file_close(FlipperFormat* format);
bool flipper_format_key_exist(FlipperFormat* format, const char* key);
bool flipper_format_write_header_cstr(FlipperFormat* format, const char* type, uint32_t version);
bool flipper_format_write_uint32(FlipperFormat* format, const char* key, const uint32_t* value, size_t n);
bool flipper_format_write_hex(FlipperFormat* format, const char* key, const uint8_t* value, size_t n);
bool flipper_format_read_header(FlipperFormat* format, FuriString* type, uint32_t* version);
bool flipper_format_read_uint32(FlipperFormat* format, const char* key, uint32_t* value, size_t n);
bool flipper_format_read_hex(FlipperFormat* format, const char* key, uint8_t* value, size_t n);
