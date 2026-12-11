#include "memory/frameAlloc/frameAllocator.h"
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
#include <stdint.h>
#include <stdbool.h>

static bool init_user_proc_rows(uint32_t tree_addr, struct region_row *rows)
{
  phys_addr_t stack_frame = alloc_frame();
  phys_addr_t heap_frame = alloc_frame();

  if (!stack_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in init_user_proc_rows()'s stack frame init!\n" KPRINTF_RESET);
    if (heap_frame.addr != 0)
      free_frame(heap_frame);
    return false;
  }

  if (!heap_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in init_user_proc_rows()'s heap frame init!\n" KPRINTF_RESET);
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

uint32_t exec(const char *path)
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
    teardown_tree(tree);
  }

  write_cr3(tree);

  check_ret = load_elf(path, tree, rows, &entry);
  if (!is_init)
    kfree((void *) path);

  if (check_ret != ELF_GENERAL_SUCCESS){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    return EXEC_EPIC_FAIL;
  }

  if (!init_user_proc_rows(tree, rows)){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    return EXEC_EPIC_FAIL;
  }
  
  uint32_t esp = set_curr_proc_user(entry, STACK_TOP, rows, tree);
  if (esp == GENERAL_ERROR){
    if (is_init)
      panic("KERNEL PANIC: creating the init process failed");
    return EXEC_EPIC_FAIL;
  }

  enter_proc(esp);

  return GENERAL_SUCCESS;
}
