"""Compile the firmware heap implementation with a small, single-threaded host arena."""
from host import exercise, section

HEAP = "furi/core/memmgr_heap.c"
MEM = "furi/core/memmgr.c"
exercise(r"""
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#define portBYTE_ALIGNMENT 8U
#define portBYTE_ALIGNMENT_MASK 7U
#define portPOINTER_SIZE_TYPE uintptr_t
#define configTOTAL_HEAP_SIZE 32768
#define configASSERT(x) assert(x)
#define furi_assert(x) assert(x)
#define furi_check(x, ...) assert(x)
#define furi_crash(x) abort()
#define FURI_IS_IRQ_MODE() false
#define vTaskSuspendAll() ((void)0)
#define xTaskResumeAll() 0
#define memmgr_heap_init() ((void)0)
#define mtCOVERAGE_TEST_MARKER() ((void)0)
#define traceMALLOC(p, n) ((void)0)
#define traceFREE(p, n) ((void)0)
#define PRIVILEGED_DATA
#define PRIVILEGED_FUNCTION
static _Alignas(8) uint8_t __heap_start__[configTOTAL_HEAP_SIZE];
#define SRAM_BASE ((uintptr_t)__heap_start__)
""" + section(HEAP, "#define heapMINIMUM_BLOCK_SIZE", "/* Furi heap extension */")
    + section(HEAP, "size_t memmgr_heap_get_block_size(", "void memmgr_heap_printf_free_blocks(")
    + section(HEAP, "static void* memmgr_heap_alloc(", "void vPortGetHeapStats(")
    + """
#define malloc pvPortMalloc
#define free vPortFree
#define realloc test_realloc
""" + section(MEM, "void* realloc(", "void* calloc(")
    + section(MEM, "static void* memmgr_aligned_alloc(", "void aligned_free(")
    + """
int main(void) {
    uint8_t* block = pvPortMalloc(41);
    memset(block, 7, 41);
    assert(test_realloc(block, 48) == block);
    block = test_realloc(block, 113);
    assert(block[40] == 7 && block[112] == 0);
    assert(test_realloc(block, 0) == NULL);
    const size_t start = xPortGetFreeHeapSize();
    assert(!memmgr_try_alloc(0, 0));
    assert(!memmgr_try_alloc(SIZE_MAX, 0));
    assert(!memmgr_try_alloc(256, SIZE_MAX));
    assert(!memmgr_try_alloc(start - 512, 512));
    assert(!memmgr_try_aligned_alloc(42, 3, 512));
    assert(!memmgr_try_aligned_alloc(SIZE_MAX, 8, 512));
    for(size_t alignment = 0; alignment <= 1024; alignment = alignment ? alignment*2 : 1) {
        void* p = memmgr_try_aligned_alloc(333, alignment, 1024);
        assert(p && (!alignment || !((uintptr_t)p % alignment)));
        memset(p, 0xaa, 333);
        vPortFree(((void**)p)[-1]);
    }
    void* blocks[64] = {0};
    size_t bytes[64] = {0};
    uint32_t seed = 773;
    for(unsigned i = 0; i < 50000; i++) {
        seed = seed * 1664525U + 1013904223U;
        unsigned slot = seed >> 26;
        if(blocks[slot]) {
            uint8_t* p = blocks[slot];
            for(size_t j = 0; j < bytes[slot]; ++j) assert(p[j] == slot + 1);
            vPortFree(p);
            blocks[slot] = NULL;
        } else {
            bytes[slot] = (seed % 2133) + 1;
            blocks[slot] = memmgr_try_alloc(bytes[slot], 2048);
            if(blocks[slot]) {
                uint8_t* p = blocks[slot];
                for(size_t j = 0; j < bytes[slot]; ++j) assert(!p[j]);
                memset(p, slot + 1, bytes[slot]);
            }
        }
        assert(xPortGetFreeHeapSize() >= 2048);
    }
    for(unsigned i = 0; i < 64; i++) vPortFree(blocks[i]);
    assert(xPortGetFreeHeapSize() == start && xStart.pxNextFreeBlock->xBlockSize == start);
}
""")
print("Heap alignment, overflow, 50000 operations, reserve and coalescing passed")
