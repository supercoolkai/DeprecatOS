#include "idt/idtController.h"
#include "fs/bootModuleInstall/bootModuleInstall.h"
#include "cpu/cpu.h"
#include "drivers/timer/timerController.h"
#include "fs/mount/mount.h"
#include "drivers/serial/serialController.h"
#include "drivers/fb/fbController.h"
#include "memory/mmap/memoryMap.h"
#include "drivers/keyboard/keyboard.h"
#include "exceptions/exceptions.h"
#include "memory/frameAlloc/frameAllocator.h"
#include "memory/bootModule/bootModule.h"
#include "memory/paging/paging.h"
#include "memory/heap/kernelHeap.h"
#include "process/scheduler/scheduler.h"
#include "gdt/tssController.h"
#include "userland/syscall/syscallController.h"
#include "userland/userland.h"
#include "drivers/disk/ata.h"
#include "fs/block/blockController.h"
#include "fs/ext2/bitmapController.h"
#include "kprintf/kprintf.h"
#include "fs/skeleton/skeleton.h"
#include "drivers/mouse/mouse.h"

#define INIT_PROCESS_NAME "/bin/init"

void mainInitScript(MBIInfo *info)
{
  // controller init 

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the serial driver...           ");
  serial_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");
  
  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the IDT...                     ");
  idt_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");
  
  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the mouse driver...            ");
  mouse_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the timer driver...            ");
  timer_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the exceptions handler...      ");
  exceptions_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Checking for PAE support...                 ");
  cpu_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the frame allocator...         ");
  frame_alloc_init(info);
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Reserving space for the boot modules...     ");
  protect_boot_modules(info);
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the paging controller...       ");
  paging_init(info);
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");
  
  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the module page reserver...    ");
  modules_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the heap...                    ");
  heap_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  fb_init(info);
  kprintf_init();

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the scheduler...               ");
  scheduler_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the ATA driver...              ");
  ata_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the block driver...            ");
  block_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the mount handler...           ");
  mount_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the skeleton creator...        ");
  skeleton_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Installing necessary modules...             ");
  install_modules(info);
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Releasing all reserved boot module spaces...");
  release_boot_modules(info);
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the GDT and TSS controller...  ");
  tss_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the syscall controller...      ");
  syscall_init();
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Initializing the userland...                ");
  kprintf(ANSI_WHITE "[ " ANSI_RESET ANSI_GREEN "OK" ANSI_RESET ANSI_WHITE " ]\n");

  kprintf(ANSI_GREEN "* " ANSI_RESET ANSI_WHITE "Welcome to " ANSI_RESET
          ANSI_CYAN "DeprecatOS (Indev 0.01)!\n" ANSI_RESET);
  
  exec(INIT_PROCESS_NAME, INIT_PROCESS_NAME, 1, sizeof(INIT_PROCESS_NAME));

  panic("KERNEL PANIC: No processes running, hard-stuck??");
}
