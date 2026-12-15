#pragma once
/* Host stand-in for <furi_hal.h>: the readings a screen can show, driven by host_state. */
#include <stdint.h>
#include <stdbool.h>
#include <core/core_defines.h>
#include <datetime/datetime.h>
#include "furi_hal_version.h"
#include "furi_hal_serial_types.h"
#include "furi_hal_resources.h"

typedef enum {
    FuriHalRtcFlagDebug = (1 << 0),
    FuriHalRtcFlagStorageFormatInternal = (1 << 1),
    FuriHalRtcFlagLock = (1 << 2),
    FuriHalRtcFlagC2Update = (1 << 3),
    FuriHalRtcFlagHandOrient = (1 << 4),
    FuriHalRtcFlagLegacySleep = (1 << 5),
    FuriHalRtcFlagStealthMode = (1 << 6),
    FuriHalRtcFlagDetailedFilename = (1 << 7),
} FuriHalRtcFlag;

typedef struct {
    DateTime now;
    uint8_t battery_pct;
    bool charging;
    bool otg;
    uint32_t rtc_flags;
    uint32_t tick;
} HostState;
extern HostState host_state;

void furi_hal_rtc_get_datetime(DateTime* datetime);
bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag flag);
uint8_t furi_hal_power_get_pct(void);
bool furi_hal_power_is_charging(void);
bool furi_hal_power_is_charging_done(void);
bool furi_hal_power_is_otg_enabled(void);
void furi_hal_random_fill_buf(uint8_t* buf, uint32_t len);
uint32_t furi_hal_random_get(void);
