#pragma once
/* Force-included into every host translation unit: newlib spellings the firmware relies on. */
#ifndef _ATTRIBUTE
#define _ATTRIBUTE(attrs) __attribute__(attrs)
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

/* The firmware heap hands out zeroed memory (furi/core/memmgr_heap.c) and some modules rely on it:
 * icon_animation_alloc() leaves the starting frame to the heap. Match it so previews are stable. */
void* host_malloc_zeroed(size_t size);
#define malloc(size) host_malloc_zeroed(size)

#ifdef _WIN32
/* Pull in MSVC headers that spell __declspec(noreturn) before <stdnoreturn.h> redefines it. */
#include <setjmp.h>
#include <intrin.h>

static inline size_t host_strlcpy(char* dst, const char* src, size_t size) {
    size_t len = strlen(src);
    if(size) {
        size_t n = len >= size ? size - 1 : len;
        memcpy(dst, src, n);
        dst[n] = '\0';
    }
    return len;
}
static inline size_t host_strlcat(char* dst, const char* src, size_t size) {
    size_t used = strnlen(dst, size);
    return used + host_strlcpy(dst + used, src, size > used ? size - used : 0);
}
#define strlcpy     host_strlcpy
#define strlcat     host_strlcat
#define strcasecmp  _stricmp
#define strncasecmp _strnicmp
#endif
