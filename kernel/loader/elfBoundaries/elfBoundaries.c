#include "loader/elfBoundaries/elfBoundaries.h"
#include "fs/ext2/directoryController.h"
#include "memory/heap/kernelHeap.h"
#include "memory/paging/paging.h"
#include "userland/userland.h"
#include "errors.h"

uint32_t check_elf_safe(const char *path, struct region_row *rows_out, struct elf_segment_file *files_out, uint32_t *entry_addr_out, struct ext2_inode *inode_out, struct fs_info **fs_out)
{
  for (uint32_t i = 0; i < MAX_ROWS; i++) {
    rows_out[i] = (struct region_row){0,0,0};
    files_out[i] = (struct elf_segment_file) {0, 0, 0};
  }
  
  uint32_t elf_inode_n;
  struct fs_info *elf_inode_fs;
  if (!lookup_path(root_fs, path, &elf_inode_n, true, &elf_inode_fs))
    return ELF_NO_FILE_ERROR;

  struct ext2_inode elf_inode;
  if (!get_inode(elf_inode_fs, elf_inode_n, &elf_inode))
    return ELF_NO_FILE_ERROR;

  *inode_out = elf_inode;
  *fs_out = elf_inode_fs;

  struct elf_file_header *elf_header = kmalloc(sizeof(struct elf_file_header));
  if (!elf_header)
    return ELF_KMALLOC_FAILED;

  if (read_from_offset(elf_inode_fs, elf_inode, (uint8_t *) elf_header, 0, sizeof(struct elf_file_header)) == INODE_ERROR){
    kfree(elf_header);
    return ELF_ENTRY_SIZE_TOO_LOW;
  }
  if (elf_header->e_phentsize < 32){
    kfree(elf_header);
    return ELF_ENTRY_SIZE_TOO_LOW;
  }
  
  uint32_t table_start = elf_header->e_phoff;
  uint32_t table_len = (uint32_t) elf_header->e_phnum * (uint32_t) elf_header->e_phentsize;
  uint64_t table_end = (uint64_t)(table_start) + (uint64_t)(table_len); // Just to prevent overflow if a bad entry exists

  if (table_end > (uint64_t) elf_inode.size_lo){
    kfree(elf_header);
    return ELF_PROGRAM_HEADERS_NOT_IN_FILE;
  }

  uint8_t *table_buf = kmalloc(table_len);

  if (!table_buf){
    kfree(elf_header);
    return ELF_KMALLOC_FAILED;
  }

  if (read_from_offset(elf_inode_fs, elf_inode, table_buf, table_start, table_len) == INODE_ERROR){
    kfree(elf_header);
    kfree(table_buf);
    return ELF_ENTRY_SIZE_TOO_LOW;
  }

  struct elf_program_header *header_buf = (struct elf_program_header *) table_buf;
  
  uint32_t next_row = MISC_ROW_POS;
  for (uint32_t i = 0; i < elf_header->e_phnum; i++) {
    if (header_buf[i].p_type != PH_LOAD_TYPE)
      continue;
    if (!header_buf[i].p_memsz)
      continue;

    if (header_buf[i].p_filesz > header_buf[i].p_memsz){
      kfree(elf_header);
      kfree(table_buf);
      return ELF_FILE_SIZE_OVER_MEM_SIZE;
    }

    if ((uint64_t) header_buf[i].p_offset + header_buf[i].p_filesz > (uint64_t)elf_inode.size_lo){
      kfree(elf_header);
      kfree(table_buf);
      return ELF_FILE_BYTES_NOT_IN_FILE;
    }

    uint32_t header_start = header_buf[i].p_vaddr;
    uint32_t header_size = header_buf[i].p_memsz;

    if ((uint64_t)header_start + header_size > 0xFFFFFFFF){
      kfree(elf_header);
      kfree(table_buf);
      return ELF_ADDR_WRAPS;
    }

    if (next_row >= MAX_ROWS){
      kfree(elf_header);
      kfree(table_buf);
      return ELF_TOO_MANY_LOAD_SEGMENTS;
    }

    uint64_t seg_lo = (uint64_t) header_start & ~(uint64_t)(PAGE_SIZE - 1);
    uint64_t seg_hi = ((uint64_t) header_start + header_size + PAGE_SIZE - 1) & ~(uint64_t)(PAGE_SIZE - 1);

    if (seg_lo < CODE_BOTTOM || seg_hi > CODE_TOP){
      kfree(elf_header);
      kfree(table_buf);
      return ELF_OUTSIDE_IMAGE_RANGE;
    }

    for (uint32_t j = MISC_ROW_POS; j < next_row; j++) {
      if (seg_lo < rows_out[j].addr_hi && rows_out[j].addr_lo < seg_hi){
        kfree(elf_header);
        kfree(table_buf);
        return ELF_SEGMENTS_OVERLAP;
      }
    }

    rows_out[next_row].addr_lo = seg_lo;
    rows_out[next_row].addr_hi = seg_hi;
    rows_out[next_row].flags = PAGE_PRESENT | PAGE_USER;
    if (header_buf[i].p_flags & ELF_WRITE_FLAG)
      rows_out[next_row].flags |= PAGE_RW;
    if (!(header_buf[i].p_flags & ELF_EXECUTE_FLAG))
      rows_out[next_row].flags |= PAGE_NX;
  
    files_out[next_row] = (struct elf_segment_file){header_buf[i].p_offset, header_buf[i].p_filesz, header_buf[i].p_vaddr};
  
    next_row++;
  }

  *entry_addr_out = elf_header->e_entry;

  kfree(elf_header);
  kfree(table_buf);
  return ELF_GENERAL_SUCCESS;
}
