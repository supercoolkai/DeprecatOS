#ifndef PROCESSQUEUE_H
#define PROCESSQUEUE_H

#include <stdint.h>
#include <stdbool.h>
#include "memory/boundaries/boundaries.h"
#include "process/fd/fd.h"
#include "memory/share/share.h"

#define PQUEUE_SIZE_ELEMENTS 256

typedef struct Process{
  uint32_t esp;
  uint32_t stack_addr;
  uint32_t malloc_addr;

  struct region_row user_mem_rows[MAX_ROWS];

  uint32_t tree_addr;
  uint32_t grown_pages;
  
  uint32_t pid;
  struct Process *next;

  uint32_t parent_pid;

  uint32_t asleep_for;
  uint64_t wake_deadline;

  bool adopted;
  bool owes_unmap;

  proc_fd fds[MAX_FDS];
  sharedMapping mappings[MAX_MAPPINGS];

  uint32_t bytes_transferred;
} Process;

void pqueue_init(void);
Process *pqueue_pop(void);
bool pqueue_push(Process *p);
Process *pqueue_peek(void);
bool pqueue_is_empty(void);
unsigned char pqueue_size(void);

#endif
