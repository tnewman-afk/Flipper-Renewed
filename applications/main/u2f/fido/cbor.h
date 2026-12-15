#pragma once
/* The CBOR that CTAP2 needs: integers, byte and text strings, arrays, maps, booleans.
 * Writers never write past their buffer; readers never read past theirs and refuse nesting
 * deeper than CBOR_MAX_DEPTH, so hostile requests fail instead of overrunning anything. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CBOR_MAX_DEPTH 8

typedef struct {
    uint8_t* buf;
    size_t cap;
    size_t len;
    bool overflow;
} CborWriter;

void cbor_writer_init(CborWriter* w, uint8_t* buf, size_t cap);
void cbor_put_uint(CborWriter* w, uint64_t value);
void cbor_put_int(CborWriter* w, int64_t value);
void cbor_put_bytes(CborWriter* w, const uint8_t* data, size_t len);
void cbor_put_text(CborWriter* w, const char* text, size_t len);
void cbor_put_cstr(CborWriter* w, const char* text);
void cbor_put_array(CborWriter* w, size_t count);
void cbor_put_map(CborWriter* w, size_t count);
void cbor_put_bool(CborWriter* w, bool value);

typedef enum {
    CborTypeUint = 0,
    CborTypeNegative = 1,
    CborTypeBytes = 2,
    CborTypeText = 3,
    CborTypeArray = 4,
    CborTypeMap = 5,
    CborTypeTag = 6,
    CborTypeSimple = 7,
} CborType;

typedef struct {
    const uint8_t* p;
    const uint8_t* end;
} CborReader;

void cbor_reader_init(CborReader* r, const uint8_t* data, size_t len);
bool cbor_at_end(const CborReader* r);
bool cbor_peek(const CborReader* r, CborType* type);
bool cbor_get_int(CborReader* r, int64_t* value);
bool cbor_get_bytes(CborReader* r, const uint8_t** data, size_t* len);
bool cbor_get_text(CborReader* r, const char** text, size_t* len);
bool cbor_get_array(CborReader* r, size_t* count);
bool cbor_get_map(CborReader* r, size_t* count);
bool cbor_get_bool(CborReader* r, bool* value);
/** Skip one complete item, however nested (up to CBOR_MAX_DEPTH) */
bool cbor_skip(CborReader* r);
/** True when a text string equals a C string */
bool cbor_text_is(const char* text, size_t len, const char* expected);
