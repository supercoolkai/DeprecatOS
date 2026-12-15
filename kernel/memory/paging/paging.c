#include "memory/paging/paging.h"
#include "mem/mem.h"
#include "memory/boundaries/boundaries.h"
#include <stdint.h>
#include "memory/frameAlloc/frameAllocator.h"
#include "memory/mmap/memoryMap.h"
#include "kprintf/kprintf.h"
#include "hex/hexPrinter.h"
#include "colors/colors.h"
#include "memory/heap/kernelHeap.h"
#include "exceptions/exceptions.h"
#include "cpu/cpu.h"
#include "memory/bootModule/bootModule.h"
#include <stdbool.h>

struct page_descriptor_entry {
  uint32_t virt;
  phys_addr_t phys;
  uint32_t flags;
};

static uint32_t ram_top;
static bool window_usable = false;

uint32_t kernel_tree;

static void track_ram_top(uint64_t base, uint64_t len, uint32_t type)
{
  if (type != 1) return;
  uint64_t top = base + len;
  if (top < base) top = 0xFFFFFFFF;
  if (top > HEAP_START) top = HEAP_START;
  if (top > ram_top || ram_top > HEAP_START){
    ram_top = top;
  }
}

static void map_page(uint32_t *dir, uint32_t virt, phys_addr_t phys, uint32_t flags)
{
  uint32_t di = virt >> 22;

  if(!(dir[di] & PAGE_PRESENT)) {
    phys_addr_t table_frame = alloc_frame();

    if ((!window_usable && table_frame.addr >= HEAP_START) || table_frame.addr == 0) {
      if (table_frame.addr != 0) free_frame(table_frame);
      kprintf(KPRINTF_RED "map_page: FAILED TO MAP PAGE, MEMORY OUT OF RANGE, TABLE ADDR  = " KPRINTF_RESET);
      print_hex((uint32_t)(table_frame.addr >> 32), RED);
      print_hex((uint32_t)table_frame.addr, RED);
      kprintf(KPRINTF_RED "\n" KPRINTF_RESET);
      return;
    }
    uint32_t table_addr;
    uint32_t *table;

    if (!window_usable){
      table_addr = (uint32_t)table_frame.addr;
      table = (uint32_t *)table_addr;
    }
    else{
      table_addr = WINDOW_BASE + ((virt >> 22) * 0x1000);
      table = (uint32_t *)table_addr;
    }

    dir[di] = ((uint32_t) table_frame.addr) | PAGE_PRESENT | PAGE_RW;
    
    for(int i = 0; i < 1024; i++){
      table[i] = 0;
    }
  }

  if ((!window_usable && (dir[di] & ~0xFFFu) >= HEAP_START) || (dir[di] & ~0xFFFu) == 0) {
    kprintf(KPRINTF_RED "map_page: FAILED TO MAP PAGE, MEMORY OUT OF RANGE, TABLE ADDR: " KPRINTF_RESET); 
    print_hex((dir[di] & ~0xFFFu), RED);
    kprintf(KPRINTF_RED "\n" KPRINTF_RESET);
    return;
  }
  
  if (flags & PAGE_USER){
    dir[di] |= PAGE_USER;
  }
  
  uint32_t *table;
  if (!window_usable)
    table = (uint32_t *)(dir[di] & ~0xFFFu);
  else
    table = (uint32_t *)(WINDOW_BASE + ((virt >> 22) * 0x1000));

  table[(virt >> 12) & 0x3FF] = (uint32_t)phys.addr | flags;
}

static void map_pae_page(uint64_t *pdpt, uint32_t virt, phys_addr_t phys, uint32_t flags)
{
  uint8_t pdpt_entry = virt >> PDPT_ENTRY_OFFSET;
  if (!(pdpt[pdpt_entry] & PAGE_PRESENT)) {
    phys_addr_t table_frame = alloc_frame();

    if (table_frame.addr >= HEAP_START || table_frame.addr == 0) {
      if (table_frame.addr != 0) free_frame(table_frame);
      kprintf(KPRINTF_RED "map_pae_page: FAILED TO MAP PDPT ENTRY, MEMORY OUT OF RANGE, TABLE ADDR  = " KPRINTF_RESET);
      print_hex((uint32_t)(table_frame.addr >> 32), RED);
      print_hex((uint32_t)table_frame.addr, RED);
      kprintf(KPRINTF_RED "\n" KPRINTF_RESET);
      return;
    }

    uint32_t table_addr = (uint32_t) table_frame.addr;
    uint64_t *table = (uint64_t *)table_addr;

    for(int i = 0; i < 512; i++){
      table[i] = 0;
    }

    pdpt[pdpt_entry] = table_frame.addr | PAGE_PRESENT;
  }
  
  uint64_t *dir = (uint64_t *)((uint32_t)(pdpt[pdpt_entry] & PAE_ENTRY_ADDR_MASK));

  uint64_t di = (virt >> 21) & 0x1FF;

  if(!(dir[di] & PAGE_PRESENT)) {
    phys_addr_t table_frame = alloc_frame();

    if ((!window_usable && table_frame.addr >= HEAP_START) || table_frame.addr == 0) {
      if (table_frame.addr != 0) free_frame(table_frame);
      kprintf(KPRINTF_RED "map_pae_page: FAILED TO MAP PAGE, MEMORY OUT OF RANGE, TABLE ADDR  = " KPRINTF_RESET);
      print_hex((uint32_t)(table_frame.addr >> 32), RED);
      print_hex((uint32_t)table_frame.addr, RED);
      kprintf(KPRINTF_RED "\n" KPRINTF_RESET);
      return;
    }
    
    uint32_t table_addr;
    uint64_t *table;
    if (!window_usable){
      table_addr = (uint32_t) table_frame.addr;
      table = (uint64_t *)table_addr;
    }
    else{
      table_addr = (PAE_WINDOW_BASE + ((virt >> 21) * 0x1000));
      table = (uint64_t *) table_addr;
    }

    dir[di] = table_frame.addr | PAGE_PRESENT | PAGE_RW;

    for(int i = 0; i < 512; i++){
      table[i] = 0;
    }
  }

  if ((!window_usable && (dir[di] & PAE_ENTRY_ADDR_MASK) >= HEAP_START) || (dir[di] & PAE_ENTRY_ADDR_MASK) == 0) {
    kprintf(KPRINTF_RED "map_pae_page: FAILED TO MAP PAGE, MEMORY OUT OF RANGE, TABLE ADDR: " KPRINTF_RESET); 
    print_hex((uint32_t)(dir[di] >> 32), RED);
    print_hex((uint32_t)dir[di] & ~0xFFFu, RED);
    kprintf(KPRINTF_RED "\n" KPRINTF_RESET);
    return;
  }
  
  if (flags & PAGE_USER){
    dir[di] |= PAGE_USER;
  }
  uint64_t *table;
  
  if (!window_usable)
    table = (uint64_t *)((uint32_t)(dir[di] & PAE_ENTRY_ADDR_MASK));
  else
    table = (uint64_t *)((PAE_WINDOW_BASE + ((virt >> 21) * 0x1000)));
  
  uint64_t to_or = (uint64_t) flags;
  if (nx_on && (flags & PAGE_NX))
    to_or |= ENTRY_NX;

  table[(virt >> 12) & 0x1FF] = phys.addr | to_or;
}

void map_kernel_page(uint32_t tree_addr, uint32_t virt, phys_addr_t phys, uint32_t flags)
{
  if (pae_on){
    map_pae_page((uint64_t *) tree_addr, virt, phys, flags);
    return;
  }

  map_page((uint32_t *) tree_addr, virt, phys, flags);
}

static phys_addr_t unmap_page(uint32_t *dir, uint32_t virt)
{
  uint32_t di = virt >> 22;

  if(!(dir[di] & PAGE_PRESENT))
    return (phys_addr_t){0};

  uint32_t *table;
  if (!window_usable)
    table = (uint32_t *)(dir[di] & ~0xFFFu);
  else
    table = (uint32_t *)(WINDOW_BASE + ((virt >> 22) * 0x1000));
  
  uint32_t ti = (virt >> 12) & 0x3FF;

  if(!(table[ti] & PAGE_PRESENT))
    return (phys_addr_t){0};

  uint32_t phys = table[ti] & ~0xFFFu;
  table[ti] = 0;

  __asm__ volatile ("invlpg (%0)" :: "r"(virt) : "memory");

  return (phys_addr_t){phys};
}

static phys_addr_t unmap_pae_page(uint64_t *pdpt, uint32_t virt)
{
  uint8_t pdpt_entry = virt >> PDPT_ENTRY_OFFSET;
  if (!(pdpt[pdpt_entry] & PAGE_PRESENT))
    return (phys_addr_t){0};

  uint64_t *dir = (uint64_t *)((uint32_t)(pdpt[pdpt_entry] & PAE_ENTRY_ADDR_MASK));
  uint64_t di = (virt >> 21) & 0x1FF;

  if(!(dir[di] & PAGE_PRESENT))
    return (phys_addr_t){0};

  uint64_t *table;
  
  if (!window_usable)
    table = (uint64_t *)((uint32_t)(dir[di] & PAE_ENTRY_ADDR_MASK));
  else
    table = (uint64_t *)((PAE_WINDOW_BASE + ((virt >> 21) * 0x1000)));

  uint64_t ti = (virt >> 12) & 0x1FF;

  if(!(table[ti] & PAGE_PRESENT))
    return (phys_addr_t){0};

  phys_addr_t phys = {table[ti] & PAE_ENTRY_ADDR_MASK};
  table[ti] = 0;

  __asm__ volatile ("invlpg (%0)" :: "r"(virt) : "memory");

  return phys;
}

phys_addr_t unmap_kernel_page(uint32_t tree_addr, uint32_t virt)
{
  if (pae_on)
    return unmap_pae_page((uint64_t *) tree_addr, virt);
  return unmap_page((uint32_t *) tree_addr, virt);
}

void teardown_tree(uint32_t tree_addr)
{
  if (pae_on){
    uint64_t *pdpt = (uint64_t *)tree_addr;

    for (uint32_t i = 0; i < PDPT_SIZE / sizeof(uint64_t); i++) {
      if (i == PAE_SHARED_DIR)
        continue;

      uint64_t *dir = (uint64_t *)(uint32_t)(pdpt[i] & PAE_ENTRY_ADDR_MASK);

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint64_t); j++){
        if (!(dir[j] & PAGE_PRESENT))
          continue;
        if (i == PAE_WINDOW_DIR && j >= PDPT_SELF_POINT_BASE && j < PDPT_SELF_POINT_BASE + PDPT_SELF_POINT_AMT)
          continue;

        uint64_t *window = (uint64_t *) (PAE_WINDOW_BASE + 
          (i * (PAGE_SIZE / sizeof(uint64_t)) + j) * 
          PAGE_SIZE);

        for (uint32_t k = 0; k < PAGE_SIZE / sizeof(uint64_t); k++) {
          if (!(window[k] & PAGE_PRESENT) || (window[k] & PAGE_BORROWED))
            continue;
          free_frame((phys_addr_t){window[k] & PAE_ENTRY_ADDR_MASK});
        }

        free_frame((phys_addr_t){dir[j] & PAE_ENTRY_ADDR_MASK});
        dir[j] = 0;
      }
    }
  }
  else{
    uint32_t *dir = (uint32_t *) tree_addr;
    for (uint32_t i = KERNEL_DIR_SELF_POINT + 1; i < PAGE_SIZE / sizeof(uint32_t); i++) {
      if (!(dir[i] & PAGE_PRESENT))
        continue;
  
      uint32_t *window = (uint32_t *)(WINDOW_BASE + (i * PAGE_SIZE));

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint32_t); j++) {
        if (!(window[j] & PAGE_PRESENT) || (window[j] & PAGE_BORROWED))
          continue;
        free_frame((phys_addr_t){(uint64_t)(window[j] & (~0xFFFu))});
      }

      free_frame((phys_addr_t){dir[i] & (~0xFFFu)});
      dir[i] = 0;
    }
  }
}

void teardown_root(uint32_t tree_addr)
{
  if (pae_on) {
    uint64_t *pdpt = (uint64_t *)tree_addr;
    for (uint32_t i = 0; i < PDPT_SIZE / sizeof(uint64_t); i++) {
      if (i == PAE_SHARED_DIR)
        continue;
      free_frame((phys_addr_t){pdpt[i] & PAE_ENTRY_ADDR_MASK});
    }
    free_frame((phys_addr_t){(uint64_t)tree_addr});
  }
  else{
    free_frame((phys_addr_t){(uint64_t)tree_addr});
  }
}

bool make_proc_tree(uint32_t *tree_out)
{
  if(pae_on) {
    phys_addr_t frame_addr = alloc_frame();
    if (!frame_addr.addr || frame_addr.addr >= HEAP_START){
      if (frame_addr.addr)
        free_frame(frame_addr);
      return false;
    }
    uint64_t *pdpt = (uint64_t*)(uint32_t)frame_addr.addr;

    pdpt[PAE_SHARED_DIR] = ((uint64_t *) kernel_tree)[PAE_SHARED_DIR];
    
    for (uint32_t i = PAE_SHARED_DIR + 1; i < PDPT_SIZE / sizeof(uint64_t); i++) {
      frame_addr = alloc_frame();
      if (!frame_addr.addr || frame_addr.addr >= HEAP_START){
        if (frame_addr.addr)
          free_frame(frame_addr);
        for (uint32_t j = PAE_SHARED_DIR + 1; j < i; j++)
          free_frame((phys_addr_t){pdpt[j] & PAE_ENTRY_ADDR_MASK});
        free_frame((phys_addr_t){(uint32_t) pdpt});
        return false;
      }

      pdpt[i] = frame_addr.addr;

      for (uint32_t a = pdpt[i]; a < pdpt[i] + FRAME_SIZE_BYTES; a+=sizeof(uint32_t)) {
        *(uint32_t *)a = 0;
      }

      pdpt[i] |= PAGE_PRESENT;
    }

    uint64_t *window_dir = (uint64_t *)((uint32_t)(pdpt[PAE_WINDOW_DIR] & PAE_ENTRY_ADDR_MASK));
    for (int i = PDPT_SELF_POINT_BASE; i < PDPT_SELF_POINT_BASE + PDPT_SELF_POINT_AMT; i++) {
      uint64_t *dir = (uint64_t *)((uint32_t) pdpt[i - PDPT_SELF_POINT_BASE]);

      window_dir[i] = (uint64_t)((uint32_t) dir) | PAGE_PRESENT | PAGE_RW;
    }

    *tree_out = (uint32_t) pdpt;
  }
  else{
    phys_addr_t frame_addr = alloc_frame();
    if (!frame_addr.addr || frame_addr.addr >= HEAP_START){
      if (frame_addr.addr)
        free_frame(frame_addr);
      return false;
    }
    uint32_t *dir = (uint32_t*)(uint32_t)frame_addr.addr;

    for(int i = 0; i < 1024; i++){
      dir[i] = 0;
    }

    for (uint32_t i = 0; i < KERNEL_DIR_SELF_POINT; i++){
      dir[i] = ((uint32_t *)kernel_tree)[i];
    }

    dir[KERNEL_DIR_SELF_POINT] = (uint32_t)(((uint32_t) dir) | PAGE_PRESENT | PAGE_RW);
    
    *tree_out = (uint32_t) dir;
  }

  return true;
}

bool change_page_flags(uint32_t tree_addr, uint32_t virt, uint32_t flags)
{
  if (pae_on){
    uint64_t *pdpt = (uint64_t *)tree_addr;

    uint8_t pdpt_entry = virt >> PDPT_ENTRY_OFFSET;
    if (!(pdpt[pdpt_entry] & PAGE_PRESENT))
      return false;

    uint64_t *dir = (uint64_t *)((uint32_t)(pdpt[pdpt_entry] & PAE_ENTRY_ADDR_MASK));
    uint64_t di = (virt >> 21) & 0x1FF;

    if(!(dir[di] & PAGE_PRESENT))
      return false;

    uint64_t *table;
    
    if (!window_usable)
      table = (uint64_t *)((uint32_t)(dir[di] & PAE_ENTRY_ADDR_MASK));
    else
      table = (uint64_t *)((PAE_WINDOW_BASE + ((virt >> 21) * 0x1000)));

    uint64_t ti = (virt >> 12) & 0x1FF;

    if(!(table[ti] & PAGE_PRESENT))
      return false;

    phys_addr_t phys = {table[ti] & PAE_ENTRY_ADDR_MASK};

    uint64_t to_or = flags;
    if (nx_on && flags & PAGE_NX)
      to_or |= ENTRY_NX;

    table[ti] = phys.addr | to_or;

    __asm__ volatile ("invlpg (%0)" :: "r"(virt) : "memory");
  }
  else{
    uint32_t *dir = (uint32_t *)tree_addr;
    uint32_t di = virt >> 22;

    if(!(dir[di] & PAGE_PRESENT))
      return false;

    uint32_t *table;
    if (!window_usable)
      table = (uint32_t *)(dir[di] & ~0xFFFu);
    else
      table = (uint32_t *)(WINDOW_BASE + ((virt >> 22) * 0x1000));
    
    uint32_t ti = (virt >> 12) & 0x3FF;

    if(!(table[ti] & PAGE_PRESENT))
      return false;

    uint32_t phys = table[ti] & ~0xFFFu;

    table[ti] = phys | flags;

    __asm__ volatile ("invlpg (%0)" :: "r"(virt) : "memory");
  }
  return true;
}

uint32_t get_tree_size(uint32_t tree_addr)
{
  uint32_t frames = 1;
  if (pae_on) {
    uint64_t *pdpt = (uint64_t *) tree_addr;

    for (uint32_t i = 0; i < PDPT_SIZE / sizeof(uint64_t); i++) {
      if (i == PAE_SHARED_DIR)
        continue;

      frames++;

      uint64_t *dir = (uint64_t *)(uint32_t)(pdpt[i] & PAE_ENTRY_ADDR_MASK);

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint64_t); j++){
        if (!(dir[j] & PAGE_PRESENT))
          continue;
        if (i == PAE_WINDOW_DIR && j >= PDPT_SELF_POINT_BASE && j < PDPT_SELF_POINT_BASE + PDPT_SELF_POINT_AMT)
          continue;

        uint64_t *window = (uint64_t *) (PAE_WINDOW_BASE + 
          (i * (PAGE_SIZE / sizeof(uint64_t)) + j) * 
          PAGE_SIZE);

        for (uint32_t k = 0; k < PAGE_SIZE / sizeof(uint64_t); k++) {
          if (!(window[k] & PAGE_PRESENT) || (window[k] & PAGE_BORROWED))
            continue;
          frames++;
        }
        
        frames++;
      }
    }
  }
  else{
    uint32_t *dir = (uint32_t *) tree_addr;
    for (uint32_t i = KERNEL_DIR_SELF_POINT +1; i < PAGE_SIZE / sizeof(uint32_t); i++) {
      if (!(dir[i] & PAGE_PRESENT))
        continue;
  
      uint32_t *window = (uint32_t *)(WINDOW_BASE + (i * PAGE_SIZE));

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint32_t); j++) {
        if (!(window[j] & PAGE_PRESENT) || (window[j] & PAGE_BORROWED))
          continue;
        frames++;
      }
      
      frames++;
    }
  }

  return frames;
}

bool copy_tree(uint32_t tree_addr, uint32_t *tree_out)
{
  uint32_t tree_pages_amt = get_tree_size(tree_addr);
  struct page_descriptor_entry *entry_list = (struct page_descriptor_entry *) kmalloc(tree_pages_amt * sizeof(struct page_descriptor_entry));
  if (!entry_list)
    return false;
  if (tree_pages_amt > free_frames){
    kfree(entry_list);
    return false;
  }

  uint32_t list_idx = 0;
  
  uint32_t new_tree_addr;
  if (!make_proc_tree(&new_tree_addr)){
    kfree(entry_list);
    return false;
  }

  if (pae_on){
    uint64_t *pdpt = (uint64_t *)tree_addr;

    for (uint32_t i = 0; i < PDPT_SIZE / sizeof(uint64_t); i++) {
      if (i == PAE_SHARED_DIR)
        continue;

      uint64_t *dir = (uint64_t *)(uint32_t)(pdpt[i] & PAE_ENTRY_ADDR_MASK);

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint64_t); j++){
        if (!(dir[j] & PAGE_PRESENT))
          continue;
        if (i == PAE_WINDOW_DIR && j >= PDPT_SELF_POINT_BASE && j < PDPT_SELF_POINT_BASE + PDPT_SELF_POINT_AMT)
          continue;

        uint64_t *window = (uint64_t *) (PAE_WINDOW_BASE + 
          (i * (PAGE_SIZE / sizeof(uint64_t)) + j) * 
          PAGE_SIZE);

        for (uint32_t k = 0; k < PAGE_SIZE / sizeof(uint64_t); k++) {
          if (!(window[k] & PAGE_PRESENT) || (window[k] & PAGE_BORROWED))
            continue;
          
          phys_addr_t phys = alloc_frame();
          if (!phys.addr)
            panic("KERNEL PANIC: copy_tree() failed mid-copy, tons of stuff leaked so panic for safety");
          
          uint32_t temp_virt = map_module_scratch_page(phys);
          uint32_t virt = (i << PDPT_ENTRY_OFFSET) | (j << 21) | (k << 12);
          uint32_t flags = ((uint32_t) window[k] & 0xFFF);
          
          memcpy((void *) temp_virt, (void *) virt, PAGE_SIZE);

          entry_list[list_idx++] = (struct page_descriptor_entry)
              {virt, phys, flags};

          unmap_module_scratch_page();
        }
      }
    }
  }
  else{
    uint32_t *dir = (uint32_t *) tree_addr;
    for (uint32_t i = KERNEL_DIR_SELF_POINT + 1; i < PAGE_SIZE / sizeof(uint32_t); i++) {
      if (!(dir[i] & PAGE_PRESENT))
        continue;
  
      uint32_t *window = (uint32_t *)(WINDOW_BASE + (i * PAGE_SIZE));

      for (uint32_t j = 0; j < PAGE_SIZE / sizeof(uint32_t); j++) {
        if (!(window[j] & PAGE_PRESENT) || (window[j] & PAGE_BORROWED))
          continue;
        phys_addr_t phys = alloc_frame();
        if (!phys.addr)
          panic("KERNEL PANIC: copy_tree() failed mid-copy, tons of stuff leaked so panic for safety");
        
        uint32_t temp_virt = map_module_scratch_page(phys);
        uint32_t virt = (i << 22) | (j << 12);
        uint32_t flags = ((uint32_t) window[j] & 0xFFF);
        
        memcpy((void *) temp_virt, (void *) virt, PAGE_SIZE);

        entry_list[list_idx++] = (struct page_descriptor_entry)
            {virt, phys, flags};

        unmap_module_scratch_page();
      }
    }
  }
  
  write_cr3(new_tree_addr);

  for (uint32_t i = 0; i < list_idx; i++) {
    map_kernel_page(new_tree_addr, 
                    entry_list[i].virt,
                    entry_list[i].phys,
                    entry_list[i].flags);
  }

  write_cr3(tree_addr);

  *tree_out = new_tree_addr;
  kfree(entry_list);

  return true;
}

void paging_init(MBIInfo *info)
{
  set_wp();
  if (pae_on)
  {
    uint64_t *kernel_pdpt = (uint64_t *)(uint32_t)alloc_frame().addr;

    mmap_walk(info, track_ram_top);

    for (int i = 0; i < (PDPT_SIZE / sizeof(uint64_t)); i++) {
      uint64_t addr = alloc_frame().addr;
  
      if (addr >= HEAP_START || !addr)
        panic("KERNEL PANIC: initializing paging (PAE path, directories initialization) went wrong");
      
      uint64_t *dir = (uint64_t *)((uint32_t) addr);

      for(int j = 0; j < 512; j++){
        dir[j] = 0;
      }

      kernel_pdpt[i] = (uint64_t)((uint32_t) dir) | PAGE_PRESENT;
    }

    for (uint32_t a = 0x1000; a < ram_top; a+=0x1000) {
      map_pae_page(kernel_pdpt,a, (phys_addr_t){a}, PAGE_PRESENT | PAGE_RW);
    }

    uint64_t *window_dir = (uint64_t *)((uint32_t)(kernel_pdpt[PAE_WINDOW_DIR] & PAE_ENTRY_ADDR_MASK));
    for (int i = PDPT_SELF_POINT_BASE; i < PDPT_SELF_POINT_BASE + PDPT_SELF_POINT_AMT; i++) {
      uint64_t *dir = (uint64_t *)((uint32_t) kernel_pdpt[i - PDPT_SELF_POINT_BASE]);

      window_dir[i] = (uint64_t)((uint32_t) dir) | PAGE_PRESENT | PAGE_RW;
    }

    kernel_ceiling = KERNEL_END;

    paging_enable((uint32_t) kernel_pdpt);
    window_usable = true;

    kernel_tree = (uint32_t) kernel_pdpt;

    return;
  }

  uint32_t *kernel_dir = (uint32_t *)(uint32_t)alloc_frame().addr;

  mmap_walk(info, track_ram_top);

  for(int i = 0; i < 1024; i++){
    kernel_dir[i] = 0;
  }

  for (uint32_t i = 0; i < KERNEL_DIR_SELF_POINT; i++){
    kernel_dir[i] = (uint32_t)alloc_frame().addr;
    if (!kernel_dir[i]) {
      panic("KERNEL PANIC: initializing paging (NO pae path) went wrong, invalid frame number");
    }
    for (uint32_t a = kernel_dir[i]; a < kernel_dir[i] + FRAME_SIZE_BYTES; a+=sizeof(uint32_t)) {
      *(uint32_t *)a = 0;
    }
    kernel_dir[i] |= (PAGE_PRESENT | PAGE_RW);
  }

  for(uint32_t a = 0x1000; a < ram_top; a += 0x1000) {
    map_page(kernel_dir, a, (phys_addr_t){a}, PAGE_PRESENT | PAGE_RW);
  }

  kernel_dir[KERNEL_DIR_SELF_POINT] = (uint32_t)(((uint32_t) kernel_dir) | PAGE_PRESENT | PAGE_RW);
  
  kernel_ceiling = WINDOW_BASE;

  paging_enable((uint32_t) kernel_dir);
  window_usable = true;

  kernel_tree = (uint32_t) kernel_dir;
}
