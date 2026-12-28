#ifndef MEM_SHARE_H
#define MEM_SHARE_H

#include <stdint.h>
#include <stdbool.h>
#include "memory/structs/physAddr.h"

#define MAX_MAPPINGS 32

typedef struct sharedRegion {
  uint32_t id;

  uint32_t sz_p; // pages
  phys_addr_t *frames; // kmalloc'd at init

  uint32_t user_cnt; // mappers

  uint32_t creator_pid;
  bool creator_is_parent;

  struct sharedRegion *next;
} sharedRegion;

typedef struct {
  sharedRegion *region;
  uint32_t addr;
} sharedMapping;

sharedRegion *make_shared_region(uint32_t sz, uint32_t creator_pid);
sharedRegion *find_shared_region(uint32_t id);
void inc_shared_region_user_cnt(sharedRegion *p);
bool dec_shared_region_user_cnt(sharedRegion *p);
bool release_shared_region_as_creator(uint32_t id, uint32_t pid);
bool release_all_shared_regions_as_creator(uint32_t pid);
uint32_t map_shared_region(sharedMapping *mappings, sharedRegion *region);
bool unmap_shared_region(sharedMapping *mappings, uint32_t tree_addr, uint32_t addr);
void unmap_all_shared_regions(sharedMapping *mappings);
bool handle_shared_mapping_fault(sharedMapping *mappings, uint32_t tree_addr, uint32_t addr);

#endif
