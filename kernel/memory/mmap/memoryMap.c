#include "memory/mmap/memoryMap.h"
#include "kprintf/kprintf.h"
#include "colors/colors.h"
#include "drivers/serial/serialController.h"
#include "hex/hexPrinter.h"
#include <stdint.h>



static void print_entry(uint64_t base, uint64_t len, uint32_t type)
{
  kprintf(ANSI_GREEN "base: " ANSI_RESET);
  print_hex(base, GREEN);

  kprintf(ANSI_GREEN "\nlen: " ANSI_RESET);
  print_hex(len, GREEN);

  kprintf(ANSI_GREEN "\ntype: " ANSI_RESET);
  print_hex(type, GREEN);

  kprintf(ANSI_GREEN "\n\n" ANSI_RESET);
}



void mmap_print(const MBIInfo *info)
{
  mmap_walk(info, print_entry);
}


void mmap_walk(const MBIInfo *info, void (*fn)(uint64_t base, uint64_t len, uint32_t type))
{
  if ((info->flags & (1 << 6)) == 0){
    kprintf(ANSI_YELLOW "Bad flags" ANSI_RESET);
    return;
  }
  
  MemoryMapEntry *entry;

  for (uint32_t i = info->mmap_addr; i < info->mmap_addr + info-> mmap_length; i += entry->size+4){
    entry = (MemoryMapEntry *)i;
    
    uint64_t base = ((uint64_t) entry->baseLo) |
      (((uint64_t)entry->baseHi) << 32);

    uint64_t len = ((uint64_t) entry-> lenLo) |
      (((uint64_t) entry->lenHi) << 32);

    fn(base, len, entry->type);
  }
}

