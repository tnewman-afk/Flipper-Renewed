"""Exercise the in-memory decoder against the pinned heatshrink implementation."""
from host import exercise, section

C = "lib/toolbox/compress.c"
exercise(r"""
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "lib/toolbox/compress.h"
#include "lib/toolbox/icon_data.h"
#include "lib/heatshrink/heatshrink_decoder.h"
#include "lib/heatshrink/heatshrink_encoder.h"
#define furi_check(x) assert(x)
""" + section(C, "#define COMPRESS_EXP", "static inline bool compress_decoder_poll(")
    + section(C, "// Decode in-memory", "bool compress_decode_streamed(")
    + r"""
int main(void) {
    Compress* codec = compress_alloc(CompressTypeHeatshrink, &compress_config_heatshrink_default);
    CompressIcon* icon = compress_icon_alloc(1024);
    uint8_t input[1024], encoded[1400], out[1025];
    uint32_t seed = 5;
    size_t len, n;
    for(size_t i = 0; i < sizeof(input); i++) {
        seed = seed * 1664525U + 1013904223U;
        input[i] = i % 32 >= 14 ? 0 : (uint8_t)(seed >> 24);
    }
    for(size_t count = 1; count <= sizeof(input); count++) {
        assert(compress_encode(codec, input, count, encoded, sizeof(encoded), &len));
        assert(icon_data_valid(encoded, len, count));
        out[count] = 0x5a;
        assert(compress_decode(codec, encoded, len, out, count, &n));
        assert(n == count && out[count] == 0x5a && !memcmp(input, out, n));
        assert(!compress_decode(codec, encoded, len, out, count - 1, &n));
        uint8_t* bitmap;
        compress_icon_decode(icon, encoded, &bitmap);
        assert(!memcmp(input, bitmap, count));
        if(encoded[0]) assert(!compress_decode(codec, encoded, len - 1, out, count, &n));
    }
    assert(encoded[0] && len > 256);
    for(size_t i = 0; i < 5; ++i) {
        assert(!compress_decode(codec, encoded, i, out, 1024, &n));
        assert(!compress_encode(codec, input, 1024, out, i, &n));
    }
    uint8_t raw[] = {0, 1, 2, 3};
    uint8_t dst[] = {0, 0, 0, 42};
    assert(compress_decode(codec, raw, sizeof(raw), dst, 3, &n) && n == 3 && dst[3] == 42);
    assert(!icon_data_valid(raw, sizeof(raw) - 1, 3));
    assert(!icon_data_valid(encoded, 3, 3));
    compress_icon_free(icon);
    compress_free(codec);
}
""", "lib/heatshrink/heatshrink_encoder.c", "lib/heatshrink/heatshrink_decoder.c")
print("1024 round trips, exact fits, short buffers, malformed headers and icon decoding passed")
