#include "ulib/malloc/malloc.h"
#include "sys/syscall.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct {
  uint32_t size;
  uint32_t is_free;
} BlockHeader;

static uint32_t heap_start;
static uint32_t heap_end;
static bool init_ran = false;

void *malloc(uint32_t size)
{
  if (!init_ran){
    struct region_row heap_row;
    get_heap_row(&heap_row);

    heap_start = (uint32_t) heap_row.addr_lo;
    heap_end = (uint32_t) heap_row.addr_hi;

    BlockHeader *h = (BlockHeader*)heap_start;
    h->size = heap_end - heap_start - sizeof(BlockHeader);
    h->is_free = 1;
    init_ran = true;
  }

  uint32_t wanted = (size + 3) & ~3u;
  BlockHeader *h; 

  for (uint32_t cursor = heap_start;
  cursor < heap_end; cursor +=
  sizeof(BlockHeader) + h->size) {
    h = (BlockHeader *)cursor;

    if (h->is_free && h->size >= wanted) {
      if(h->size - wanted > sizeof(BlockHeader)) {
        uint32_t new_addr = cursor + sizeof(BlockHeader) + wanted;
          
        BlockHeader *n = (BlockHeader *)new_addr;
        n->size = h->size - wanted - sizeof(BlockHeader);
        n->is_free = 1;
        h->size = wanted;
      }
    h->is_free = 0;
    return (void *)(h + 1);
    }
  }

  return 0;
}

void free(void *ptr)
{
  if (ptr == NULL)
    return;

  BlockHeader *h = (BlockHeader *) ptr - 1;

  h->is_free = 1;

  uint32_t cursor = ((uint32_t) ptr + h->size);
  BlockHeader *c = (BlockHeader *)cursor;
  
  
  while (cursor < heap_end && c->is_free) 
  {
    h->size += c->size + sizeof(BlockHeader);
    
    cursor = (uint32_t)ptr + h->size;

    c = (BlockHeader *)cursor;
  }
}
