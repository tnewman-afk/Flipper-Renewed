#pragma once
/* Host: only what menu.c reads for its PS4 style header. */
#include <stdint.h>
typedef struct {
    struct {
        uint32_t icounter;
    } data;
} DolphinState;
typedef struct {
    DolphinState* state;
} Dolphin;
#define RECORD_DOLPHIN "dolphin"
uint8_t dolphin_get_level(uint32_t icounter);
