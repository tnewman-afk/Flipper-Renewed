#pragma once
#include <stdint.h>
typedef struct {
    int unused;
} Storage;
typedef struct {
    uint64_t size;
} FileInfo;
typedef enum {
    FSE_OK,
    FSE_NOT_EXIST
} FS_Error;
FS_Error storage_common_stat(Storage* storage, const char* path, FileInfo* info);
