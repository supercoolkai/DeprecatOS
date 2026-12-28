#include "memory/share/share.h"
#include "memory/heap/kernelHeap.h"
#include "memory/paging/paging.h"
#include "memory/frameAlloc/frameAllocator.h"
#include "userland/userland.h"
#include "drivers/fb/fbController.h"
#include "errors.h"
#include <stddef.h>

#define MAX_SHARED_SIZE 0x4000000

static uint32_t current_id = 0;
static sharedRegion *head = NULL;

sharedRegion *make_shared_region(uint32_t sz, uint32_t creator_pid)
{
  if (!sz || sz > MAX_SHARED_SIZE)
    return NULL;
  sharedRegion *p = kmalloc(sizeof(sharedRegion));
  if (!p) {
    return NULL;
  }

  p->id = current_id++;
  p->sz_p = (sz + PAGE_SIZE - 1) / PAGE_SIZE;
  p->frames = kmalloc(p->sz_p * sizeof(phys_addr_t));
  if (!p->frames){
    kfree(p);
    return NULL;
  }
  for (uint32_t i = 0; i < p->sz_p; i++) {
    p->frames[i] = (phys_addr_t) {0};
  }
  p->user_cnt = 0;
  p->creator_pid = creator_pid;
  p->creator_is_parent = true;

  if (!head){
    head = p;
    p->next = NULL;
  }
  else{
    p->next = head;
    head = p;
  }

  return p;
}

static bool release_if_unused(sharedRegion *p)
{
  if (p->user_cnt == 0 && !p->creator_is_parent) {
    for (uint32_t i = 0; i < p->sz_p; i++) {
      if (p->frames[i].addr)
        free_frame(p->frames[i]);
    }

    if (head == p){
      head = p->next;
    }
    else{
      sharedRegion *curr_walk = head;
      while (curr_walk->next != p) {
        curr_walk = curr_walk->next;
      }

      curr_walk->next = p->next;
    }

    kfree(p->frames);
    kfree(p);

    return true;
  }
  return false;
}

sharedRegion *find_shared_region(uint32_t id)
{
  sharedRegion *curr_walk = head;
  while (curr_walk) {
    if (curr_walk->id == id)
      break;
    curr_walk = curr_walk->next;
  }

  if (curr_walk)
    return curr_walk;

  return NULL;
}

void inc_shared_region_user_cnt(sharedRegion *p)
{
  p->user_cnt++;
}

bool dec_shared_region_user_cnt(sharedRegion *p)
{
  if (p->user_cnt > 0)
    p->user_cnt--;
  
  return release_if_unused(p);
}

bool release_shared_region_as_creator(uint32_t id, uint32_t pid)
{
  sharedRegion *p;
  if (!(p = find_shared_region(id)))
    return false;

  if (p->creator_pid == pid && p->creator_is_parent){
    p->creator_is_parent = false;
    release_if_unused(p);
    return true;
  }

  return false;
}

bool release_all_shared_regions_as_creator(uint32_t pid)
{
  bool released_a_page = false;

  sharedRegion *curr_walk = head;
  while (curr_walk){
    if (curr_walk->creator_pid == pid && curr_walk->creator_is_parent){
      sharedRegion *p = curr_walk;
      curr_walk = curr_walk->next;

      released_a_page = true;
      p->creator_is_parent = false;
      release_if_unused(p);
    }
    else{
      curr_walk = curr_walk->next;
    }
  }

  return released_a_page;
}

static uint32_t find_free_region(sharedMapping *mappings, uint32_t p_sz)
{
  uint32_t addr = CODE_TOP;
  while(addr + p_sz * PAGE_SIZE <= PROC_FB_START) {
    bool success = true;
    for (uint32_t i = 0; i < MAX_MAPPINGS; i++) {
      if (!mappings[i].region)
        continue;

      if (mappings[i].addr < addr || mappings[i].addr >= addr + p_sz * PAGE_SIZE)
        continue;

      addr = mappings[i].addr + mappings[i].region->sz_p * PAGE_SIZE;
      success = false;
      break;
    }

    if (success) 
      return addr;
  }

  return GENERAL_ERROR;
}

uint32_t map_shared_region(sharedMapping *mappings, sharedRegion *region)
{
  if (region->sz_p == 0)
    return GENERAL_ERROR;

  uint32_t map_n = 0xFFFFFFFF;
  for (int i = 0; i < MAX_MAPPINGS; i++) {
    if (!mappings[i].region && mappings[i].addr == 0){
      map_n = i;
      break;
    }
  }

  if (map_n == 0xFFFFFFFF)
    return GENERAL_ERROR;

  uint32_t addr = find_free_region(mappings, region->sz_p);
  if (addr == GENERAL_ERROR)
    return GENERAL_ERROR;

  mappings[map_n].region = region;
  mappings[map_n].addr = addr;

  inc_shared_region_user_cnt(region);

  return addr;
}

bool unmap_shared_region(sharedMapping *mappings, uint32_t tree_addr, uint32_t addr)
{
  uint32_t map_n = 0xFFFFFFFF;
  for (int i= 0; i < MAX_MAPPINGS; i++) {
    if (mappings[i].region && mappings[i].addr == addr){
      map_n = i;
      break;
    }
  }
  if (map_n == 0xFFFFFFFF)
    return true;

  for (uint32_t a = addr; a < addr + mappings[map_n].region->sz_p* PAGE_SIZE; a += PAGE_SIZE) {
    unmap_kernel_page(tree_addr, a);
  }

  sharedRegion *region = mappings[map_n].region;
  mappings[map_n].region = NULL;
  mappings[map_n].addr = 0;

  return dec_shared_region_user_cnt(region);
}

void unmap_all_shared_regions(sharedMapping *mappings)
{
  for (int i = 0; i < MAX_MAPPINGS; i ++) {
    if (!mappings[i].region && mappings[i].addr == 0)
      continue;

    dec_shared_region_user_cnt(mappings[i].region);
    
    mappings[i].region = NULL;
    mappings[i].addr = 0;
  }
}

bool handle_shared_mapping_fault(sharedMapping *mappings, uint32_t tree_addr, uint32_t addr)
{
  uint32_t map_n = 0xFFFFFFFF;
  for (uint32_t i = 0; i < MAX_MAPPINGS; i++) {
    if (!mappings[i].region && mappings[i].addr == 0)
       continue;
    uint32_t map_addr_lo = mappings[i].addr;
    uint32_t map_addr_hi = mappings[i].addr + mappings[i].region->sz_p * PAGE_SIZE;

    if (addr >= map_addr_lo && addr < map_addr_hi){
      map_n = i;
      break;
    }
  }
  if (map_n == 0xFFFFFFFF)
    return false;

  if (free_frames < 2)
    return false;

  uint32_t pg_n = (addr - mappings[map_n].addr) / PAGE_SIZE;
  uint32_t virt = addr - (addr % PAGE_SIZE);

  bool new_frame = false;
  phys_addr_t frame = mappings[map_n].region->frames[pg_n];
  if (!frame.addr){
    frame = alloc_frame();
    if (!frame.addr)
      return false;
    mappings[map_n].region->frames[pg_n] = frame;
    new_frame = true;
  }

  map_kernel_page(tree_addr, virt, frame, PAGE_PRESENT | PAGE_RW | PAGE_NX | PAGE_USER | PAGE_BORROWED);

  if (new_frame){
    for (uint32_t i = 0; i < FRAME_SIZE_BYTES; i++){
      ((uint8_t *) virt)[i] = 0;
    }
  }

  return true;
}
