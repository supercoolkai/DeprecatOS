#include "memory/share/share.h"
#include "memory/heap/kernelHeap.h"
#include "memory/paging/paging.h"
#include "memory/frameAlloc/frameAllocator.h"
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
