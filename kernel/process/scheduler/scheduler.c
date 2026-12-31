#include "process/scheduler/scheduler.h"
#include "process/listener/listener.h"
#include "drivers/timer/timerController.h"
#include "process/logReader/logReader.h"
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
#include "process/channel/channel.h"
#include "errors.h"
#include <stddef.h>

static Process *current;

proc_death_record *record_head;
Process *proc_head;

Process *idle_proc;

static uint32_t curr_pid = 1;

uint32_t selwait;

static void create_idle_process(void (*entry)(void));

static void idle_loop(void)
{
  for (;;)
    __asm__ volatile ("hlt");
}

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
  p->asleep_for = 0;
  p->wake_deadline = FOREVER_SLEEP_TICK;
  p->adopted = false;
  p->owes_unmap = false;
  p->bytes_transferred = 0;
  proc_head = p;

  for (uint32_t i = 0; i < MAX_FDS; i++) {
    p->fds[i] = (proc_fd) {NULL, FILE_EMPTY};
  }
  for (uint32_t i = 0; i < MAX_MAPPINGS; i++) {
    p->mappings[i] = (sharedMapping) {NULL, 0};
  }

  create_idle_process(idle_loop);
}

static Process *pop_or_idle(void)
{
  if (pqueue_is_empty())
    return idle_proc;
  return pqueue_pop();
}

uint32_t schedule(uint32_t esp)
{
  if(pqueue_is_empty())
    return esp;

  current->esp = esp;
  if (current != idle_proc)
    pqueue_push(current);
  current = pqueue_pop();

  if(current->malloc_addr != 0)
    tss_set_esp(current->malloc_addr + STACK_SIZE); 

  write_cr3(current->tree_addr);
  
  fb_schedule_holder();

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
  p->asleep_for = 0;
  p->wake_deadline = FOREVER_SLEEP_TICK;
  p->adopted = false;
  p->owes_unmap = false;
  p->bytes_transferred = 0;
  
  for (uint32_t i = 0; i <MAX_FDS; i++) {
    p->fds[i] = (proc_fd) {NULL, FILE_EMPTY};
  }
  for (uint32_t i = 0; i < MAX_MAPPINGS; i++) {
    p->mappings[i] = (sharedMapping) {NULL, 0};
  }

  return p;
}

static bool create_death_record(Process *victim)
{
  proc_death_record *p = kmalloc(sizeof(proc_death_record));

  if (!p)
    return false;

  p->pid = victim->pid;
  p->parent_pid = victim->parent_pid;

  p->next = record_head;
  record_head = p;
  return true;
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

static void create_idle_process(void (*entry)(void))
{
  Process *p = create_proc_no_forgery();

  if(p == NULL)
    panic("KERNEL PANIC: creating idle process unexpectedly failed!");
  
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

  idle_proc = p;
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
  Process *victim = current;
  Process *victim_parent;
  
  for (uint32_t i = 0; i < MAX_FDS; i++) {
    close_fd_n(victim->fds, i);
  }

  unmap_all_shared_regions(victim->mappings);
  release_all_shared_regions_as_creator(victim->pid);

  if (victim->parent_pid && find_process(victim->parent_pid, &victim_parent)) {
    if (!wake((uint32_t)victim) && !victim->adopted && !create_death_record(victim)){
      panic("KERNEL PANIC: Failed to create a death record for a killed process");
    }
  }

  Process *curr_walk = proc_head;
  while (curr_walk) {
    if (curr_walk->parent_pid == victim->pid) {
      curr_walk->parent_pid = INIT_PROC_PID;
      curr_walk->adopted = true;
    }
    curr_walk = curr_walk->next;
  }

  proc_death_record *rec_walk = record_head;
  proc_death_record *prev = NULL;

  while (rec_walk) {
    proc_death_record *next = rec_walk->next;
    if (rec_walk->parent_pid == victim->pid) {
      kfree(rec_walk);
      if (prev) {
        prev->next = next;
      }
      else{
        record_head = next;
      }
    }
    else{
      prev = rec_walk;
    }

    rec_walk = next;
  }

  if (victim->pid == INIT_PROC_PID){ 
    panic("KERNEL PANIC: attempted to kill init!!");;
  }

  Process *next = pop_or_idle();

  current = next;

  if(current->malloc_addr != 0)
    tss_set_esp(current->malloc_addr + STACK_SIZE);

  teardown_tree(victim->tree_addr);
  write_cr3(current->tree_addr);
  teardown_root(victim->tree_addr);
  
  screen_holder *holder = fb_get_holder();
  if (holder->pid == victim->pid) {
    fb_switch_holder(true);
  }
  else{
    fb_remove_request(victim->pid);
  }
  fb_schedule_holder();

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

bool find_death_record(uint32_t pid, proc_death_record **record_out)
{
  proc_death_record *curr_walk = record_head;
  while (curr_walk && curr_walk->pid != pid) {
    curr_walk = curr_walk->next;
  }

  if (!curr_walk) {
    return false; // NOTE: Caller better know that it returns a null pointer
  }

  *record_out = curr_walk;
  return true;
}

bool find_pid_death(uint32_t pid)
{
  proc_death_record *throwaway;
  return find_death_record(pid, &throwaway);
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
  
  for (uint32_t i = 0; i <MAX_FDS; i++) {
    p->fds[i] = current->fds[i];
    inc_channel_user_cnt(p->fds[i].ptr, p->fds[i].flags);
    inc_log_reader_user_cnt(p->fds[i].ptr, p->fds[i].flags);
    if (p->fds[i].flags & FILE_LISTENER)
      inc_listener_user_cnt(p->fds[i].ptr);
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

uint32_t sleep(uint32_t addr, uint32_t *frame)
{
  current->esp = (uint32_t) frame;
  current->asleep_for = addr;
  current = pop_or_idle();
  
  if(current->malloc_addr != 0)
    tss_set_esp(current->malloc_addr + STACK_SIZE); 

  write_cr3(current->tree_addr);

  fb_schedule_holder();

  return current->esp;
}

uint32_t wait(uint32_t pid, uint32_t *frame)
{
  proc_death_record *record;
  Process *child;

  if (!pid || pid == current->pid){
    frame[7] = 0;
    return (uint32_t) frame;
  }

  if (find_process(pid, &child)) {
    if (child->parent_pid != current->pid){
      frame[7] = 0;
      return (uint32_t) frame;
    }

    Process *p;
    if (!find_process(pid, &p)) {
      frame[7] = 0;
      return (uint32_t) frame;
    }
    
    frame[7] = GENERAL_SUCCESS;
    return sleep((uint32_t) p, frame);
  }
  else {
    if (!find_death_record(pid, &record)){
      frame[7] = 0;
      return (uint32_t) frame;
    }

    if (record->parent_pid != current->pid){
      frame[7] = 0;
      return (uint32_t) frame;
    }
  }

  if (record_head == record){
    record_head = record->next;
  }
  else{
    proc_death_record *curr_walk = record_head;
    while (curr_walk->next != record) {
      curr_walk = curr_walk->next;
    }

    curr_walk->next = record->next;
  }

  kfree(record);

  frame[7] = GENERAL_SUCCESS;
  return (uint32_t) frame;
}

bool wake(uint32_t addr)
{
  bool woken = false;

  Process *curr_walk = proc_head;
  
  while (curr_walk) {
    if (curr_walk->asleep_for == addr) {
      curr_walk->asleep_for = 0;
      curr_walk->wake_deadline = FOREVER_SLEEP_TICK;
      pqueue_push(curr_walk);
      woken = true;
    }
    curr_walk = curr_walk->next;
  }

  return woken;
}

bool selwake(void)
{
  uint32_t *addr = &selwait;
  return wake((uint32_t) addr);
}

bool get_current_unmap_debt(void)
{
  return current->owes_unmap;
}

void set_current_unmap_debt(bool new_status)
{
  current->owes_unmap = new_status;
}

bool set_process_unmap_debt(uint32_t pid, bool new_status)
{
  Process *p;
  if (!find_process(pid, &p)) {
    return false;
  }
  p->owes_unmap = new_status;
  return true;
}

proc_fd *get_current_fds(void)
{
  return current->fds;
}

sharedMapping *get_current_mappings(void)
{
  return current->mappings;
}

uint32_t get_current_bytes_transferred(void)
{
  return current->bytes_transferred;
}

void set_current_bytes_transferred(uint32_t new_val)
{
  current->bytes_transferred = new_val;
}

void enforce_proc_wake_deadline(void)
{
  Process *curr_walk = proc_head;
  while (curr_walk) {
    if (curr_walk->wake_deadline <= timer_get_tick() && curr_walk->asleep_for) {
      curr_walk->asleep_for = 0;
      curr_walk->wake_deadline = FOREVER_SLEEP_TICK;
      pqueue_push(curr_walk);
    }
    curr_walk = curr_walk->next;
  }
}

void set_current_wake_deadline(uint64_t new_deadline)
{
  current->wake_deadline = new_deadline;
}
