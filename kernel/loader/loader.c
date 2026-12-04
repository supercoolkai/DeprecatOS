#include "loader/loader.h"
#include "loader/elfBoundaries/elfBoundaries.h"
#include "userland/userland.h"
#include "memory/paging/paging.h"
#include "memory/frameAlloc/frameAllocator.h"
#include "fs/block/blockController.h"
#include "errors.h"

uint32_t load_elf(const char *path, uint32_t tree_addr, struct region_row *rows_out, uint32_t *entry_addr_out)
{
  struct region_row rows[MAX_ROWS];
  struct elf_segment_file files[MAX_ROWS];
  uint32_t entry_addr;
  struct ext2_inode inode;
  struct fs_info *fs;
  
  uint32_t check_ret = check_elf_safe(path, rows, files, &entry_addr, &inode, &fs);

  if (check_ret != ELF_GENERAL_SUCCESS)
    return check_ret;

  *entry_addr_out = entry_addr;

  for (uint32_t r = MISC_ROW_POS; r < MAX_ROWS; r++) {
    struct region_row row = rows[r];
    struct elf_segment_file segf = files[r];

    for (uint64_t a = row.addr_lo; a < row.addr_hi; a+=PAGE_SIZE){
      phys_addr_t frame = alloc_frame();
      if (!frame.addr)
        return GENERAL_ERROR;
      
      map_kernel_page(tree_addr, a, frame, row.flags | PAGE_RW);
      
      for (uint32_t addr = a; addr < a + PAGE_SIZE; addr++) {
        *((uint8_t *)addr) = 0;
      }
    }
    
    if (segf.file_sz) {
      if (read_from_offset(fs, inode, (uint8_t *) segf.p_vaddr, segf.segment_bytes_start, segf.file_sz) != INODE_WRITE_SUCCESS)
        return INODE_ERROR;
    }

    for (uint64_t a = row.addr_lo; a < row.addr_hi; a+= PAGE_SIZE) {
      if (!change_page_flags(tree_addr, a, row.flags))
        return GENERAL_ERROR;
    }

    rows_out[r] = row;
  }

  return ELF_GENERAL_SUCCESS;
}
