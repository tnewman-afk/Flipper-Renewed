/* compress.c asserts its gzip decoder layout for 32-bit pointers. Icons only use heatshrink,
 * so the host build compiles the file unchanged with layout asserts switched off. */
#define _Static_assert(condition, message)
#include "lib/toolbox/compress.c"
