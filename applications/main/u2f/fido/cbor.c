#include "cbor.h"

#include <string.h>

void cbor_writer_init(CborWriter* w, uint8_t* buf, size_t cap) {
    w->buf = buf;
    w->cap = cap;
    w->len = 0;
    w->overflow = false;
}

static void cbor_put_raw(CborWriter* w, const uint8_t* data, size_t len) {
    if(w->overflow || len > w->cap - w->len) {
        w->overflow = true;
        return;
    }
    memcpy(w->buf + w->len, data, len);
    w->len += len;
}

static void cbor_put_head(CborWriter* w, uint8_t major, uint64_t value) {
    uint8_t head[9];
    size_t n;
    major <<= 5;
    if(value < 24) {
        head[0] = major | (uint8_t)value;
        n = 1;
    } else if(value <= 0xFF) {
        head[0] = major | 24;
        head[1] = (uint8_t)value;
        n = 2;
    } else if(value <= 0xFFFF) {
        head[0] = major | 25;
        head[1] = (uint8_t)(value >> 8);
        head[2] = (uint8_t)value;
        n = 3;
    } else if(value <= 0xFFFFFFFF) {
        head[0] = major | 26;
        for(int i = 0; i < 4; i++)
            head[1 + i] = (uint8_t)(value >> (24 - 8 * i));
        n = 5;
    } else {
        head[0] = major | 27;
        for(int i = 0; i < 8; i++)
            head[1 + i] = (uint8_t)(value >> (56 - 8 * i));
        n = 9;
    }
    cbor_put_raw(w, head, n);
}

void cbor_put_uint(CborWriter* w, uint64_t value) {
    cbor_put_head(w, CborTypeUint, value);
}

void cbor_put_int(CborWriter* w, int64_t value) {
    if(value >= 0) {
        cbor_put_head(w, CborTypeUint, (uint64_t)value);
    } else {
        cbor_put_head(w, CborTypeNegative, (uint64_t)(-1 - value));
    }
}

void cbor_put_bytes(CborWriter* w, const uint8_t* data, size_t len) {
    cbor_put_head(w, CborTypeBytes, len);
    cbor_put_raw(w, data, len);
}

void cbor_put_text(CborWriter* w, const char* text, size_t len) {
    cbor_put_head(w, CborTypeText, len);
    cbor_put_raw(w, (const uint8_t*)text, len);
}

void cbor_put_cstr(CborWriter* w, const char* text) {
    cbor_put_text(w, text, strlen(text));
}

void cbor_put_array(CborWriter* w, size_t count) {
    cbor_put_head(w, CborTypeArray, count);
}

void cbor_put_map(CborWriter* w, size_t count) {
    cbor_put_head(w, CborTypeMap, count);
}

void cbor_put_bool(CborWriter* w, bool value) {
    const uint8_t b = value ? 0xF5 : 0xF4;
    cbor_put_raw(w, &b, 1);
}

void cbor_reader_init(CborReader* r, const uint8_t* data, size_t len) {
    r->p = data;
    r->end = data + len;
}

bool cbor_at_end(const CborReader* r) {
    return r->p >= r->end;
}

bool cbor_peek(const CborReader* r, CborType* type) {
    if(r->p >= r->end) return false;
    *type = (CborType)(r->p[0] >> 5);
    return true;
}

// Reads an item head. Indefinite lengths and reserved encodings are refused.
static bool cbor_get_head(CborReader* r, uint8_t* major, uint64_t* value) {
    if(r->p >= r->end) return false;
    const uint8_t initial = *r->p++;
    *major = initial >> 5;
    const uint8_t info = initial & 0x1F;
    if(info < 24) {
        *value = info;
        return true;
    }
    size_t n;
    if(info == 24) {
        n = 1;
    } else if(info == 25) {
        n = 2;
    } else if(info == 26) {
        n = 4;
    } else if(info == 27) {
        n = 8;
    } else {
        return false;
    }
    if((size_t)(r->end - r->p) < n) return false;
    uint64_t v = 0;
    for(size_t i = 0; i < n; i++)
        v = (v << 8) | *r->p++;
    *value = v;
    return true;
}

bool cbor_get_int(CborReader* r, int64_t* value) {
    const CborReader saved = *r;
    uint8_t major;
    uint64_t v;
    if(!cbor_get_head(r, &major, &v) || (major != CborTypeUint && major != CborTypeNegative) ||
       v > INT64_MAX) {
        *r = saved;
        return false;
    }
    *value = major == CborTypeUint ? (int64_t)v : -1 - (int64_t)v;
    return true;
}

static bool cbor_get_string(CborReader* r, uint8_t want, const uint8_t** data, size_t* len) {
    const CborReader saved = *r;
    uint8_t major;
    uint64_t v;
    if(!cbor_get_head(r, &major, &v) || major != want || v > (uint64_t)(r->end - r->p)) {
        *r = saved;
        return false;
    }
    *data = r->p;
    *len = (size_t)v;
    r->p += v;
    return true;
}

bool cbor_get_bytes(CborReader* r, const uint8_t** data, size_t* len) {
    return cbor_get_string(r, CborTypeBytes, data, len);
}

// CBOR text is UTF-8. Reject partial sequences, overlong forms, UTF-16
// surrogates and out-of-range scalars before they reach a view or the SD card.
static bool cbor_utf8(const uint8_t* p, size_t n) {
    while(n) {
        const uint8_t lead = *p++;
        --n;
        if(lead < 0x80) continue;
        if(lead < 0xC2 || lead > 0xF4) return false;
        size_t more = lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
        if(n < more) return false;
        if((lead == 0xE0 && *p < 0xA0) || (lead == 0xED && *p >= 0xA0) ||
           (lead == 0xF0 && *p < 0x90) || (lead == 0xF4 && *p >= 0x90)) return false;
        n -= more;
        for(size_t i = 0; i < more; ++i)
            if((*p++ & 0xC0) != 0x80) return false;
    }
    return true;
}

bool cbor_get_text(CborReader* r, const char** text, size_t* len) {
    const uint8_t* data;
    const CborReader saved = *r;
    if(!cbor_get_string(r, CborTypeText, &data, len) || !cbor_utf8(data, *len)) {
        *r = saved;
        return false;
    }
    *text = (const char*)data;
    return true;
}

static bool cbor_get_container(CborReader* r, uint8_t want, size_t* count) {
    const CborReader saved = *r;
    uint8_t major;
    uint64_t v;
    // Every element takes at least one byte, so a count beyond the input is a lie
    if(!cbor_get_head(r, &major, &v) || major != want || v > (uint64_t)(r->end - r->p)) {
        *r = saved;
        return false;
    }
    *count = (size_t)v;
    return true;
}

bool cbor_get_array(CborReader* r, size_t* count) {
    return cbor_get_container(r, CborTypeArray, count);
}

bool cbor_get_map(CborReader* r, size_t* count) {
    return cbor_get_container(r, CborTypeMap, count);
}

bool cbor_get_bool(CborReader* r, bool* value) {
    if(r->p >= r->end || (*r->p != 0xF4 && *r->p != 0xF5)) return false;
    *value = *r->p++ == 0xF5;
    return true;
}

bool cbor_skip(CborReader* r) {
    // Items still to skip at each open nesting level
    uint64_t pending[CBOR_MAX_DEPTH + 1];
    int depth = 0;
    pending[0] = 1;
    while(depth >= 0) {
        if(pending[depth] == 0) {
            depth--;
            continue;
        }
        pending[depth]--;
        uint8_t major;
        uint64_t v;
        if(!cbor_get_head(r, &major, &v)) return false;
        switch(major) {
        case CborTypeUint:
        case CborTypeNegative:
            break;
        case CborTypeBytes:
        case CborTypeText:
            if(v > (uint64_t)(r->end - r->p)) return false;
            r->p += v;
            break;
        case CborTypeArray:
        case CborTypeMap:
            if(depth == CBOR_MAX_DEPTH || v > (uint64_t)(r->end - r->p)) return false;
            pending[++depth] = major == CborTypeMap ? v * 2 : v;
            break;
        case CborTypeTag:
            if(depth == CBOR_MAX_DEPTH) return false;
            pending[++depth] = 1;
            break;
        default:
            // Simple values and floats: the head already consumed their bytes
            break;
        }
    }
    return true;
}

bool cbor_text_is(const char* text, size_t len, const char* expected) {
    return strlen(expected) == len && !memcmp(text, expected, len);
}
