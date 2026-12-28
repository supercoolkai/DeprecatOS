#ifndef SCHEDULER_H
#define SCHEDULER_H
#define STACK_SIZE 16384

#ifndef __ASSEMBLER__
#include <stdint.h>
#include "memory/boundaries/boundaries.h"
#include "process/queue/processQueue.h"
#endif

#define KERNEL_FRAME_SIZE 52
#define USER_FRAME_SIZE 60

#define FRAME_EIP_INDEX 10
#define FRAME_CS_INDEX 11
#define FRAME_EFLAGS_INDEX 12
#define FRAME_USER_ESP_INDEX 13
#define FRAME_SS_INDEX 14

#define INTERRUPT_AND_RESERVED_EFLAGS 0x202

#define PROCESS_GROWTH_DENOM 4

#define INIT_PROC_PID 1

#define FOREVER_SLEEP_TICK (uint64_t) -1

extern Process *proc_head;
extern uint32_t selwait;

typedef struct proc_death_record { 
  uint32_t pid;
  uint32_t parent_pid;

  struct proc_death_record *next;
} proc_death_record;


#ifndef __ASSEMBLER__
uint32_t schedule(uint32_t esp);
void scheduler_init(void);
void create_process(void (*entry)(void));
void create_user_process(uint32_t entry, uint32_t user_stack_top, struct region_row *rows, uint32_t tree_addr);
uint32_t kill_current(void);
struct region_row *get_current_rows(void);
uint32_t get_current_tree(void);
uint32_t get_curr_grown_pages(void);
void inc_curr_grown_pages(void);
uint32_t get_current_pid(void);
bool find_process(uint32_t pid, Process **p_out);
uint32_t set_curr_proc_user(uint32_t entry, uint32_t user_stack_top, struct region_row *rows, uint32_t tree_addr);
bool find_pid(uint32_t pid);
bool find_death_record(uint32_t pid, proc_death_record **record_out);
bool find_pid_death(uint32_t pid);
void enter_proc(uint32_t frame_addr);
uint32_t fork(uint32_t *frame);
uint32_t wait(uint32_t pid, uint32_t *frame);
bool wake(uint32_t addr);
bool selwake(void);
uint32_t sleep(uint32_t addr, uint32_t *frame);
bool get_current_unmap_debt(void);
void set_current_unmap_debt(bool new_status);
bool set_process_unmap_debt(uint32_t pid, bool new_status);
proc_fd *get_current_fds(void);
sharedMapping *get_current_mappings(void);
uint32_t get_current_bytes_transferred(void);
void set_current_bytes_transferred(uint32_t new_val);
void enforce_proc_wake_deadline(void);
void set_current_wake_deadline(uint64_t new_deadline);

#endif

#endif
