#include "memory/frameAlloc/frameAllocator.h"
#include "drivers/fb/fbController.h"
#include "loader/loader.h"
#include "loader/elfBoundaries/elfBoundaries.h"
#include "errors.h"
#include "memory/heap/kernelHeap.h"
#include "cpu/cpu.h"
#include "exceptions/exceptions.h"
#include "kprintf/kprintf.h"
#include "userland/userland.h"
#include "memory/paging/paging.h"
#include "process/scheduler/scheduler.h"
#include "colors/colors.h"
#include "drivers/serial/serialController.h"
#include "memory/boundaries/boundaries.h"
#include "mem/mem.h"
#include <stdint.h>
#include <stdbool.h>

static bool init_user_proc_rows(uint32_t tree_addr, struct region_row *rows)
{
  phys_addr_t stack_frame = alloc_frame();
  phys_addr_t heap_frame = alloc_frame();

  if (!stack_frame.addr){
    kprintf(ANSI_YELLOW "alloc_frame() failed in init_user_proc_rows()'s stack frame init!\n" ANSI_RESET);
    if (heap_frame.addr != 0)
      free_frame(heap_frame);
    return false;
  }

  if (!heap_frame.addr){
    kprintf(ANSI_YELLOW "alloc_frame() failed in init_user_proc_rows()'s heap frame init!\n" ANSI_RESET);
    free_frame(stack_frame);
    return false;
  }

  map_kernel_page(tree_addr, STACK_TOP - PAGE_SIZE, stack_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX);
  map_kernel_page(tree_addr, HEAP_BOTTOM, heap_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX);
  
  for (uint32_t a = STACK_TOP - PAGE_SIZE; a < STACK_TOP; a++) {
    *((uint8_t *) a) = 0;
  }
  
  for (uint32_t a = 0; a < FRAME_SIZE_BYTES; a++) {
    ((uint8_t *)HEAP_BOTTOM)[a] = 0;
  } 

  rows[STACK_ROW_POS] = (struct region_row) {STACK_BOTTOM, // stack row 
    STACK_TOP,
    PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX};
  rows[HEAP_ROW_POS] = (struct region_row) {HEAP_BOTTOM, // heap row 
    HEAP_TOP,
    PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX};

  return true;
}

uint32_t exec(const char *path, char *args, uint32_t args_count, uint32_t args_size)
{
  __asm__ volatile("cli"); 

  struct region_row rows[MAX_ROWS];
  struct elf_segment_file files[MAX_ROWS];
  uint32_t entry;
  struct ext2_inode inode;
  struct fs_info *fs;
  
  uint32_t check_ret = check_elf_safe(path, rows, files, &entry, &inode, &fs);

  if (check_ret != ELF_GENERAL_SUCCESS)
    return check_ret;
  
  uint32_t tree = get_current_tree();
  bool is_init = false;
  if (tree == kernel_tree){
    if (!make_proc_tree(&tree))
      panic("KERNEL PANIC: creating the init process failed");

    is_init = true;
  }
  else{
    uint32_t curr_pid = get_current_pid();
    screen_holder *holder = fb_get_holder();
    if (holder->pid == curr_pid) {
      fb_switch_holder(true);
      fb_schedule_holder();
    }
    else{
      fb_remove_request(curr_pid);
    }
    teardown_tree(tree);
    unmap_all_shared_regions(get_current_mappings());
    release_all_shared_regions_as_creator(get_current_pid());
  }

  write_cr3(tree);

  check_ret = load_elf(path, tree, rows, &entry);
  if (!is_init)
    kfree((void *) path);

  if (check_ret != ELF_GENERAL_SUCCESS){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    kfree(args);
    return EXEC_EPIC_FAIL;
  }

  if (!init_user_proc_rows(tree, rows)){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    kfree(args);
    return EXEC_EPIC_FAIL;
  }
  
  uint32_t curr_stack_addr = STACK_TOP;
  uint32_t insert_addr = curr_stack_addr - args_size;
  uint32_t strings_addr = insert_addr;

  if (args_size)
    memcpy((void *) strings_addr, (const void *) args, args_size);

  curr_stack_addr = insert_addr & ~3u;
  insert_addr = curr_stack_addr - (args_count * sizeof(uint32_t));

  char **argv = (char **) insert_addr;

  uint32_t byte_i = 0;
  uint32_t ptr_i = 0;
  while (ptr_i < args_count && byte_i < args_size) {
    argv[ptr_i++] = (char *) (strings_addr + byte_i);

    while (byte_i < args_size && args[byte_i] != 0)
      byte_i++;

    byte_i++;
  }

  uint32_t ptr_addr = insert_addr;
  insert_addr -= sizeof(uint32_t);

  *((uint32_t *) insert_addr) = ptr_addr;

  insert_addr -= sizeof(uint32_t);
  *((uint32_t *) insert_addr) = args_count;

  curr_stack_addr = insert_addr;

  if (!is_init)
    kfree(args);

  uint32_t esp = set_curr_proc_user(entry, curr_stack_addr, rows, tree);
  if (esp == GENERAL_ERROR){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    return EXEC_EPIC_FAIL;
  }

  enter_proc(esp);

  return GENERAL_SUCCESS;
}
