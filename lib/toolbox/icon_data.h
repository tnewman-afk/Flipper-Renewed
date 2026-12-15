#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Bitmap encoding: one zero byte and packed rows, or a four-byte header followed
// by a heatshrink stream. Flash-resident frames need not be word aligned.
static inline size_t icon_data_encoded_size(const uint8_t* frame, size_t raw_size) {
    return frame[0] ? 4U + frame[2] + ((size_t)frame[3] << 8) : 1U + raw_size;
}

static inline bool icon_data_valid(const uint8_t* frame, size_t size, size_t raw_size) {
    if(!size || (frame[0] && (frame[0] != 1 || size <= 4))) return false;
    return icon_data_encoded_size(frame, raw_size) == size;
}
