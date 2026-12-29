#include "sys/syscall.h"
#include "errors.h"
#include "ansi/ansi.h"
#include "ulib/parseAnsi/parseAnsi.h"
#include "ulib/print/print.h"
#include "strlen/strlen.h"
#include <stdint.h>

#define SYS_WRITE_CHAR 1
#define SYS_WRITE_STR 2
#define SYS_GET_TICKS 3
#define SYS_EXIT 4
#define SYS_READ_CHAR 5
#define SYS_YIELD 6
#define SYS_WRITE_CHAR_COLOR 7
#define SYS_WRITE_STR_COLOR 8
#define SYS_READ_CHUNK 9
#define SYS_RESOLVE_DIR 10
#define SYS_WRITE_STR_LEN 11
#define SYS_GET_STAT 12
#define SYS_MAKE_DIR 13
#define SYS_REMOVE_INODE 14
#define SYS_REMOVE_DIR 15
#define SYS_GET_SCREEN_DIMS 16
#define SYS_SET_CURSOR 17
#define SYS_CLEAR_SCREEN 18
#define SYS_REPLACE_INODE 19
#define SYS_MAKE_INODE 20
#define SYS_SET_CURSOR_NO_UPD 21
#define SYS_WRITE_CHAR_NO_UPD 22
#define SYS_WRITE_STR_NO_UPD 23
#define SYS_WRITE_STR_LEN_NO_UPD 24
#define SYS_SET_SCROLLBACK 25
#define SYS_GET_CURSOR 26
#define SYS_GET_EPOCH 27
#define SYS_RENAME_INODE 28
#define SYS_APPEND_TO_INODE 29
#define SYS_MAKE_LINK 30
#define SYS_MAKE_SYMLINK 31
#define SYS_RESOLVE_SYMLINK 32
#define SYS_TRUNCATE_INODE 33
#define SYS_INODE_IS_MOUNTPOINT 34
#define SYS_MOUNT_FS 35
#define SYS_UMOUNT_FS 36
#define SYS_HALT 37
#define SYS_GET_FS_STAT 38
#define SYS_GET_HEAP_ROW 39
#define SYS_FORK 40
#define SYS_WAIT 41
#define SYS_EXEC 42
#define SYS_PID_ALIVE 43
#define SYS_GET_FB_MEM_INFO 44
#define SYS_REQUEST_SCREEN 45
#define SYS_RELEASE_SCREEN 46
#define SYS_START_DRAWING 47
#define SYS_DONE_DRAWING 48
#define SYS_CREATE_CHANNEL 49
#define SYS_CLOSE_FD 50
#define SYS_DUP_FD 51
#define SYS_READ_FD_CHUNK 52
#define SYS_WRITE_FD 53
#define SYS_ALLOW_FD_SLEEP 54
#define SYS_CREATE_KEY_EVENT 55
#define SYS_CREATE_LOG_READER 56
#define SYS_SELECT 57
#define SYS_WRITE_LOG 58
#define SYS_CREATE_MOUSE_EVENT 59
#define SYS_CREATE_SHARED_REGION 60
#define SYS_MAP_SHARED_REGION 61
#define SYS_UNMAP_SHARED_REGION 62
#define SYS_RELEASE_SHARED_REGION 63
#define SYS_REGISTER_LISTENER 64
#define SYS_CONNECT_LISTENER 65
#define SYS_ACCEPT_CONNECTION 66

uint32_t write_char(char c)
{
  pappend((const uint8_t *) &c, 1);
  return 0;
}
uint32_t write_string(char *c)
{
  pappend((const uint8_t *) c, strlen(c));
  return 0;
}
uint32_t get_ticks(uint64_t *tick_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_TICKS), "b" ((uint32_t) tick_out) : "memory"
  );

  return result;
}
uint32_t exit_curr(void)
{
  pflush();
 uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_EXIT)
  );

  return result;
}
uint32_t read_char(uint32_t esc_wait)
{
  pflush();
  return read_key(esc_wait, FOREVER_SLEEP_TICK);
}
uint32_t yield(void)
{
 uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_YIELD)
  );

  return result;
}

uint32_t write_char_color(char c, unsigned char color)
{
  const char *ansi = get_fb_color_ansi(color);
  pappend(ansi, strlen(ansi));
  pappend((const char *) &c, 1);
  pappend(ANSI_RESET, strlen(ANSI_RESET));

  return 0;
}
uint32_t write_string_color(char *c, unsigned char color)
{
  const char *ansi = get_fb_color_ansi(color);
  pappend(ansi, strlen(ansi));
  pappend((const char *) c, strlen(c));
  pappend(ANSI_RESET, strlen(ANSI_RESET));

  return 0;
}
uint32_t read_chunk(uint32_t fs, uint32_t inode_n, uint32_t chunk_num, uint32_t *buf)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_READ_CHUNK), "b" (inode_n), "d" (chunk_num), "c" ((uint32_t) buf), "D" (fs): "memory"
  );

  return result;
}
uint32_t resolve_dir(const char *c, uint32_t *fs_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_RESOLVE_DIR), "b" ((uint32_t) c), "d" ((uint32_t) fs_out): "memory"
  );

  return result;
}

uint32_t write_string_len(const char *buf, uint32_t len)
{
  pappend((const uint8_t *) buf, len);
  return 0;
}

uint32_t get_stat(uint32_t fs, uint32_t inode_n, uint32_t *buf)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_STAT), "b" (inode_n), "c" ((uint32_t) buf), "D" (fs): "memory"
  );

  return result;
}

uint32_t mkdir(uint32_t fs, uint32_t inode_n, const char *name, uint32_t *fs_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MAKE_DIR), "b" (inode_n), "c" ((uint32_t) name), "D" (fs), "d" ((uint32_t) fs_out): "memory"
  );

  return result;
}

uint32_t rm_inode(uint32_t fs, uint32_t inode_n, const char *name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_REMOVE_INODE), "b" (inode_n), "c" ((uint32_t) name), "D" (fs): "memory"
  );

  return result;
}

uint32_t rm_dir(uint32_t fs, uint32_t inode_n, const char *name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_REMOVE_DIR), "b" (inode_n), "c" ((uint32_t) name), "D" (fs): "memory"
  );

  return result;
}

uint32_t get_screen_dims(uint32_t *row_out, uint32_t *col_out)
{
  pappend(ESC_PREFIX "[18t", 5);
  pflush();

  uint64_t deadline;
  get_ticks(&deadline);
  deadline += 1000;
  uint32_t ret_val = handle_size_cursor(SIZE_READ, deadline, 50, row_out, col_out);
  if (ret_val == GENERAL_ERROR){
    *row_out = 25;
    *col_out = 80;
    return SYSCALL_ERROR;
  }
  

  return 0;
}

uint32_t set_cursor(uint32_t row, uint32_t col)
{
  uint8_t buf[32] = {ESC_PREFIX[0], '['};
  uint32_t buf_idx = 2;
  
  uint8_t row_digits[11];
  uint32_t row_len = uint32_to_digits(row+1, row_digits);

  for (uint32_t i = 0; i < row_len; i++) {
    buf[buf_idx++] = row_digits[i];
  }
  
  buf[buf_idx++] = ';';

  uint8_t col_digits[11];
  uint32_t col_len = uint32_to_digits(col+1, col_digits);

  for (uint32_t i = 0; i < col_len; i++) {
    buf[buf_idx++] = col_digits[i];
  }

  buf[buf_idx++] = 'H';

  pappend((const char *) buf, buf_idx);

  return 0;
}

uint32_t clear_screen(void)
{
  pappend(ESC_PREFIX "[2J" ESC_PREFIX "[H", 7);
  return 0;
}

uint32_t fsave(uint32_t fs, uint32_t inode_n, uint16_t *buf, uint32_t f_size)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_REPLACE_INODE), "b" (inode_n), "d" (f_size), "c" ((uint32_t) buf), "D" (fs): "memory"
  );

  return result;
}

uint32_t touch(uint32_t fs, uint32_t inode_n, const char *name, uint32_t *fs_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MAKE_INODE), "b" (inode_n), "c" ((uint32_t) name), "D" (fs), "d" ((uint32_t) fs_out): "memory"
  );

  return result;
}

uint32_t set_cursor_no_upd(uint32_t row, uint32_t col)
{
  return set_cursor(row, col);
}

uint32_t write_char_no_upd(char c)
{
  return write_char(c);
}

uint32_t write_string_no_upd(char *c)
{
  return write_string(c);
}

uint32_t write_string_len_no_upd(const char *buf, uint32_t len)
{
  return write_string_len(buf, len);
}

uint32_t set_scrollback(bool v)
{
  return 0;
}

uint32_t get_cursor(uint32_t *row, uint32_t *col)
{
  pappend(ESC_PREFIX "[6n", 4);
  pflush();
  uint64_t deadline;
  get_ticks(&deadline);
  deadline += 1000;
  uint32_t ret_val = handle_size_cursor(CURSOR_READ, deadline, 50, row, col);
  if (ret_val == GENERAL_ERROR){
    *row = 0;
    *col = 0;
    return SYSCALL_ERROR;
  }
  
  return ret_val;
}
uint32_t get_epoch(uint64_t *epoch_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_EPOCH), "b" ((uint32_t) epoch_out) : "memory"
  );

  return result;
}

uint32_t fmove(uint32_t fs, uint32_t old_parent_n, uint32_t new_parent_n, const char *old_name, const char *new_name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_RENAME_INODE), "b" (old_parent_n), "d" (new_parent_n), "c" ((uint32_t) old_name), "S" ((uint32_t) new_name), "D" (fs) : "memory"
  );

  return result;
}

uint32_t fappend(uint32_t fs, uint32_t inode_n, uint16_t *buf, uint32_t f_size)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_APPEND_TO_INODE), "b" (inode_n), "d" (f_size), "c" ((uint32_t) buf), "D" (fs): "memory"
  );

  return result;
}

uint32_t lmake_hard(uint32_t fs, uint32_t inode_n, uint32_t parent_fs, uint32_t parent_n, const char *name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MAKE_LINK), "b" (inode_n), "d" (parent_n), "c" ((uint32_t) name), "D" (fs), "S" (parent_fs): "memory"
  );

  return result;
}

uint32_t lmake_sym(uint32_t fs, uint32_t parent_n, const char *name, const char *target)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MAKE_SYMLINK), "b" (parent_n), "d" ((uint32_t) name), "c" ((uint32_t) target), "D" (fs): "memory"
  );

  return result;
}

uint32_t resolve_symlink(const char *c, uint32_t *fs_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_RESOLVE_SYMLINK), "b" ((uint32_t) c), "d" ((uint32_t) fs_out): "memory"
  );

  return result;
}

uint32_t ftrunc(uint32_t fs, uint32_t inode_n, uint32_t new_size)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_TRUNCATE_INODE), "b" (inode_n), "c" (new_size), "D" (fs) : "memory"
  );

  return result;
}

uint32_t is_mountpoint(uint32_t fs, uint32_t inode_n)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_INODE_IS_MOUNTPOINT), "b" (fs), "c" (inode_n) : "memory"
  );

  return result;
}

uint32_t mount(const char *name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MOUNT_FS), "b" ((uint32_t) name) : "memory"
  );

  return result;
}

uint32_t umount(const char *name)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_UMOUNT_FS), "b" ((uint32_t) name) : "memory"
  );

  return result;
}

uint32_t halt(void)
{
  pflush();
 uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_HALT)
  );

  return result;
}

uint32_t get_fs_stat(uint32_t fs, struct fs_row *fs_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_FS_STAT), "b" (fs), "c" ((uint32_t) fs_out) : "memory"
  );

  return result;
}

uint32_t get_heap_row(struct region_row *row_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_HEAP_ROW), "b" ((uint32_t) row_out)
  );
  return result;
}

uint32_t fork(void)
{
  pflush();
  uint32_t  result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_FORK)
  );
  return result;
}

uint32_t wait(uint32_t pid)
{
  pflush();
  uint32_t  result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_WAIT), "b" (pid)
  );
  return result;
}

uint32_t exec(const char *path, char **args, uint32_t args_len)
{
  pflush();
  uint32_t  result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_EXEC), "b" ((uint32_t) path), "d" ((uint32_t) args), "c" (args_len)
  );
  return result;
}

uint32_t pid_alive(uint32_t pid)
{
  uint32_t  result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_PID_ALIVE), "b" (pid)
  );
  return result;
}

uint32_t get_fb_mem_info(struct fb_mem_info *info_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_GET_FB_MEM_INFO), "b" ((uint32_t) info_out): "memory"
  );
  return result;
}

uint32_t request_screen(void)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_REQUEST_SCREEN)
  );
  return result;
}

uint32_t release_screen(void)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_RELEASE_SCREEN)
  );
  return result;
}

uint32_t start_drawing(bool wait)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_START_DRAWING), "b" ((uint32_t) wait)
  );
  return result;
}

uint32_t done_drawing(void)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_DONE_DRAWING)
  );
  return result;
}

uint32_t create_channel(uint32_t *fds_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CREATE_CHANNEL), "b" ((uint32_t) fds_out): "memory"
  );
  return result;
}

uint32_t close_fd(uint32_t n)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CLOSE_FD), "b" (n)
  );
  return result;
}

uint32_t dup_fd(uint32_t a, uint32_t n)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_DUP_FD), "b" (a), "c" (n)
  );
  return result;
}

uint32_t read_fd_chunk(uint32_t fd, uint8_t *buf, uint32_t len)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_READ_FD_CHUNK), "b" (fd), "c" ((uint32_t) buf), "d" (len): "memory"
  );
  return result;
}

uint32_t write_fd(uint32_t fd, const uint8_t *buf, uint32_t len)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_WRITE_FD), "b" (fd), "c" ((uint32_t) buf), "d" (len): "memory"
  );
  return result;
}

uint32_t allow_fd_sleep(uint32_t fd, bool sleep)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_ALLOW_FD_SLEEP), "b" (fd), "c" ((uint32_t) sleep)
  );
  return result;
}

uint32_t create_key_event(uint32_t *fd_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CREATE_KEY_EVENT), "b" ((uint32_t) fd_out): "memory"
  );
  return result;
}

uint32_t create_log_reader(uint32_t *fd_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CREATE_LOG_READER), "b" ((uint32_t) fd_out): "memory"
  );
  return result;
}

uint32_t select(uint32_t *r_bitmap, uint32_t *w_bitmap, uint64_t *deadline)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_SELECT), "b" ((uint32_t) r_bitmap), "c" ((uint32_t) deadline), "d" ((uint32_t) w_bitmap): "memory"
  );
  return result;
}

uint32_t write_log(const char *str, uint32_t len)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_WRITE_LOG), "b" ((uint32_t) str), "c" (len): "memory"
  );
  return result;
}
uint32_t read_char_deadline(uint32_t esc_wait, uint64_t deadline)
{
  pflush();
  return read_key(esc_wait, deadline);
}

uint32_t create_mouse_event(uint32_t *fd_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CREATE_MOUSE_EVENT), "b" ((uint32_t) fd_out): "memory"
  );
  return result;
}

uint32_t create_shared_region(uint32_t sz)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CREATE_SHARED_REGION), "b" (sz)
  );
  return result;
}

uint32_t map_shared_region(uint32_t id, uint32_t *sz_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_MAP_SHARED_REGION), "b" (id), "c" ((uint32_t) sz_out): "memory"
  );
  return result;
}

uint32_t unmap_shared_region(uint32_t addr)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_UNMAP_SHARED_REGION), "b" (addr)
  );
  return result;
}

uint32_t release_shared_region(uint32_t id)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_RELEASE_SHARED_REGION), "b" (id)
  );
  return result;
}

uint32_t register_listener(char *name, uint32_t *fd_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_REGISTER_LISTENER), "b" ((uint32_t) name), "c" ((uint32_t) fd_out) : "memory"
  );
  return result;
}

uint32_t connect_listener(char *name, uint32_t *fds_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_CONNECT_LISTENER), "b" ((uint32_t) name), "c" ((uint32_t) fds_out) : "memory"
  );
  return result;
}

uint32_t accept_connection(uint32_t fd_n, uint32_t *fds_out)
{
  uint32_t result;
  __asm__ volatile (
    "int $0x80"
    : "=a" (result)
    : "a" (SYS_ACCEPT_CONNECTION), "b" (fd_n), "c" ((uint32_t) fds_out) : "memory"
  );
  return result;
}
