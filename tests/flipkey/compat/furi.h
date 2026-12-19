/* Host stand-ins for the Flipkey U2F compatibility test */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#define UNUSED(x)       ((void)(x))
#define FURI_PACKED     __attribute__((packed))
#define furi_assert(x)  assert(x)
#define FURI_LOG_E(...) ((void)0)
#define FURI_LOG_I(...) ((void)0)
#define FURI_LOG_W(...) ((void)0)
#define __REV(x)        __builtin_bswap32(x)
#define RECORD_STORAGE  "storage"
void* furi_record_open(const char* name);
void furi_record_close(const char* name);
typedef struct FuriString FuriString;
FuriString* furi_string_alloc(void);
void furi_string_free(FuriString* string);
const char* furi_string_get_cstr(const FuriString* string);
