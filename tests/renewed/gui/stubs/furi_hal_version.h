#pragma once
#include <stdint.h>
#include <stdbool.h>

#define FURI_HAL_VERSION_NAME_LENGTH        8
#define FURI_HAL_VERSION_ARRAY_NAME_LENGTH  (FURI_HAL_VERSION_NAME_LENGTH + 1)
#define FURI_HAL_BT_ADV_NAME_LENGTH         (18 + 1)
#define FURI_HAL_VERSION_DEVICE_NAME_LENGTH (1 + FURI_HAL_BT_ADV_NAME_LENGTH)

typedef enum {
    FuriHalVersionColorUnknown = 0x00,
    FuriHalVersionColorBlack = 0x01,
    FuriHalVersionColorWhite = 0x02,
    FuriHalVersionColorTransparent = 0x03,
    FuriHalVersionColorCount,
} FuriHalVersionColor;

typedef enum {
    FuriHalVersionDisplayUnknown = 0x00,
    FuriHalVersionDisplayErc = 0x01,
    FuriHalVersionDisplayMgg = 0x02,
} FuriHalVersionDisplay;

const char* furi_hal_version_get_name_ptr(void);
FuriHalVersionDisplay furi_hal_version_get_hw_display(void);
