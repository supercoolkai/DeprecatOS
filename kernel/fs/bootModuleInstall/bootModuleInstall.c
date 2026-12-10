#include "fs/bootModuleInstall/bootModuleInstall.h"
#include "memory/bootModule/bootModule.h"
#include "fs/ext2/directoryController.h"
#include "fs/block/blockController.h"
#include "exceptions/exceptions.h"
#include "min/min.h"
#include "errors.h"
#include "memory/heap/kernelHeap.h"
#include <stdbool.h>

static bool split_parent_leaf(char *abs_path, char **leaf_out)
{
  int len = 0;
  while (abs_path[len] != 0) len++;

  while (len > 1 && abs_path[len - 1] == '/')
    abs_path[--len] = 0;

  int last = -1;

  for (int i = 0; abs_path[i] != 0; i++) {
    if (abs_path[i] == '/') last = i;
  }

  if (last < 0)
    return false;

  *leaf_out = abs_path + last + 1;

  abs_path[last] = 0;

  const char *parent = (last == 0) ? "/" : abs_path;

  uint32_t throwaway_a;
  struct fs_info *throwaway_b;

  if (!lookup_path(root_fs, parent, &throwaway_a, false, &throwaway_b))
    return false;

  return true;
}

void install_modules(MBIInfo *info)
{
  if (!(info->flags & MBI_HAS_MODULES_BIT))
    panic("KERNEL PANIC: MODULES COULD NOT BE FOUND");

  uint32_t entries_addr = info->mods_addr;
  uint32_t entries_count = info->mods_count;

  if (!entries_count)
    panic("KERNEL PANIC: MODULES COULD NOT BE FOUND");

  uint32_t bin_inode_n;
  struct fs_info *throwaway;

  if (!lookup_path(root_fs, "/bin", &bin_inode_n, false, &throwaway))
    panic("KERNEL PANIC: NO /BIN DIR, REBOOT MAYBE?"); // somehow??
  
  char entry_string_buf[NAME_LEN];

  struct module_entry entry;
  struct ext2_inode entry_inode;
  uint32_t entry_inode_n;
  for (uint32_t i = 0; i < entries_count; i++){
    uint32_t entry_phys_addr = entries_addr + (i * sizeof(struct module_entry));
    uint32_t entry_virt_addr = map_module_scratch_page((phys_addr_t){(uint64_t)entry_phys_addr});

    entry = *((struct module_entry *) entry_virt_addr);

    unmap_module_scratch_page();

    uint32_t string_phys_addr = entry.string_addr;
    uint32_t string_virt_addr = map_module_scratch_page((phys_addr_t){(uint64_t)string_phys_addr});

    char *entry_string_ptr = (char *) string_virt_addr;
    
    uint32_t i = 0;
    while (i < NAME_LEN - 1 && entry_string_ptr[i]){
      entry_string_buf[i] = entry_string_ptr[i];
      i++;
    }

    entry_string_buf[i] = '\0';
    
    char *entry_inode_name;
    if (!split_parent_leaf((char *) entry_string_buf, &entry_inode_name))
      panic("KERNEL PANIC: NO /BIN DIR, REBOOT MAYBE?"); // somehow?? x2

    unmap_module_scratch_page();

    // TODO: check for it existing, same size, and same contents.
    // if so continue
    
    uint32_t entry_size = entry.end - entry.start;

    if (dir_contains(root_fs, bin_inode_n, (const char *) entry_inode_name, &entry_inode_n)){
      if (!get_inode(root_fs, entry_inode_n, &entry_inode))
        continue; // TODO: when i add journaling add a warning there. accept outdated i guess (for now...)
      
      if (entry_inode.size_lo == entry_size){
        uint32_t check_phys_addr = entry.start;
        uint32_t check_virt_addr;
        uint32_t bytes_left = entry_size;
        
        bool perfect = true;

        uint8_t *comp_buf = kmalloc(BLOCK_SIZE);

        uint32_t block_n;
        uint32_t lookup_map_status;

        uint32_t n = 0;
        while (bytes_left > 0) {
          check_virt_addr = map_module_scratch_page((phys_addr_t){(uint64_t)check_phys_addr});

          lookup_map_status = map_file_block(root_fs, &entry_inode, n, LOOKUP_MODE, &block_n, NULL);
          if (lookup_map_status == EMPTY_BLOCK) {
            for (uint32_t i = 0; i < BLOCK_SIZE; i++) {
              comp_buf[i] = 0;
            }
          }
          else if (lookup_map_status == INODE_WRITE_SUCCESS) {
            read_block(root_fs, block_n, (uint16_t *) comp_buf);
          }
          else{
            // NOTE: assume the file is outdated
            perfect = false;
            unmap_module_scratch_page();
            break;
          }

          for (uint32_t i = 0; i < min(BLOCK_SIZE, bytes_left); i++) {
            if (comp_buf[i] != ((uint8_t *) check_virt_addr)[i]){
              perfect = false;
              bytes_left = 0;
              break;
            }
          }
          
          unmap_module_scratch_page();

          check_phys_addr += min(BLOCK_SIZE, bytes_left);
          bytes_left -= min(BLOCK_SIZE, bytes_left);
          n++;
        }

        kfree(comp_buf);

        if (perfect)
          continue;
      }

      if (!unlink_inode(root_fs, bin_inode_n, (const char *) entry_inode_name))
        continue; // TODO: when i add journaling add a warning there. accept outdated for now...
    }
    
    uint32_t entry_inode_n = make_file(root_fs, bin_inode_n, (const char *) entry_inode_name, &throwaway);

    if (entry_inode_n == INODE_ERROR)
      panic("KERNEL PANIC: INSTALLING NECESSARY MODULES FAILED UNEXPECTEDLY");

    uint32_t copy_phys_addr = entry.start;
    uint32_t copy_virt_addr;
    uint32_t bytes_left = entry_size;


    while(bytes_left > 0){
      copy_virt_addr = map_module_scratch_page((phys_addr_t){(uint64_t)copy_phys_addr});

      if (append_to_inode(root_fs, entry_inode_n, (uint16_t *) copy_virt_addr, min(BLOCK_SIZE, bytes_left), &entry_inode) == INODE_ERROR)
        panic("KERNEL PANIC: INSTALLING NECESSARY MODULES FAILED UNEXPECTEDLY");

      unmap_module_scratch_page();

      copy_phys_addr += min(BLOCK_SIZE, bytes_left);
      bytes_left -= min(BLOCK_SIZE, bytes_left);
    }
  }

}
