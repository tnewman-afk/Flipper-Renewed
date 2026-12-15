/**
 * @file furi_hal_debug.h
 * Debug HAL API
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Enable MCU debug */
void furi_hal_debug_enable(void);

/** Disable MCU debug */
void furi_hal_debug_disable(void);

/** Keep the debug domain powered in Sleep, Stop and Standby, so an attached debugger survives
 * the core going to sleep. Costs several mA of sleep current. furi_hal_debug_enable() turns
 * it on; this narrows a debug session down to SWD while awake, or widens it back.
 *
 * @param      enable  true to debug through low power modes
 */
void furi_hal_debug_set_low_power(bool enable);

/** Check if GDB debug session is active */
bool furi_hal_debug_is_gdb_session_active(void);

#ifdef __cplusplus
}
#endif
