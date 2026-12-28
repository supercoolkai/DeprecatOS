#include "exceptions/exceptions.h"
#include "memory/share/share.h"
#include "kprintf/kprintf.h"
#include <stdint.h>
#include "colors/colors.h"
#include "drivers/fb/fbController.h"
#include "idt/idtController.h"
#include "hex/hexPrinter.h"
#include "memory/paging/paging.h"
#include "process/scheduler/scheduler.h"
#include "memory/boundaries/boundaries.h"
#include "memory/frameAlloc/frameAllocator.h"

static const char *exc_names[32] = 
{
  "Divide Error",
  "Debug",
  "NMI",
  "Breakpoint",
  "Overflow",
  "BOUND Range Exceeded",
  "Invalid Opcode",
  "Device Not Available",
  "Double Fault",
  "Coprocessor Segment Overrun",
  "Invalid TSS",
  "Segment Not Present",
  "Stack-Segment Fault",
  "General Protection",
  "Page Fault",
  "Reserved",
  "x87 FP Exception",
  "Alignment Check",
  "Machine Check",
  "SIMD FP Exception",
  "Virtualization Exception",
  "Control Protection",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
  "Reserved",
};

extern void exc0(void);
extern void exc1(void);
extern void exc2(void);
extern void exc3(void);
extern void exc4(void);
extern void exc5(void);
extern void exc6(void);
extern void exc7(void);
extern void exc8(void);
extern void exc9(void);
extern void exc10 (void);
extern void exc11(void);
extern void exc12(void);
extern void exc13(void);
extern void exc14(void);
extern void exc15(void);
extern void exc16(void);
extern void exc17(void);
extern void exc18(void);
extern void exc19(void);
extern void exc20(void);
extern void exc21(void);
extern void exc22(void);
extern void exc23(void);
extern void exc24(void);
extern void exc25(void);
extern void exc26(void);
extern void exc27(void);
extern void exc28(void);
extern void exc29(void);
extern void exc30(void);
extern void exc31(void);

void exceptions_init(void)
{
  idt_set_gate(0, exc0);
  idt_set_gate(1, exc1);
  idt_set_gate(2, exc2);
  idt_set_gate(3, exc3);
  idt_set_gate(4, exc4);
  idt_set_gate(5, exc5);
  idt_set_gate(6, exc6);
  idt_set_gate(7, exc7);
  idt_set_gate(8, exc8);
  idt_set_gate(9, exc9);
  idt_set_gate(10, exc10);
  idt_set_gate(11, exc11);
  idt_set_gate(12, exc12);
  idt_set_gate(13, exc13);
  idt_set_gate(14, exc14);
  idt_set_gate(15, exc15);
  idt_set_gate(16, exc16);
  idt_set_gate(17, exc17);
  idt_set_gate(18, exc18);
  idt_set_gate(19, exc19);
  idt_set_gate(20, exc20);
  idt_set_gate(21, exc21);
  idt_set_gate(22, exc22);
  idt_set_gate(23, exc23);
  idt_set_gate(24, exc24);
  idt_set_gate(25, exc25);
  idt_set_gate(26, exc26);
  idt_set_gate(27, exc27);
  idt_set_gate(28, exc28);
  idt_set_gate(29, exc29);
  idt_set_gate(30, exc30);
  idt_set_gate(31, exc31);
}

void panic(char *msg) {
  fb_set_graphics_mode(false);
  
  kprintf(ANSI_RED);
  kprintf_len("\n", 1);
  kprintf((const char *) msg);
  kprintf(ANSI_RESET);

  for (;;) __asm__ volatile ("hlt");
}

uint32_t exception_handler(uint32_t esp)
{

  uint32_t *frame = (uint32_t *)esp;
  uint32_t cr2 = read_cr2();
  uint32_t vector = frame[FRAME_VECTOR_INDEX_EXCEPTION];
  uint32_t error_code = frame[FRAME_ERROR_CODE_INDEX_EXCEPTION];

  if(!(vector == PAGE_FAULT_VECTOR && cr2 >= KERNEL_END) && !(frame[FRAME_CS_INDEX_EXCEPTION] & 3)) {
    fb_set_graphics_mode(false);
    
    kprintf(ANSI_RED);
    kprintf(exc_names[vector]);
    kprintf(ANSI_RESET);

    kprintf(ANSI_RED ", ERROR CODE: " ANSI_RESET);

    print_hex(error_code, RED);
    kprintf(ANSI_RED "\n" ANSI_RESET);

    if (vector == PAGE_FAULT_VECTOR) {
      kprintf(ANSI_RED "CR2 (kernel-GB): " ANSI_RESET);

      print_hex(cr2, RED);

      kprintf(ANSI_RED "\n" ANSI_RESET);

      kprintf(ANSI_RED "EIP: " ANSI_RESET);
      print_hex(frame[FRAME_CS_INDEX_EXCEPTION - 1], RED);
    }

    for (;;) __asm__ volatile ("hlt");

  }

  else if(!(vector == PAGE_FAULT_VECTOR && cr2 < KERNEL_END) || (frame[FRAME_CS_INDEX_EXCEPTION] & 3)) {
    if (vector == PAGE_FAULT_VECTOR) {
      uint32_t fault_addr = read_cr2();

      struct region_row *rows = get_current_rows();
      uint32_t row_n = MAX_ROWS;
      for (uint32_t r = 0; r < MAX_ROWS; r++) {
        if (rows[r].addr_lo <= fault_addr && rows[r].addr_hi > fault_addr) {
          row_n = r;
          break;
        }
      }

      if (row_n < MAX_ROWS){
        if (rows[row_n].flags & PAGE_GROWABLE && !(error_code & PAGE_PRESENT)){
          if (get_curr_grown_pages() > (mem_frames / PROCESS_GROWTH_DENOM)){
            kprintf(ANSI_YELLOW "(ATTEMPTED TO GROW BUT TOO LARGE)\nIN ROW " ANSI_RESET);
            print_hex(row_n, YELLOW);
            kprintf(ANSI_YELLOW ", " ANSI_RESET);
          }
          else{
            phys_addr_t phys = alloc_frame();
            if (!phys.addr){ // if this happens probably got a bigger fish to fry
              kprintf(ANSI_YELLOW "IN ROW " ANSI_RESET);
              print_hex(row_n, YELLOW);
              kprintf(ANSI_YELLOW ", " ANSI_RESET);
            }
            else{ 
              inc_curr_grown_pages();
              uint32_t curr_tree = get_current_tree();
              uint32_t virt = fault_addr - (fault_addr % PAGE_SIZE);
              map_kernel_page(curr_tree, virt, phys, rows[row_n].flags);
              
              for (uint32_t a = 0; a < FRAME_SIZE_BYTES; a++) {
                ((uint8_t *)virt)[a] = 0;
              }

              return esp;
            }
          }
        }
        else{
          kprintf(ANSI_YELLOW "IN ROW " ANSI_RESET);
          print_hex(row_n, YELLOW);
          kprintf(ANSI_YELLOW ", ");
        }
      }
      else if (!(error_code & PAGE_PRESENT) && handle_shared_mapping_fault(get_current_mappings(), get_current_tree(), fault_addr)){
        return esp;
      }
    }
    
    kprintf(ANSI_YELLOW);
    kprintf(exc_names[vector]);
    kprintf(ANSI_RESET);
  
    kprintf(ANSI_YELLOW "\nERROR CODE: " ANSI_RESET);

    print_hex(error_code, YELLOW);

    kprintf(ANSI_YELLOW "\nPROCESS KILLED\n" ANSI_RESET);


  }
  return kill_current();
}




