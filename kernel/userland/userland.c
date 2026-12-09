#include "memory/frameAlloc/frameAllocator.h"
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

static void map_misc_pages(uint32_t user_tree)
{
  phys_addr_t frames[MISC_PAGE_CNT];
  for (int i = 0; i < MISC_PAGE_CNT; i++) {
    phys_addr_t curr_frame = alloc_frame();

    if (!curr_frame.addr){
      kprintf(KPRINTF_YELLOW "alloc_frame() failed in a map_misc_pages()'s misc frame init!\n" KPRINTF_RESET);
      for (int j = 0; j < i; j++) {
        free_frame(frames[j]);
        frames[j].addr = 0;
      }

      return;
    }

    frames[i] = curr_frame;
  }

  for (int i = 0; i < MISC_PAGE_CNT; i++) {
    uint32_t addr = CODE_BOTTOM + 0x1000 * (i + 1);
    map_kernel_page(user_tree, addr, frames[i], PAGE_PRESENT | PAGE_RW | PAGE_USER);
  }
}

bool init_user_proc_rows(uint32_t tree_addr, struct region_row *rows)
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

void userland_init(void)
{
  phys_addr_t code_frame = alloc_frame();
  phys_addr_t stack_frame = alloc_frame();
  phys_addr_t heap_frame = alloc_frame();

  if (!code_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in userland_init()'s code frame init!\n" KPRINTF_RESET);
    if (stack_frame.addr != 0)
      free_frame(stack_frame);
    if (heap_frame.addr != 0)
      free_frame(heap_frame);

    return;
  }

  if (!stack_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in userland_init()'s stack frame init!\n" KPRINTF_RESET);
    free_frame(code_frame);
    if (heap_frame.addr != 0)
      free_frame(heap_frame);
    return;
  }

  if (!heap_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in userland_init()'s heap frame init!\n" KPRINTF_RESET);
    free_frame(code_frame);
    free_frame(stack_frame);
    return;
  }
  
  uint32_t tree_addr;
  if (!make_proc_tree(&tree_addr)) 
    panic("KERNEL PANIC: Init (or whatever the first process is) was unable to be created");
  
  write_cr3(tree_addr);

  map_kernel_page(tree_addr, CODE_BOTTOM, code_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER);
  map_misc_pages(tree_addr);
  map_kernel_page(tree_addr, STACK_TOP - PAGE_SIZE, stack_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX);
  map_kernel_page(tree_addr, HEAP_BOTTOM, heap_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX);
  
  for (uint32_t a = 0; a < FRAME_SIZE_BYTES; a++) {
    ((uint8_t *)HEAP_BOTTOM)[a] = 0;
  } 

  extern char user_prog_start[];
  extern char user_prog_end[];

  uint32_t user_prog_bytes = user_prog_end - user_prog_start;

  char* destination = (char *) CODE_BOTTOM;

  for (uint32_t i = 0; i < user_prog_bytes; i++){
    destination[i] = user_prog_start[i];
  }

  kprintf(KPRINTF_WHITE "[ " KPRINTF_RESET KPRINTF_GREEN "OK" KPRINTF_RESET KPRINTF_WHITE " ]\n");

  kprintf(KPRINTF_GREEN "* " KPRINTF_RESET KPRINTF_WHITE "Welcome to " KPRINTF_RESET 
          KPRINTF_CYAN "DeprecatOS (Indev 0.01)!\n" KPRINTF_RESET);

  struct region_row rows[MAX_ROWS];

  // zero all rows that not used yet
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    rows[i] = (struct region_row) {0, 0, 0};
  }

  rows[STACK_ROW_POS] = (struct region_row) {STACK_BOTTOM, // stack row 
    STACK_TOP,
    PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX};
  rows[HEAP_ROW_POS] = (struct region_row) {HEAP_BOTTOM, // heap row 
    HEAP_TOP,
    PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_GROWABLE | PAGE_NX};
  rows[MISC_ROW_POS] = (struct region_row) {CODE_BOTTOM, // image row
    CODE_TOP,
    PAGE_PRESENT | PAGE_RW | PAGE_USER};

  create_user_process(CODE_BOTTOM, STACK_TOP, rows, tree_addr);

  write_cr3(kernel_tree);
}
