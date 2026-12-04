#ifndef LOADER_H
#define LOADER_H

#include <stdint.h>
#include "memory/boundaries/boundaries.h"

uint32_t load_elf(const char *path, uint32_t tree_addr, struct region_row *rows_out, uint32_t *entry_addr_out);

#endif
