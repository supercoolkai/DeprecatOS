#ifndef USERLAND_H
#define USERLAND_H

#include "memory/boundaries/boundaries.h"

#define MISC_PAGE_CNT 255
#define CODE_TOP (KERNEL_END + 0x1000 * (MISC_PAGE_CNT + 1))
#define CODE_BOTTOM KERNEL_END

#define STACK_TOP 0xFF800000
#define STACK_CAP 0x800000
#define STACK_BOTTOM (STACK_TOP - STACK_CAP)

#define STACK_HEAP_GAP STACK_CAP

#define HEAP_BOTTOM 0x80000000
#define HEAP_TOP (STACK_BOTTOM - STACK_HEAP_GAP)
#define HEAP_CAP (HEAP_TOP - HEAP_BOTTOM)

void userland_init(void);

#endif
