#pragma once

#include <stddef.h>

// Optional firmware resources only. Return NULL on fragmentation or insufficient
// space, leaving a reserve for the GUI and other services. Free with free().
void* memmgr_try_alloc(size_t size, size_t reserve);
void* memmgr_try_aligned_alloc(size_t size, size_t alignment, size_t reserve);
