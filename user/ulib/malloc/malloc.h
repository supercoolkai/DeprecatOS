#ifndef MALLOC_H
#define MALLOC_H

#include <stdint.h>

void* malloc(uint32_t size);
void free(void *ptr);

#endif
