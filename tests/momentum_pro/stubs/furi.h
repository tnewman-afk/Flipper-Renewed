#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define furi_assert     assert
#define FURI_LOG_E(...) ((void)0)
#define FURI_LOG_W(...) ((void)0)
#define FURI_LOG_D(...) ((void)0)
#define FURI_LOG_I(...) ((void)0)
#define RECORD_STORAGE  "storage"
typedef struct {
    char text[128];
} FuriString;
FuriString* furi_string_alloc(void);
void furi_string_free(FuriString* string);
void furi_string_set_str(FuriString* string, const char* text);
const char* furi_string_get_cstr(FuriString* string);
void* furi_record_open(const char* record);
void furi_record_close(const char* record);
