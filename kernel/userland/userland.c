#include "memory/frameAlloc/frameAllocator.h"
#include "kprintf/kprintf.h"
#include "userland/userland.h"
#include "memory/paging/paging.h"
#include "process/scheduler/scheduler.h"
#include "colors/colors.h"
#include "drivers/serial/serialController.h"
#include "memory/boundaries/boundaries.h"
#include <stdint.h>

static phys_addr_t frames[MISC_PAGE_CNT];

static void map_misc_pages(void)
{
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
    uint32_t addr = CODE_ADDR + 0x1000 * (i + 1);
    map_kernel_page(kernel_tree, addr, frames[i], PAGE_PRESENT | PAGE_RW | PAGE_USER);
  }
}

void userland_init(void)
{
  phys_addr_t code_frame = alloc_frame();
  phys_addr_t stack_frame = alloc_frame();

  if (!code_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in userland_init()'s code frame init!\n" KPRINTF_RESET);
    if (stack_frame.addr != 0)
      free_frame(stack_frame);

    return;
  }

  if (!stack_frame.addr){
    kprintf(KPRINTF_YELLOW "alloc_frame() failed in userland_init()'s stack frame init!\n" KPRINTF_RESET);
    free_frame(code_frame);
    return;
  }

  map_kernel_page(kernel_tree, CODE_ADDR, code_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER);
  map_misc_pages();
  map_kernel_page(kernel_tree, STACK_ADDR, stack_frame, PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_NX);
  
  

  extern char user_prog_start[];
  extern char user_prog_end[];

  uint32_t user_prog_bytes = user_prog_end - user_prog_start;

  char* destination = (char *) CODE_ADDR;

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

  rows[0] = (struct region_row) {CODE_ADDR, // image row
    STACK_ADDR,
    PAGE_PRESENT | PAGE_RW | PAGE_USER};
  rows[1] = (struct region_row) {STACK_ADDR, // stack row
    STACK_ADDR + 0x1000,
    PAGE_PRESENT | PAGE_RW | PAGE_USER | PAGE_NX};

  create_user_process(CODE_ADDR, STACK_ADDR + 0x1000, rows);
}

void userland_teardown(void)
{
  phys_addr_t code_phys = unmap_kernel_page(kernel_tree, CODE_ADDR);
  phys_addr_t stack_phys = unmap_kernel_page(kernel_tree, STACK_ADDR);

  if (code_phys.addr != 0)
    free_frame(code_phys);

  if (stack_phys.addr != 0)
    free_frame(stack_phys);

  for (int j = 0; j < MISC_PAGE_CNT; j++) {
    if (frames[j].addr == 0)
      continue;
    uint32_t addr = CODE_ADDR + 0x1000 * (j + 1);
    unmap_kernel_page(kernel_tree, addr);

    free_frame(frames[j]);
  }
}
