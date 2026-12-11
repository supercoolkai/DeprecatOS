#ifndef USERLAND_H
#define USERLAND_H

#include "memory/boundaries/boundaries.h"

#define CODE_BOTTOM KERNEL_END

#define STACK_TOP 0xFF800000
#define STACK_CAP 0x800000
#define STACK_BOTTOM (STACK_TOP - STACK_CAP)

#define STACK_HEAP_GAP STACK_CAP

#define HEAP_BOTTOM 0x80000000
#define HEAP_TOP (STACK_BOTTOM - STACK_HEAP_GAP)
#define HEAP_CAP (HEAP_TOP - HEAP_BOTTOM)

#define CODE_TOP (CODE_BOTTOM + ((HEAP_BOTTOM - CODE_BOTTOM) / 2))

#define STACK_ROW_POS 0
#define HEAP_ROW_POS 1
#define MISC_ROW_POS 2

uint32_t exec(const char *path, char *args, uint32_t args_count, uint32_t args_size);

#endif
