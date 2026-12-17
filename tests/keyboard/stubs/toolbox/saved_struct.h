#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool saved_struct_save(
    const char* path,
    const void* data,
    size_t size,
    uint8_t magic,
    uint8_t version);
bool saved_struct_load(const char* path, void* data, size_t size, uint8_t magic, uint8_t version);
bool saved_struct_get_metadata(const char* path, uint8_t* magic, uint8_t* version, size_t* size);
