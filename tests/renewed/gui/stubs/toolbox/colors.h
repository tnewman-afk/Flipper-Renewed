#pragma once
/* Host copy of lib/toolbox/colors.h. The MSVC ABI widens the packed 24-bit bitfield to four
 * bytes, so the host keeps the three channels and drops the 24-bit view. Drawing never uses it. */
#include <stdint.h>
#include <string.h>

typedef union __attribute__((packed)) {
    struct {
        uint8_t r;
        uint8_t g;
        uint8_t b;
    };
    uint8_t bytes[3];
} RgbColor;

typedef union __attribute__((packed)) {
    struct {
        uint8_t h;
        uint8_t s;
        uint8_t v;
    };
    uint8_t bytes[3];
} HsvColor;

_Static_assert(sizeof(RgbColor) == 3, "RGB color must be 24-bit");
_Static_assert(sizeof(HsvColor) == 3, "HSV color must be 24-bit");
