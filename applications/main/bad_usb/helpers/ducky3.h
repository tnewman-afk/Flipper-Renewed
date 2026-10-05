#pragma once
/* Independent, bounded text interpreter. No Hak5 compiler or bytecode is used. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DUCKY3_MAX_LINES      2048
#define DUCKY3_LINE_SIZE      1024
#define DUCKY3_OUTPUT_SIZE    2048
#define DUCKY3_MAX_CALL_DEPTH 8

typedef struct Ducky3 Ducky3;
typedef struct {
    bool (*read_line)(void* context, uint16_t line, char* buffer, size_t size);
    bool (*read_builtin)(void* context, const char* name, uint16_t* value);
    uint32_t (*random)(void* context);
    void* context;
} Ducky3Callbacks;

typedef enum {
    Ducky3Continue,
    Ducky3Command,
    Ducky3Done,
    Ducky3Error,
} Ducky3Status;

Ducky3* ducky3_alloc(Ducky3Callbacks callbacks, uint16_t line_count);
void ducky3_free(Ducky3* vm);
bool ducky3_prepare(Ducky3* vm);
void ducky3_reset(Ducky3* vm);
Ducky3Status ducky3_step(Ducky3* vm);
const char* ducky3_command(const Ducky3* vm);
const char* ducky3_error(const Ducky3* vm);
uint16_t ducky3_line(const Ducky3* vm); /* One-based physical line. */
uint16_t ducky3_jitter(const Ducky3* vm);
