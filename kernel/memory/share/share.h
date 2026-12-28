#ifndef MEM_SHARE_H
#define MEM_SHARE_H

#include <stdint.h>
#include <stdbool.h>
#include "memory/structs/physAddr.h"

typedef struct sharedPage {
  uint32_t id;

  uint32_t sz_p; // pages
  phys_addr_t *frames; // kmalloc'd at init

  uint32_t user_cnt; // mappers

  uint32_t creator_pid;
  bool creator_is_parent;

  struct sharedPage *next;
} sharedPage;

sharedPage *make_shared_page(uint32_t sz, uint32_t creator_pid);
sharedPage *find_shared_page(uint32_t id);
void inc_shared_page_user_cnt(sharedPage *p);
bool dec_shared_page_user_cnt(sharedPage *p);
bool release_shared_page_as_creator(uint32_t id, uint32_t pid);
bool release_all_shared_pages_as_creator(uint32_t pid);

#endif
