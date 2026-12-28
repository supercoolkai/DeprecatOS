#include "memory/share/share.h"
#include "memory/heap/kernelHeap.h"
#include "memory/paging/paging.h"
#include "memory/frameAlloc/frameAllocator.h"
#include <stddef.h>

#define MAX_SHARED_SIZE 0x4000000

static uint32_t current_id = 0;
static sharedPage *head = NULL;

sharedPage *make_shared_page(uint32_t sz, uint32_t creator_pid)
{
  if (!sz || sz > MAX_SHARED_SIZE)
    return NULL;
  sharedPage *p = kmalloc(sizeof(sharedPage));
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

static bool release_if_unused(sharedPage *p)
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
      sharedPage *curr_walk = head;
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

sharedPage *find_shared_page(uint32_t id)
{
  sharedPage *curr_walk = head;
  while (curr_walk) {
    if (curr_walk->id == id)
      break;
    curr_walk = curr_walk->next;
  }

  if (curr_walk)
    return curr_walk;

  return NULL;
}

void inc_shared_page_user_cnt(sharedPage *p)
{
  p->user_cnt++;
}

bool dec_shared_page_user_cnt(sharedPage *p)
{
  if (p->user_cnt > 0)
    p->user_cnt--;
  
  return release_if_unused(p);
}

bool release_shared_page_as_creator(uint32_t id, uint32_t pid)
{
  sharedPage *p;
  if (!(p = find_shared_page(id)))
    return false;

  if (p->creator_pid == pid && p->creator_is_parent){
    p->creator_is_parent = false;
    release_if_unused(p);
    return true;
  }

  return false;
}

bool release_all_shared_pages_as_creator(uint32_t pid)
{
  bool released_a_page = false;

  sharedPage *curr_walk = head;
  while (curr_walk){
    if (curr_walk->creator_pid == pid && curr_walk->creator_is_parent){
      sharedPage *p = curr_walk;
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
