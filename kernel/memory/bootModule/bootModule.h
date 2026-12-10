#ifndef BOOT_MODULE_H
#define BOOT_MODULE_H

#include "memory/mmap/memoryMap.h"
#include "memory/structs/physAddr.h"

struct module_entry {
  uint32_t start;
  uint32_t end;
  uint32_t string_addr;

  uint32_t reserved;
} __attribute__((packed));

void protect_boot_modules(MBIInfo *info);
void release_boot_modules(MBIInfo *info);
void unmap_module_scratch_page(void);
void modules_init(void);
uint32_t map_module_scratch_page(phys_addr_t phys);

#endif
