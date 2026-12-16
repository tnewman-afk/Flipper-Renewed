#pragma once

#include <stddef.h>

// Optional aligned allocation. Free with aligned_free().
void* memmgr_try_aligned_alloc(size_t size, size_t alignment, size_t reserve);
