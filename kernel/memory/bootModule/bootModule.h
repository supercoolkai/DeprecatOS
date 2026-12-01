#ifndef BOOT_MODULE_H
#define BOOT_MODULE_H

#include "memory/mmap/memoryMap.h"

struct module_entry {
  uint32_t start;
  uint32_t end;
  uint32_t string_addr;

  uint32_t reserved;
} __attribute__((packed));

void protect_boot_modules(MBIInfo *info);
void release_boot_modules(MBIInfo *info);
uint32_t map_module_scratch_page(uint32_t phys);
void unmap_module_scratch_page(void);
void modules_init(void);

#endif
