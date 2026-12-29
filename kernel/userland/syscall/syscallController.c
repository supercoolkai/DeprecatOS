#include "userland/syscall/syscallController.h"
#include "process/listener/listener.h"
#include "fs/mount/mount.h"
#include "process/logReader/logReader.h"
#include "fs/ext2/bitmapController.h" 
#include "errors.h"
#include "kprintf/kprintf.h"
#include <stdint.h>
#include "drivers/timer/timerController.h"
#include "idt/idtController.h"
#include "drivers/fb/fbController.h"
#include "memory/paging/paging.h"
#include "process/scheduler/scheduler.h"
#include "userland/userland.h"
#include "fs/ext2/directoryController.h"
#include "fs/block/blockController.h"
#include "fs/ext2/blockGroupDescriptor.h"
#include "fs/ext2/inode.h"
#include "memory/heap/kernelHeap.h"
#include "process/channel/channel.h"
#include "process/fd/fd.h"
#include "drivers/keyboard/eventQueue/eventQueue.h"
#include "drivers/mouse/eventQueue/eventQueue.h"
#include "memory/share/share.h"
#include "process/listener/listener.h"

extern void syscall_stub(void);

static bool check_name_in_bounds(struct region_row *rows, uint32_t base)
{
  for (uint32_t i = 0; i < NAME_LEN; i++) {
    if (!check_in_bounds(rows, (uint64_t) base + i, 1))
      return false;

    if (!*((char *) (base + i)))
      return true;
  }

  return false;
}

static uint32_t sys_removed(uint32_t *frame)
{
  frame[7] = SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_get_ticks(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint64_t *tick_out = (uint64_t *) frame[4];
  if (!check_in_bounds(rows, (uint32_t) tick_out, sizeof(uint64_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  *tick_out = timer_get_tick();
  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_exit_curr(uint32_t *frame)
{
// CAUTION: this function is prone to error
  // due to kill_current() inherently
  // standing on the victim's stack

  uint32_t res = (uint32_t) kill_current();
  if (res == SYSCALL_ERROR){
    kprintf(ANSI_RED "\n\nKERNEL PANIC: TRIED TO EXIT WITH NO OTHER PROCESSES AVAILABLE" ANSI_RESET);
    for (;;)
      __asm__ volatile ("hlt");
  }
  
  return res;
}

static uint32_t sys_yield(uint32_t *frame)
{
  frame[7] = 0;
  return schedule((uint32_t) frame);
}

static uint32_t resolve_dir(const char *s, bool split_leaf_sym, struct fs_info **fs)
{  
  struct region_row *rows = get_current_rows();
  uint32_t i = 0;
  for (;;) {
    if (!check_in_bounds(rows, (uint32_t) s + i, 1))
      return SYSCALL_ERROR;

    char c = s[i];

    if (c == 0)
      break;

    i++;
  }
  
  uint32_t ino;
  struct fs_info *ino_fs;
  bool success = lookup_path(root_fs, s, &ino, split_leaf_sym, &ino_fs);

  if (!success) {
    return SYSCALL_ERROR;
  }

  *fs = ino_fs;
  return ino;
}

static struct fs_info *fs_from_index(uint32_t index)
{
  if (index >= MAX_MOUNTS)
    return NULL;

  struct fs_info *fs = &fs_entries[index];

  if (fs != root_fs && fs->mountpoint == 0)
    return NULL;

  return fs;
}

static uint32_t sys_read_chunk(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t ino_n = frame[4];
  struct ext2_inode ino;
  
  struct fs_info *fs = fs_from_index(frame[0]);

  if (!fs || !get_inode(fs, ino_n, &ino)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if ((ino.type_and_perms_lo & NO_PERMISSION_MASK) == INODE_DIR_TYPE) {
    return_mnt_root(fs, ino_n, &fs, &ino_n);

    if (!get_inode(fs, ino_n, &ino)) {
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
  }

  uint32_t n = frame[5];
  uint32_t *buf = (uint32_t *) frame[6];

  if (!check_in_bounds(rows, (uint32_t) buf, BLOCK_SIZE)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  uint32_t blocks = (ino.size_lo + BLOCK_SIZE - 1) / BLOCK_SIZE;
  if (n >= blocks) {
    frame[7] = 0;
    return (uint32_t) frame;
  }

  uint32_t block_n;
  uint32_t lookup_map_status = map_file_block(fs, &ino, n, LOOKUP_MODE, &block_n, NULL);
  if (lookup_map_status == EMPTY_BLOCK) {
    for (uint32_t i = 0; i < BIT_32_PER_BLK; i++) {
      buf[i] = 0;
    }
  }
  else if (lookup_map_status == INODE_WRITE_SUCCESS) {
    read_block(fs, block_n, (uint16_t *) buf);
  }
  else{
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (n == blocks - 1 && ino.size_lo % BLOCK_SIZE != 0){
    frame[7] = ino.size_lo % BLOCK_SIZE;
  }

  else{
    frame[7] = BLOCK_SIZE;
  }

  return (uint32_t) frame;
}

static uint32_t sys_resolve_dir(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  const char *s = (const char *) frame[4];
  uint32_t *fs_out = (uint32_t *) frame[5];

  if (!check_in_bounds(rows, (uint32_t) fs_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *ino_fs;
  uint32_t ino = resolve_dir(s, true, &ino_fs);

  if (ino != SYSCALL_ERROR) {
    *fs_out = (uint32_t) (ino_fs - fs_entries);
  }

  frame[7] = ino;

  return (uint32_t) frame;
}

static uint32_t sys_get_stat(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t ino_n = frame[4];
  struct ext2_inode ino;
  
  struct fs_info *fs = fs_from_index(frame[0]);

  if (!fs || !get_inode(fs, ino_n, &ino)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  uint32_t *buf = (uint32_t *) frame[6];

  if (!check_in_bounds(rows, (uint32_t) buf, sizeof(struct ext2_inode))){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  *(struct ext2_inode *) buf = ino;
  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_make_dir(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t parent_inode_n = frame[4];

  uint32_t base = frame[6];

  uint32_t *fs_out = (uint32_t *) frame[5];

  if (!check_name_in_bounds(rows, base)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!check_in_bounds(rows, (uint32_t) fs_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  struct fs_info *fs_temp;
  uint32_t inode_n = make_dir(fs, parent_inode_n, (const char *) base, &fs_temp);
  if (inode_n != INODE_ERROR)
    *fs_out = (uint32_t) (fs_temp - fs_entries);

  frame[7] =  (inode_n == INODE_ERROR) ? SYSCALL_ERROR : inode_n; 
  return (uint32_t) frame;
}

static uint32_t sys_remove_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t parent_inode_n = frame[4];

  uint32_t base = frame[6];

  if (!check_name_in_bounds(rows, base)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  const char *name = (const char *) base;

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = unlink_inode(fs, parent_inode_n, name) ? 0 : SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_remove_dir(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t parent_inode_n = frame[4];

  uint32_t base = frame[6];

  if (!check_name_in_bounds(rows, base)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  const char *name = (const char *) base;

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = unlink_dir(fs, parent_inode_n, name) ? 0 : SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_replace_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t inode_n = frame[4];
  uint16_t *buf = (uint16_t *) frame[6];
  uint32_t f_size = frame[5];
  
  if (!check_in_bounds(rows, (uint32_t) buf, f_size)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct ext2_inode throwaway;

  if (replace_inode(fs, inode_n, buf, f_size, &throwaway) != INODE_WRITE_SUCCESS)
    frame[7] = SYSCALL_ERROR;
  else{
    frame[7] = 0;
  }
  return (uint32_t) frame;
}

static uint32_t sys_make_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t parent_n = frame[4];
  uint32_t base = frame[6];
  uint32_t *fs_out = (uint32_t *) frame[5];

  if (!check_name_in_bounds(rows, base)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!check_in_bounds(rows, (uint32_t) fs_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *fs_temp;
  uint32_t inode_n = make_file(fs, parent_n, (const char *) base, &fs_temp);
  if (inode_n != INODE_ERROR)
    *fs_out = (uint32_t) (fs_temp - fs_entries);

  frame[7] =  (inode_n == INODE_ERROR) ? SYSCALL_ERROR : inode_n; 
  return (uint32_t) frame;
}

static uint32_t sys_get_epoch(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint64_t *epoch_out = (uint64_t *) frame[4];
  if (!check_in_bounds(rows, (uint32_t) epoch_out, sizeof(uint64_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  *epoch_out = timer_get_epoch();

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_rename_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t old_parent_n = frame[4];
  uint32_t new_parent_n = frame[5];
  
  const char *old_name = (const char *) frame[6];
  const char *new_name = (const char *) frame[1];

  uint32_t i = 0;

  bool old_finished = false;
  bool new_finished = false;

  for (;;) {
    if(!check_in_bounds(rows, (uint32_t) old_name + i, 1) || !check_in_bounds(rows, (uint32_t) new_name + i, 1)){
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }

    if (!old_name[i])
      old_finished = true;

    if (!new_name[i])
      new_finished = true;

    if (new_finished && old_finished)
      break;

    i++;
  }

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!rename_inode(fs, old_parent_n, old_name, new_parent_n, new_name)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_append_to_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t inode_n = frame[4];
  uint16_t *buf = (uint16_t *) frame[6];
  uint32_t f_size = frame[5];
  
  if (!check_in_bounds(rows, (uint32_t) buf, f_size)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  if (f_size == 0){
    frame[7] = 0;
    return (uint32_t) frame;
  }

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct ext2_inode throwaway;

  if (append_to_inode(fs, inode_n, buf, f_size, &throwaway) != INODE_WRITE_SUCCESS)
    frame[7] = SYSCALL_ERROR;
  else{
    frame[7] = 0;
  }
  return (uint32_t) frame;
}

static uint32_t sys_link_inode(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t inode_n = frame[4];
  uint32_t parent_n = frame[5];
  char *s = (char *) frame[6];

  uint32_t i = 0;

  struct fs_info *fs = fs_from_index(frame[0]);
  struct fs_info *parent_fs = fs_from_index(frame[1]);

  if (!fs || !parent_fs || fs != parent_fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!inode_exists(fs, inode_n) || !inode_exists(parent_fs, parent_n)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  struct ext2_inode ino;
  if (!get_inode(fs, inode_n, &ino)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if ((ino.type_and_perms_lo & NO_PERMISSION_MASK) == INODE_DIR_TYPE) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  for (;;){
    if(!check_in_bounds(rows, (uint32_t) s + i, 1)){
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }

    if (s[i] == 0)
      break;

    i++;
  }

  if (i == 0 || i >= NAME_LEN) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  uint32_t temp;
  if (dir_contains(parent_fs, parent_n, (const char *) s, &temp)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!dir_insert(parent_fs, parent_n, (const char *) s, inode_n)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_make_symlink(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t parent_n = frame[4];
  const char *name = (const char *) frame[5];
  const char *target = (const char *) frame[6];

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!inode_exists(fs, parent_n)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  bool name_finished = false;
  bool target_finished = false;
  uint32_t i = 0;
  for (;;) {
    if(!check_in_bounds(rows, (uint32_t) name + i, 1) || !check_in_bounds(rows, (uint32_t) target + i, 1)){
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }

    if (!name[i])
      name_finished = true;

    if (!target[i])
      target_finished = true;

    if (target_finished && name_finished)
      break;

    i++;
  }
 
  uint32_t temp;
  if (dir_contains(fs, parent_n, (const char *) name, &temp)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  if (!make_symlink(fs, parent_n, name, target)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_resolve_symlink(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  const char *s = (const char *) frame[4];
  uint32_t *fs_out = (uint32_t *) frame[5];

  if (!check_in_bounds(rows, (uint32_t) fs_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct fs_info *ino_fs;
  uint32_t ino = resolve_dir(s, false, &ino_fs);

  if (ino != SYSCALL_ERROR) {
    *fs_out = (uint32_t) (ino_fs - fs_entries);
  }

  frame[7] = ino;

  return (uint32_t) frame;
}

static uint32_t sys_truncate_inode(uint32_t *frame)
{
  uint32_t inode_n = frame[4];
  uint32_t new_size = frame[6];

  struct fs_info *fs = fs_from_index(frame[0]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  struct ext2_inode throwaway;

  if (truncate_inode(fs, inode_n, new_size, &throwaway) != INODE_WRITE_SUCCESS){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_inode_is_mountpoint(uint32_t *frame)
{
  uint32_t inode_n = frame[6];

  struct fs_info *fs = fs_from_index(frame[4]);
  if (!fs) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  uint32_t throwaway_n;
  struct fs_info *throwaway_fs;
  frame[7] = return_mnt_root(fs, inode_n, &throwaway_fs, &throwaway_n) ? 1 : 0;
  return (uint32_t) frame;
}

static uint32_t sys_mount_fs(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  const char *label = (const char *) frame[4];

  uint32_t i = 0;
  for (;;){

    if(!check_in_bounds(rows, (uint32_t) label + i, 1)){
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    char c = label[i];
    
    if (c == 0)
      break;

    i++;
  }

  frame[7] = mount_fs(label) == false ? SYSCALL_ERROR : 0;
  return (uint32_t) frame;
}

static uint32_t sys_umount_fs(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  const char *label = (const char *) frame[4];

  uint32_t i = 0;
  for (;;){

    if(!check_in_bounds(rows, (uint32_t) label + i, 1)){
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    char c = label[i];
    
    if (c == 0)
      break;

    i++;
  }

  frame[7] = umount_fs(label) == false ? SYSCALL_ERROR : 0;
  return (uint32_t) frame;
}

__attribute__((noreturn))
static uint32_t sys_halt(uint32_t *frame)
{
  for (uint32_t i = 0 ;i < MAX_MOUNTS; i++) {
    if (fs_entries[i].mountpoint == 0)
      continue;

    umount_fs((const char *) fs_entries[i].label);
  }

  mark_fs_state(root_fs, true);

  ata_flush_drives();
  
  fb_set_graphics_mode(false);
  kprintf(ANSI_YELLOW "\nhalt completed, safe to power off" ANSI_RESET);

  for (;;) __asm__ volatile ("hlt");
}

static uint32_t sys_get_fs_stat(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  uint32_t fs_idx = frame[4];
  struct fs_row *fs_out = (struct fs_row *) frame[6];

  if(fs_idx >= MAX_MOUNTS || !check_in_bounds(rows, (uint32_t) fs_out, sizeof(struct fs_row))){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fs_out->sector_count = 0;
  fs_out->mountpoint = 0;
  fs_out->drive_identify = 0;
  
  for (uint32_t i = 0; i < 17; i++)
    fs_out->label[i] = 0;

  if (fs_entries[fs_idx].sector_count) {
    fs_out->sector_count = fs_entries[fs_idx].sector_count;
    fs_out->mountpoint = fs_entries[fs_idx].mountpoint;
    fs_out->drive_identify = fs_entries[fs_idx].drive->identify_magic;
    
    for (uint32_t i = 0; i < 17; i++) {
      fs_out->label[i] = fs_entries[fs_idx].label[i];
    }

    if (&fs_entries[fs_idx] == root_fs)
      fs_out->mountpoint = ROOT_INODE_N;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_get_heap_row(uint32_t *frame)
{
  struct region_row *row_out = (struct region_row *) frame[4];
  struct region_row *rows = get_current_rows();
  
  if (!check_in_bounds(rows, (uint32_t) row_out, sizeof(struct region_row))){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  row_out->addr_lo = rows[HEAP_ROW_POS].addr_lo;
  row_out->addr_hi = rows[HEAP_ROW_POS].addr_hi;
  row_out->flags = rows[HEAP_ROW_POS].flags;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_fork(uint32_t *frame)
{
  uint32_t ret_val = fork(frame);

  if (!ret_val){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  frame[7] = ret_val;
  return (uint32_t) frame;
}

static uint32_t sys_wait(uint32_t *frame)
{
  uint32_t pid = frame[4];

  return wait(pid, frame);
}

static uint32_t sys_exec(uint32_t *frame)
{
  struct region_row *rows = get_current_rows();
  const char *path = (const char *) frame[4];
  
  char *path_buf = kmalloc(PATH_LEN);
  if (!path_buf) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  uint32_t i = 0;
  while (i < PATH_LEN){

    if(!check_in_bounds(rows, (uint32_t) path + i, 1)){
      kfree(path_buf);
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    const char c = path[i];
    path_buf[i] = (char) c;
    
    if (c == 0)
      break;

    i++;
  }

  if (i == PATH_LEN){
    kfree(path_buf);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  char **args = (char **) frame[5];
  uint32_t args_count = frame[6];

  if (args_count >= (PAGE_SIZE - 2 * sizeof(uint32_t)) / sizeof(uint32_t)){
    kfree(path_buf);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  uint32_t args_buf_size = PAGE_SIZE - 2 * sizeof(uint32_t) - args_count * sizeof(uint32_t);

  char *args_buf = kmalloc(args_buf_size);
  if (!args_buf){
    kfree(path_buf);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  uint32_t arg_i = 0;
  uint32_t buf_i = 0;
  while (arg_i < args_count){
    if (!check_in_bounds(rows, (uint32_t) (args + arg_i), sizeof(char *))) {
      kfree(path_buf);
      kfree(args_buf);
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }

    uint32_t byte_i = 0;

    for (;;) { 
      if(buf_i == args_buf_size || !check_in_bounds(rows, (uint32_t) args[arg_i] + byte_i, 1)){
        kfree(path_buf);
        kfree(args_buf);
        frame[7] = SYSCALL_ERROR;
        return (uint32_t) frame;
      }

      char c = args[arg_i][byte_i];
      args_buf[buf_i++] = c; 

      if (c == 0)
        break;

      byte_i++;
    }
    
    arg_i++;
  }

  uint32_t ret_val = exec((const char *) path_buf, args_buf, args_count, buf_i);

  if (ret_val == EXEC_EPIC_FAIL)
    return kill_current();

  kfree(path_buf);
  kfree(args_buf);
  frame[7] = SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_pid_alive(uint32_t *frame)
{
  uint32_t pid = frame[4];

  frame[7] = (uint32_t) find_pid(pid);
  return (uint32_t) frame;
}

static uint32_t sys_get_fb_mem_info(uint32_t *frame)
{
  uint32_t base = frame[4];
  struct region_row *rows = get_current_rows();
  if (!check_in_bounds(rows, base, sizeof(struct fb_mem_info))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  struct fb_mem_info *info_out = (struct fb_mem_info *) frame[4];

  uint32_t width;
  uint32_t height;
  uint32_t pitch;
  uint32_t sub_page_off;

  if (!fb_get_mem_info(&width, &height, &pitch, &sub_page_off)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  info_out->width = width;
  info_out->height = height;
  info_out->pitch = pitch;
  info_out->sub_page_off = sub_page_off;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_request_screen(uint32_t *frame)
{
  uint32_t curr_pid = get_current_pid();
  screen_holder *holder = fb_get_holder();

  if (holder->pid == curr_pid) {
    frame[7] = 1;
    return (uint32_t) frame;
  }
  else if (!holder->pid && fb_line_empty()){
    if (!fb_request_screen(curr_pid)) {
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    fb_switch_holder(true);
    fb_schedule_holder();

    fb_request_screen(0);

    frame[7] = 1;
    return (uint32_t) frame;
  }
  else{
    if (!fb_request_screen(curr_pid)) {
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    frame[7] = 0;
    return (uint32_t) frame;
  }
}

static uint32_t sys_release_screen(uint32_t *frame)
{
  uint32_t curr_pid = get_current_pid();
  screen_holder *holder = fb_get_holder();

  if (holder->pid == curr_pid) {
    unmap_fb_pages(get_current_tree());
    fb_switch_holder(true);
    fb_schedule_holder();
    frame[7] = 0;
    return (uint32_t) frame;
  }

  frame[7] = SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_start_draw(uint32_t *frame)
{
  uint32_t curr_pid = get_current_pid();
  screen_holder *holder = fb_get_holder();
  screen_hold_req *req = fb_get_request(curr_pid);

  bool wait = (bool) frame[4];
  
  if (holder->pid == curr_pid) {
    holder->busy = true;
    frame[7] = 1;
    return (uint32_t) frame;
  }
  else if (req) {
    if (wait) {
      frame[7] = 1;
      return sleep((uint32_t) req, frame);
    }
    frame[7] = 0;
    return (uint32_t) frame;
  }

  frame[7] = SYSCALL_ERROR;
  return (uint32_t) frame; // NOTE: must call sys_request_screen first
}

static uint32_t sys_done_drawing(uint32_t *frame)
{
  uint32_t curr_pid = get_current_pid();
  screen_holder *holder = fb_get_holder();

  if (holder->pid == curr_pid) {
    holder->busy = false;
    if (holder->switch_asked)
      fb_request_switch();
    frame[7] = 0;
    return (uint32_t) frame;
  }
  frame[7] = SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t retry_syscall(Channel *c, uint32_t *frame, uint32_t syscall_n)
{
  frame[7] = syscall_n;
  frame[10] -= 2;
  return sleep((uint32_t) c, frame);
}

static uint32_t sys_create_channel(uint32_t *frame)
{
  uint32_t *fds_out = (uint32_t *) frame[4];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) fds_out, sizeof(uint32_t) * 2)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  Channel *channel = make_channel();
  if (!channel) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();

  uint32_t r_fd_n = find_free_fd(fds);
  if (r_fd_n == GENERAL_ERROR) {
    kfree(channel);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[r_fd_n].flags = FILE_CHANNEL_READ;
  fds[r_fd_n].ptr = channel;

  uint32_t w_fd_n = find_free_fd(fds);
  if (w_fd_n == GENERAL_ERROR) {
    fds[r_fd_n] = (proc_fd){NULL, FILE_EMPTY};
    kfree(channel);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[w_fd_n].flags = FILE_CHANNEL_WRITE;
  fds[w_fd_n].ptr = channel;

  inc_channel_user_cnt(channel, FILE_CHANNEL_READ);
  inc_channel_user_cnt(channel, FILE_CHANNEL_WRITE);

  fds_out[0] = r_fd_n;
  fds_out[1] = w_fd_n;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_close_fd(uint32_t *frame)
{
  uint32_t n = frame[4];

  frame[7] = close_fd_n(get_current_fds(), n) == GENERAL_SUCCESS ? 0 : SYSCALL_ERROR;
  return (uint32_t) frame;
}

static uint32_t sys_dup_fd(uint32_t *frame)
{
  uint32_t a = frame[4];
  uint32_t n = frame[6];

  frame[7] = dup_fd_n(get_current_fds(), a, n) == GENERAL_SUCCESS ? 0 : SYSCALL_ERROR;
  return (uint32_t) frame;
}
static uint32_t sys_read_fd_chunk(uint32_t *frame)
{
  uint32_t fd_n = frame[4];
  if (fd_n >= MAX_FDS){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  uint8_t *buf = (uint8_t *) frame[6];
  uint32_t len = frame[5];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) buf, len)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  proc_fd *fds = get_current_fds();
  if (!(fds[fd_n].flags & FILE_CHANNEL_READ)){
    if (fds[fd_n].flags & FILE_KEY_EVENT) {
      uint32_t events = len / sizeof(KeyEvent);
      if (!events){
        frame[7] = SYSCALL_ERROR;
        return (uint32_t) frame;
      }

      uint32_t curr_pid = get_current_pid();
      screen_holder *holder = fb_get_holder();
      uint32_t holder_pid = holder->pid;

      if (holder_pid != curr_pid || !(events = kq_take((KeyEvent *) buf, events))) {
        if (fds[fd_n].flags & FILE_NO_SLEEP) {
          frame[7] = NOTHING_READ;
          return (uint32_t) frame;
        }

        return retry_syscall((Channel *) kq_get_addr(), frame, frame[7]);
      }

      frame[7] = events;
      return (uint32_t) frame;
    }
    if (fds[fd_n].flags & FILE_MOUSE_EVENT) {
      uint32_t events = len / sizeof(MouseEvent);
      if (!events){
        frame[7] = SYSCALL_ERROR;
        return (uint32_t) frame;
      }

      uint32_t curr_pid = get_current_pid();
      screen_holder *holder = fb_get_holder();
      uint32_t holder_pid = holder->pid;

      if (holder_pid != curr_pid || !(events = mq_take((MouseEvent *) buf, events))) {
        if (fds[fd_n].flags & FILE_NO_SLEEP) {
          frame[7] = NOTHING_READ;
          return (uint32_t) frame;
        }

        return retry_syscall((Channel *) mq_get_addr(), frame, frame[7]);
      }

      frame[7] = events;
      return (uint32_t) frame;
    }
    if (fds[fd_n].flags & FILE_LOG_READER) 
    {
      logReader *lr = fds[fd_n].ptr;
      uint32_t ret_val = kprintbuf_take(&(lr->read_idx), buf, len);

      if (ret_val == 0 && len > 0) {
        if (fds[fd_n].flags & FILE_NO_SLEEP) {
          frame[7] = NOTHING_READ;
          return (uint32_t) frame;
        }

        return retry_syscall((Channel *) kprintbuf_get_addr(), frame, frame[7]);
      }

      frame[7] = ret_val;
      return (uint32_t) frame;
    }
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  Channel *c = fds[fd_n].ptr;

  if (len == 0){
    frame[7] = 0;
    return (uint32_t) frame;
  }

  uint32_t read_cnt = read_channel(c, buf, len);
  if (read_cnt) {
    wake((uint32_t) c);
    selwake();
    frame[7] = read_cnt;
    return (uint32_t) frame;
  }

  if (c->writer_cnt == 0) {
    frame[7] = 0;
    return (uint32_t) frame;
  }

  if (fds[fd_n].flags & FILE_NO_SLEEP) {
    frame[7] = NOTHING_READ;
    return (uint32_t) frame;
  }
  
  return retry_syscall(c, frame, frame[7]);
}
static uint32_t sys_write_fd(uint32_t *frame)
{
  uint32_t fd_n = frame[4];
  if (fd_n >= MAX_FDS){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  const uint8_t *buf = (const uint8_t *) frame[6];
  uint32_t len = frame[5];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) buf, len)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  proc_fd *fds = get_current_fds();
  if (!(fds[fd_n].flags & FILE_CHANNEL_WRITE)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  Channel *c = fds[fd_n].ptr;

  if (c->reader_cnt == 0) {
    if (fds[fd_n].flags & FILE_NO_KILL){
      set_current_bytes_transferred(0);
      frame[7] = SYSCALL_ERROR;
      return (uint32_t) frame;
    }
    return kill_current();
  }

  if (len == 0){
    frame[7] = 0;
    return (uint32_t) frame;
  }

  if (fds[fd_n].flags & FILE_NO_SLEEP) {
    frame[7] = write_channel(c, buf, len);
    wake((uint32_t)c);
    selwake();
    return (uint32_t) frame;
  }

  if (len <= 4096) {
    if (CHANNEL_BUF_SIZE - c->buf_len < len)
      return retry_syscall(c, frame, frame[7]);

    frame[7] = write_channel(c, buf, len);
    wake((uint32_t)c);
    selwake();
    return (uint32_t) frame;
  }
  
  uint32_t off = get_current_bytes_transferred();
  set_current_bytes_transferred(off + write_channel(c, (const uint8_t *)((uint32_t)buf + off), len - off));
  wake((uint32_t)c);
  selwake();

  if (get_current_bytes_transferred() == len) {
    set_current_bytes_transferred(0);
    frame[7] = len;
    return (uint32_t) frame;
  }

  return retry_syscall(c, frame, frame[7]);
}

static uint32_t sys_allow_fd_sleep(uint32_t *frame)
{
  uint32_t fd_n = frame[4];
  bool sleep = (bool) frame[6];

  if (fd_n >= MAX_FDS){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
 
  proc_fd *fds = get_current_fds();
  if (fds[fd_n].flags & FILE_EMPTY) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (!sleep) {
    fds[fd_n].flags |= FILE_NO_SLEEP;
  }
  else{
    fds[fd_n].flags &= ~FILE_NO_SLEEP;
  }

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_create_key_event(uint32_t *frame)
{
  uint32_t *fd_out = (uint32_t *) frame[4];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) fd_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();

  uint32_t fd_n = find_free_fd(fds);
  if (fd_n == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  fds[fd_n].flags = FILE_KEY_EVENT;
  fds[fd_n].ptr = NULL;

  *fd_out = fd_n;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_create_log_reader(uint32_t *frame)
{
  uint32_t *fd_out = (uint32_t *) frame[4];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) fd_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();

  uint32_t fd_n = find_free_fd(fds);
  if (fd_n == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  logReader *lr = make_log_reader();
  if (!lr) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  fds[fd_n].flags = FILE_LOG_READER;
  fds[fd_n].ptr = lr;

  inc_log_reader_user_cnt(lr, FILE_LOG_READER);

  *fd_out = fd_n;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_select(uint32_t *frame)
{
  uint32_t *r_bitmap = (uint32_t *) frame[4];
  uint32_t *w_bitmap = (uint32_t *) frame[5];
  uint64_t *deadline = (uint64_t *) frame[6];
  struct region_row *rows = get_current_rows();
  if (!check_in_bounds(rows, (uint32_t) deadline, sizeof(uint64_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  if (!check_in_bounds(rows, (uint32_t) r_bitmap, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  if (!check_in_bounds(rows, (uint32_t) w_bitmap, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  proc_fd *fds = get_current_fds();

  uint32_t new_r_bitmap = 0;
  uint32_t new_w_bitmap = 0;
  
  // read bitmap
  for (uint32_t b = 0; b < MAX_FDS; b++) {
    bool fd_in_bitmap = *r_bitmap & (1 << b);
    if (fd_in_bitmap) {
      uint32_t fd_n = b;
      bool ready = false;

      if (fds[fd_n].flags & FILE_CHANNEL_READ) {
        Channel *c = fds[fd_n].ptr;
        ready = c->buf_len > 0 || c->writer_cnt == 0;
      }
      else if (fds[fd_n].flags & FILE_KEY_EVENT) {
        screen_holder *holder = fb_get_holder();
        ready = holder && holder->pid == get_current_pid() && !kq_is_empty();
      }
      else if (fds[fd_n].flags & FILE_LOG_READER) {
        logReader *lr = fds[fd_n].ptr;
        ready = kprintbuf_has_unread(lr->read_idx);
      }
      else if (fds[fd_n].flags & FILE_MOUSE_EVENT) {
        screen_holder *holder = fb_get_holder();
        ready = holder && holder->pid == get_current_pid() && !mq_is_empty();
      }
      else if (fds[fd_n].flags & FILE_LISTENER) {
        Listener *l = fds[fd_n].ptr;
        ready = l->queue_len > 0;
      }

      if (ready) {
        new_r_bitmap |= (1 << b);
      }
    }
  }
  for (uint32_t b = 0; b < MAX_FDS; b++) {
    bool fd_in_bitmap = *w_bitmap & (1 << b);
    if (fd_in_bitmap) {
      uint32_t fd_n = b;
      if ((fds[fd_n].flags & FILE_CHANNEL_WRITE)){
        Channel *c = fds[fd_n].ptr;
        if (c->buf_len < CHANNEL_BUF_SIZE || c->reader_cnt == 0) {
          new_w_bitmap |= (1 << b);
        }
      }
    }
  }

  if (new_r_bitmap || new_w_bitmap) {
    *r_bitmap = new_r_bitmap;
    *w_bitmap = new_w_bitmap;
    frame[7] = 0;
    return (uint32_t) frame;
  }

  if(timer_get_tick() >= *deadline){
    *r_bitmap = new_r_bitmap;
    *w_bitmap = new_w_bitmap;
    frame[7] = 0;
    return(uint32_t) frame;
  }

  set_current_wake_deadline(*deadline);

  return retry_syscall((Channel *)(&selwait), frame, frame[7]);
}

static uint32_t sys_write_log(uint32_t *frame)
{
  const char *str = (const char *) frame[4];
  uint32_t len = frame[6];
  
  struct region_row *rows = get_current_rows();
  if (!check_in_bounds(rows, (uint32_t) str, len)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  kprintf_len(str, len);
  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_create_mouse_event(uint32_t *frame)
{
  uint32_t *fd_out = (uint32_t *) frame[4];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) fd_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();

  uint32_t fd_n = find_free_fd(fds);
  if (fd_n == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  fds[fd_n].flags = FILE_MOUSE_EVENT;
  fds[fd_n].ptr = NULL;

  *fd_out = fd_n;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_create_shared_region(uint32_t *frame)
{
  uint32_t sz = frame[4];
  
  sharedRegion *region = make_shared_region(sz, get_current_pid());
  if (!region){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  frame[7] = region->id;
  return (uint32_t) frame;
}

static uint32_t sys_map_shared_region(uint32_t *frame)
{
  uint32_t id = frame[4];
  uint32_t *sz_out = (uint32_t *) frame[6];
  struct region_row *rows = get_current_rows();
  if (!check_in_bounds(rows, (uint32_t) sz_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  sharedRegion *region = find_shared_region(id);
  if (!region){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  uint32_t addr;
  if ((addr = map_shared_region(get_current_mappings(), region)) == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  *sz_out = region->sz_p * PAGE_SIZE;

  frame[7] = addr;
  return (uint32_t) frame;
}

static uint32_t sys_unmap_shared_region(uint32_t *frame)
{
  uint32_t addr = frame[4];

  unmap_shared_region(get_current_mappings(), get_current_tree(), addr);

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_release_shared_region(uint32_t *frame)
{
  uint32_t id = frame[4];
  if (!release_shared_region_as_creator(id, get_current_pid())){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_register_listener(uint32_t *frame)
{
  char *name = (char *) frame[4];
  uint32_t *fd_out  = (uint32_t *) frame[6];
  struct region_row *rows = get_current_rows();
  if (!check_name_in_bounds(rows, (uint32_t)name)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  if (!check_in_bounds(rows, (uint32_t) fd_out, sizeof(uint32_t))) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();
  uint32_t fd_n = find_free_fd(fds);

  if (fd_n == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  Listener *l = make_listener(name);
  if (!l){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[fd_n].ptr = l;
  fds[fd_n].flags = FILE_LISTENER;

  *fd_out = fd_n;

  inc_listener_user_cnt(l);

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_connect_listener(uint32_t *frame)
{
  char *name = (char *) frame[4];
  uint32_t *fds_out  = (uint32_t *) frame[6];
  struct region_row *rows = get_current_rows();
  if (!check_name_in_bounds(rows, (uint32_t) name)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  if (!check_in_bounds(rows, (uint32_t) fds_out, sizeof(uint32_t) * 2)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  Listener *l;
  if (!(l = find_listener(name)) || l->queue_len == CONNECTION_QUEUE_LEN){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }
  
  proc_fd *fds = get_current_fds();
  uint32_t fd_n = find_free_fd(fds);

  Channel *c_i = make_channel();
  if (!c_i){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (fd_n == GENERAL_ERROR){
    kfree(c_i);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[fd_n].flags &= ~FILE_EMPTY;
  
  uint32_t fd_m = find_free_fd(fds);
  fds[fd_n].flags |= FILE_EMPTY;
  
  Channel *c_o = make_channel();
  if (!c_o){
    kfree(c_i);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (fd_m == GENERAL_ERROR){
    kfree(c_i);
    kfree(c_o);
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[fd_n].flags = FILE_CHANNEL_READ;
  fds[fd_m].flags = FILE_CHANNEL_WRITE | FILE_NO_KILL;
  fds[fd_n].ptr = c_i;
  fds[fd_m].ptr = c_o;

  inc_channel_user_cnt(c_i, FILE_CHANNEL_READ);
  inc_channel_user_cnt(c_o, FILE_CHANNEL_WRITE);

  add_connection(l, c_o, c_i);

  wake((uint32_t) l);
  selwake();

  fds_out[0] = fd_n;
  fds_out[1] = fd_m;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t sys_accept_connection(uint32_t *frame)
{
  uint32_t fd_n = frame[4];
  uint32_t *fds_out = (uint32_t *) frame[6];
  struct region_row *rows = get_current_rows();

  if (!check_in_bounds(rows, (uint32_t) fds_out, sizeof(uint32_t) * 2)) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  if (fd_n >= MAX_FDS){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  proc_fd *fds = get_current_fds();

  if (!(fds[fd_n].flags & FILE_LISTENER) || !fds[fd_n].ptr) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  Listener *l = fds[fd_n].ptr;

  if (l->queue_len == 0){
    if (fds[fd_n].flags & FILE_NO_SLEEP){
      frame[7] = NOTHING_READ;
      return (uint32_t) frame;
    }

    return retry_syscall((Channel *)(uint32_t)l, frame, frame[7]);
  }

  uint32_t fd_a = find_free_fd(fds);
  if (fd_a == GENERAL_ERROR) {
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[fd_a].flags &= ~FILE_EMPTY;

  uint32_t fd_b = find_free_fd(fds);
  fds[fd_a].flags |= FILE_EMPTY;
  if (fd_b == GENERAL_ERROR){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  Connection c;
  if (!take_connection(l, &c)){
    frame[7] = SYSCALL_ERROR;
    return (uint32_t) frame;
  }

  fds[fd_a].ptr = c.in;
  fds[fd_a].flags = FILE_CHANNEL_READ;
  fds[fd_b].ptr = c.out;
  fds[fd_b].flags = FILE_CHANNEL_WRITE | FILE_NO_KILL;
  
  fds_out[0] = fd_a;
  fds_out[1] = fd_b;

  frame[7] = 0;
  return (uint32_t) frame;
}

static uint32_t (*syscall_table[])(uint32_t *) = {
  sys_removed,
  sys_removed,
  sys_get_ticks,
  sys_exit_curr,
  sys_removed,
  sys_yield,
  sys_removed,
  sys_removed,
  sys_read_chunk,
  sys_resolve_dir,
  sys_removed,
  sys_get_stat,
  sys_make_dir,
  sys_remove_inode,
  sys_remove_dir,
  sys_removed,
  sys_removed,
  sys_removed,
  sys_replace_inode,
  sys_make_inode,
  sys_removed,
  sys_removed,
  sys_removed,
  sys_removed,
  sys_removed,
  sys_removed,
  sys_get_epoch,
  sys_rename_inode,
  sys_append_to_inode,
  sys_link_inode,
  sys_make_symlink,
  sys_resolve_symlink,
  sys_truncate_inode,
  sys_inode_is_mountpoint,
  sys_mount_fs,
  sys_umount_fs,
  sys_halt,
  sys_get_fs_stat,
  sys_get_heap_row,
  sys_fork,
  sys_wait,
  sys_exec,
  sys_pid_alive,
  sys_get_fb_mem_info,
  sys_request_screen,
  sys_release_screen,
  sys_start_draw,
  sys_done_drawing,
  sys_create_channel,
  sys_close_fd,
  sys_dup_fd,
  sys_read_fd_chunk,
  sys_write_fd,
  sys_allow_fd_sleep,
  sys_create_key_event,
  sys_create_log_reader,
  sys_select,
  sys_write_log,
  sys_create_mouse_event,
  sys_create_shared_region,
  sys_map_shared_region,
  sys_unmap_shared_region,
  sys_release_shared_region,
  sys_register_listener,
  sys_connect_listener, 
  sys_accept_connection,
};

void syscall_init(void)
{
  idt_set_gate_type(SYSCALL_VECTOR_NUMBER, syscall_stub, 0xEE);
}

uint32_t syscall_handler(uint32_t esp)
{
  uint32_t *frame = (uint32_t *)esp;

  uint32_t eax = frame[7];
  
  int length = sizeof(syscall_table) / sizeof(syscall_table[0]);

  if(eax > length || eax < 1){
    frame[7] = SYSCALL_ERROR;
    return esp;
  }
  
  return syscall_table[eax - 1](frame);
}


