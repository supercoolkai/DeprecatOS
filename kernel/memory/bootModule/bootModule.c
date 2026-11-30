#include "memory/bootModule/bootModule.h"
#include "memory/frameAlloc/frameAllocator.h"
#include "memory/mmap/memoryMap.h"

void protect_boot_modules(MBIInfo *info)
{
  if (!(info->flags & MBI_HAS_MODULES_BIT))
    return;

  uint32_t entries_addr = info->mods_addr;
  uint32_t entries_count = info->mods_count;

  struct module_entry *entries = (struct module_entry *) entries_addr;

  mark_used_region(entries_addr, entries_count * sizeof(struct module_entry));

  for (uint32_t i = 0; i < entries_count; i++) {
    uint32_t start = entries[i].start;
    uint32_t end = entries[i].end;

    mark_used_region(start, end - start);

    char *str = (char *) entries[i].string_addr;
    uint32_t str_len = 0;

    while (str[str_len++]);

    mark_used_region(entries[i].string_addr, str_len);
  }
}


void release_boot_modules(MBIInfo *info)
{
  if (!(info->flags & MBI_HAS_MODULES_BIT))
    return;

  uint32_t entries_addr = info->mods_addr;
  uint32_t entries_count = info->mods_count;

  struct module_entry *entries = (struct module_entry *) entries_addr;

  mark_free_region_public(entries_addr, entries_count * sizeof(struct module_entry));

  for (uint32_t i = 0; i < entries_count; i++) {
    uint32_t start = entries[i].start;
    uint32_t end = entries[i].end;

    mark_free_region_public(start, end - start);

    char *str = (char *) entries[i].string_addr;
    uint32_t str_len = 0;

    while (str[str_len++]);

    mark_free_region_public(entries[i].string_addr, str_len);
  }
}
