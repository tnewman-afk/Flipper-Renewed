#pragma once
/* Host stand-in for <furi.h>: enough RTOS surface for the GUI drawing code.
 * Strings are the real furi/core/string.c; everything else is single-threaded no-ops. */

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

#ifndef _ATTRIBUTE
#define _ATTRIBUTE(attrs) __attribute__(attrs) /* newlib's sys/cdefs.h spelling */
#endif

#include <core/common_defines.h>
#include <core/string.h>

#ifdef __cplusplus
extern "C" {
#endif

void host_crash(const char* expr, const char* file, int line);

#define furi_check(...)  host_check_impl((__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
#define furi_assert(...) host_check_impl((__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
#define furi_crash(...)  host_crash("crash", __FILE__, __LINE__)
#define furi_break(...)  host_check_impl((__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
static inline void host_check_impl(bool ok, const char* expr, const char* file, int line) {
    if(!ok) host_crash(expr, file, line);
}

#define FURI_LOG_E(tag, ...) ((void)(tag))
#define FURI_LOG_W(tag, ...) ((void)(tag))
#define FURI_LOG_I(tag, ...) ((void)(tag))
#define FURI_LOG_D(tag, ...) ((void)(tag))
#define FURI_LOG_T(tag, ...) ((void)(tag))

typedef enum {
    FuriStatusOk = 0,
    FuriStatusError = -1,
    FuriStatusErrorTimeout = -2,
} FuriStatus;

#define FuriWaitForever 0xFFFFFFFFU

typedef enum {
    FuriMutexTypeNormal,
    FuriMutexTypeRecursive,
} FuriMutexType;
typedef struct FuriMutex FuriMutex;
FuriMutex* furi_mutex_alloc(FuriMutexType type);
void furi_mutex_free(FuriMutex* mutex);
FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout);
FuriStatus furi_mutex_release(FuriMutex* mutex);

typedef enum {
    FuriTimerTypeOnce,
    FuriTimerTypePeriodic,
} FuriTimerType;
typedef void (*FuriTimerCallback)(void* context);
typedef struct FuriTimer FuriTimer;
FuriTimer* furi_timer_alloc(FuriTimerCallback func, FuriTimerType type, void* context);
void furi_timer_free(FuriTimer* instance);
FuriStatus furi_timer_start(FuriTimer* instance, uint32_t ticks);
FuriStatus furi_timer_stop(FuriTimer* instance);
uint32_t furi_timer_is_running(FuriTimer* instance);

uint32_t furi_get_tick(void);
uint32_t furi_kernel_get_tick_frequency(void);
void furi_delay_ms(uint32_t ms);
void furi_delay_us(uint32_t us);
size_t memmgr_get_free_heap(void);

void* furi_record_open(const char* name);
void furi_record_close(const char* name);

#define EXT_PATH(path) "/ext/" path
#define INT_PATH(path) "/int/" path
#define APP_DATA_PATH(path) "/ext/apps_data/host/" path

#ifdef __cplusplus
}
#endif
