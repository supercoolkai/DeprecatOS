#ifndef ELF_BOUNDARIES_H
#define ELF_BOUNDARIES_H

#include <stdint.h>
#include "memory/boundaries/boundaries.h"
#include "fs/block/blockController.h"
#include "fs/ext2/inode.h"

#define PH_LOAD_TYPE 1

#define ELF_WRITE_FLAG (1 << 1)
#define ELF_EXECUTE_FLAG 1

// NOTE: structs are taken from the ELF spec
// Respectively Elf32_Ehdr and Elf32_Phdr

struct elf_file_header {
  uint8_t e_ident[16];
  uint16_t e_type;
  uint16_t e_machine;
  uint32_t e_version;
  uint32_t e_entry;
  uint32_t e_phoff;
  uint32_t e_shoff;
  uint32_t e_flags;
  uint16_t e_ehsize;
  uint16_t e_phentsize;
  uint16_t e_phnum;
  uint16_t e_shentsize;
  uint16_t e_shnum;
  uint16_t e_shstrndx;
}__attribute__((packed));

struct elf_program_header {
  uint32_t p_type;
  uint32_t p_offset;
  uint32_t p_vaddr;
  uint32_t p_paddr;
  uint32_t p_filesz;
  uint32_t p_memsz;
  uint32_t p_flags;
  uint32_t p_align;
}__attribute__((packed));


struct elf_segment_file
{
  uint32_t segment_bytes_start;
  uint32_t file_sz;
  uint32_t p_vaddr;
};

uint32_t check_elf_safe(const char *path, struct region_row *rows_out, struct elf_segment_file *files_out, uint32_t *entry_addr_out, struct ext2_inode *inode_out, struct fs_info **fs_out);


#endif
