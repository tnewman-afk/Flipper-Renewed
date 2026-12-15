#include "memmgr.h"
#include "memmgr_private.h"
#include <string.h>
#include <stdbool.h>
#include <furi_hal_memory.h>
#include <FreeRTOS.h>

extern void* pvPortMalloc(size_t xSize);
extern void vPortFree(void* pv);
extern size_t xPortGetFreeHeapSize(void);
extern size_t xPortGetTotalHeapSize(void);
extern size_t xPortGetMinimumEverFreeHeapSize(void);
extern size_t memmgr_heap_get_block_size(const void* pv);

void* malloc(size_t size) {
    return pvPortMalloc(size);
}

void free(void* ptr) {
    vPortFree(ptr);
}

void* realloc(void* ptr, size_t size) {
    if(size == 0) {
        vPortFree(ptr);
        return NULL;
    }

    if(!ptr) return pvPortMalloc(size);
    const size_t old_size = memmgr_heap_get_block_size(ptr);
    // Reallocating within the same alignment bucket cannot reclaim any memory.
    if(size <= old_size && old_size - size < portBYTE_ALIGNMENT) return ptr;
    void* p = pvPortMalloc(size);
    // A growing block can only copy the original payload. The new tail is already zeroed.
    memcpy(p, ptr, (old_size < size) ? old_size : size);
    vPortFree(ptr);
    return p;
}

void* calloc(size_t count, size_t size) {
    size_t total;
    // A product that wraps around would hand back a block far smaller than the caller
    // believes it has. No heap can meet such a request, so it ends the way an
    // allocation that does not fit does, instead of in a silent overflow later
    furi_check(!__builtin_mul_overflow(count, size, &total), "out of memory");
    return pvPortMalloc(total);
}

char* strdup(const char* s) {
    // arg s marked as non-null, so we need hack to check for NULL
    furi_check(((uint32_t)s << 2) != 0);

    size_t siz = strlen(s) + 1;
    char* y = pvPortMalloc(siz);
    memcpy(y, s, siz);

    return y;
}

size_t memmgr_get_free_heap(void) {
    return xPortGetFreeHeapSize();
}

size_t memmgr_get_total_heap(void) {
    return configTOTAL_HEAP_SIZE;
}

size_t memmgr_get_minimum_free_heap(void) {
    return xPortGetMinimumEverFreeHeapSize();
}

void* __wrap__malloc_r(struct _reent* r, size_t size) {
    UNUSED(r);
    return pvPortMalloc(size);
}

void __wrap__free_r(struct _reent* r, void* ptr) {
    UNUSED(r);
    vPortFree(ptr);
}

void* __wrap__calloc_r(struct _reent* r, size_t count, size_t size) {
    UNUSED(r);
    return calloc(count, size);
}

void* __wrap__realloc_r(struct _reent* r, void* ptr, size_t size) {
    UNUSED(r);
    return realloc(ptr, size);
}

void* memmgr_alloc_from_pool(size_t size) {
    void* p = furi_hal_memory_alloc(size);
    if(p == NULL) p = malloc(size);

    return p;
}

size_t memmgr_pool_get_free(void) {
    return furi_hal_memory_get_free();
}

size_t memmgr_pool_get_max_block(void) {
    return furi_hal_memory_max_pool_block();
}

static void* memmgr_aligned_alloc(size_t size, size_t alignment, size_t reserve, bool optional) {
    // ELF alignment 0 or 1 means no extra alignment. The hidden pointer must still be aligned.
    if(alignment & (alignment - 1)) return NULL;
    if(alignment < sizeof(void*)) alignment = sizeof(void*);
    const size_t offset = alignment - 1 + sizeof(void*);
    if(size > SIZE_MAX - offset) return NULL;
    void* raw = optional ? memmgr_try_alloc(size + offset, reserve) : malloc(size + offset);
    if(!raw) return NULL;
    void** aligned = (void**)(((uintptr_t)raw + offset) & ~(alignment - 1));
    aligned[-1] = raw;
    return aligned;
}

void* memmgr_try_aligned_alloc(size_t size, size_t alignment, size_t reserve) {
    return memmgr_aligned_alloc(size, alignment, reserve, true);
}

void* aligned_malloc(size_t size, size_t alignment) {
    return memmgr_aligned_alloc(size, alignment, 0, false);
}

void aligned_free(void* p) {
    if(p) {
        free(((void**)p)[-1]);
    }
}
