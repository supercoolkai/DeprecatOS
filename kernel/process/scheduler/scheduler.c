#include "process/scheduler/scheduler.h"
#include "kprintf/kprintf.h"
#include "memory/heap/kernelHeap.h"
#include "gdt/tssController.h"
#include "drivers/fb/fbController.h"
#include "memory/paging/paging.h"
#include "hex/hexPrinter.h"
#include "userland/userland.h"
#include "drivers/serial/serialController.h"
#include "gdt/segments.h"
#include "memory/boundaries/boundaries.h"
#include "exceptions/exceptions.h"
#include "errors.h"
#include <stddef.h>

static Process *current;
Process *proc_head;

static uint32_t curr_pid = 1;

void scheduler_init(void)
{
  Process *p = kmalloc(sizeof(Process));
  p->malloc_addr = 0;
  p->tree_addr = kernel_tree;
  p->pid = curr_pid;
  curr_pid++;
  current = p;
  
  p->next = proc_head;
  p->parent_pid = 0;
  proc_head = p;
}

uint32_t schedule(uint32_t esp)
{
  if(pqueue_is_empty())
    return esp;

  current->esp = esp;
  pqueue_push(current);
  current = pqueue_pop();

  if(current->malloc_addr != 0)
    tss_set_esp(current->malloc_addr + STACK_SIZE); 

  write_cr3(current->tree_addr);

  return current->esp;
}

static Process *create_proc_no_forgery(void)
{
  Process *p = kmalloc(sizeof(Process));
  
  if (!p)
    return NULL;

  uint32_t stackAlloc = (uint32_t) kmalloc(STACK_SIZE);

  if(!stackAlloc)
    return NULL;

  // zero all rows that not used yet
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    p->user_mem_rows[i] = (struct region_row) {0, 0, 0};
  }

  p->malloc_addr = stackAlloc;
  p->tree_addr = kernel_tree;
  p->grown_pages = 0;
  p->pid = curr_pid;
  curr_pid++;

  p->next = proc_head;
  proc_head = p;
  
  p->parent_pid = 0;

  return p;
}

void create_process(void (*entry)(void))
{
  Process *p = create_proc_no_forgery();

  if(p == NULL)
    return;
  
  p->esp = p->malloc_addr + STACK_SIZE - KERNEL_FRAME_SIZE;

  uint32_t *frame = (uint32_t *)p->esp;

  // Btw the reason these are zeroed
  // is because this is for the general 
  // purpose registers, but cuz
  // its a brand new process it has no history 
  // so everything should be zeroed
  for (int i = 0; i < 10; i ++)
    frame[i] = 0;
  
  frame[FRAME_EIP_INDEX] = (uint32_t) entry;
  frame[FRAME_CS_INDEX] = KERNEL_CODE_SEGMENT_SEL;
  frame[FRAME_EFLAGS_INDEX] = INTERRUPT_AND_RESERVED_EFLAGS;
  
  pqueue_push(p);
}

void create_user_process(uint32_t entry, uint32_t user_stack_top, struct region_row *rows, uint32_t tree_addr)
{
  Process *p = create_proc_no_forgery();

  if(p == NULL)
    return;
 
  p->esp = p->malloc_addr + STACK_SIZE - USER_FRAME_SIZE;
  
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    p->user_mem_rows[i] = rows[i];
  }

  p->tree_addr = tree_addr;

  uint32_t *frame = (uint32_t *)p->esp;
  
  // Btw the reason these are zeroed
  // is because this is for the general 
  // purpose registers, but cuz
  // its a brand new process it has no history 
  // so everything should be zeroed
  for (int i = 0; i < 10; i ++)
    frame[i] = 0;
  
  frame[FRAME_EIP_INDEX] = entry;
  frame[FRAME_CS_INDEX] = USER_CODE_SEGMENT_SEL;
  frame[FRAME_EFLAGS_INDEX] = INTERRUPT_AND_RESERVED_EFLAGS;
  frame[FRAME_USER_ESP_INDEX] = user_stack_top;
  frame[FRAME_SS_INDEX] = USER_DATA_SEGMENT_SEL;
  
  pqueue_push(p);
}

uint32_t kill_current(void)
{
  kprintf(KPRINTF_YELLOW "\nATTEMPTING PKILL\n" KPRINTF_RESET);

  if (pqueue_is_empty()){
    panic("\nEPIC PKILL FAIL\n");
  }

  Process *victim = current; 

  Process *next = pqueue_pop();

  current = next;

  if(current->malloc_addr != 0)
    tss_set_esp(current->malloc_addr + STACK_SIZE);

  teardown_tree(victim->tree_addr);
  write_cr3(current->tree_addr);
  teardown_root(victim->tree_addr);

  if (proc_head == victim){
    proc_head = victim->next;
  }
  else{
    Process *curr_walk = proc_head;
    while (curr_walk->next != victim) {
      curr_walk = curr_walk->next;
    }

    curr_walk->next = victim->next;
  }

  kfree((void *) (victim->malloc_addr));

  kfree((void *) victim);


  return current->esp;
}

struct region_row *get_current_rows(void)
{
  return current->user_mem_rows;
}

uint32_t get_current_tree(void)
{
  return current->tree_addr;
}

uint32_t get_curr_grown_pages(void)
{
  return current->grown_pages;
}

void inc_curr_grown_pages(void)
{
  current->grown_pages++;
}

uint32_t get_current_pid(void)
{
  return current->pid;
}

bool find_process(uint32_t pid, Process **p_out)
{ 
  Process *curr_walk = proc_head;
  while (curr_walk && curr_walk->pid != pid) {
    curr_walk = curr_walk->next;
  }

  if (!curr_walk) {
    return false; // NOTE: Caller better know that it returns a null pointer
  }
  
  *p_out = curr_walk;

  return true;
}

bool find_pid(uint32_t pid)
{
  Process *throwaway;
  return find_process(pid, &throwaway);
}

uint32_t set_curr_proc_user(uint32_t entry, uint32_t user_stack_top, struct region_row *rows, uint32_t tree_addr)
{
  if (!current->malloc_addr){
    uint32_t stackAlloc = (uint32_t) kmalloc(STACK_SIZE);

    if(!stackAlloc)
      return GENERAL_ERROR;
    
    current->malloc_addr = stackAlloc;
  }

  current->grown_pages = 0;

  current->esp = current->malloc_addr + STACK_SIZE - USER_FRAME_SIZE;
  
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    current->user_mem_rows[i] = rows[i];
  }

  current->tree_addr = tree_addr;

  uint32_t *frame = (uint32_t *)current->esp;
  
  // Btw the reason these are zeroed
  // is because this is for the general 
  // purpose registers, but cuz
  // its a brand new process it has no history 
  // so everything should be zeroed
  for (int i = 0; i < 10; i ++)
    frame[i] = 0;
  
  frame[FRAME_EIP_INDEX] = entry;
  frame[FRAME_CS_INDEX] = USER_CODE_SEGMENT_SEL;
  frame[FRAME_EFLAGS_INDEX] = INTERRUPT_AND_RESERVED_EFLAGS;
  frame[FRAME_USER_ESP_INDEX] = user_stack_top;
  frame[FRAME_SS_INDEX] = USER_DATA_SEGMENT_SEL;

  tss_set_esp(current->malloc_addr + STACK_SIZE);

  return current->esp;
}

uint32_t fork(uint32_t *frame)
{
  Process *p = create_proc_no_forgery();

  if(p == NULL)
    return 0;
  
  uint32_t tree_addr;
  if (!copy_tree(current->tree_addr, &tree_addr)){
    proc_head = p->next;
    kfree((void *) p->malloc_addr);
    kfree((void *) p);
    return 0;
  }
 
  p->esp = p->malloc_addr + STACK_SIZE - USER_FRAME_SIZE;
  
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    p->user_mem_rows[i] = current->user_mem_rows[i];
  }

  p->tree_addr = tree_addr;

  p->grown_pages = current->grown_pages;
  p->parent_pid = current->pid;
  
  for (uint32_t i = 0; i < USER_FRAME_SIZE / sizeof(uint32_t); i++) {
    ((uint32_t *)p->esp)[i] = frame[i];
  }

  ((uint32_t *)p->esp)[7] = 0; // Just to let the child know whos boss

  pqueue_push(p);

  return p->pid;
}
