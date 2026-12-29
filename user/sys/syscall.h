#ifndef SYSCALL_H
#define SYSCALL_H
#include "userland/syscall/syscallController.h"
#include "memory/boundaries/boundaries.h"
#include <stdint.h>

#define FOREVER_SLEEP_TICK (uint64_t) -1

// fd stuff
#define FD_IN 0
#define FD_OUT 1

uint32_t write_char(char c);
uint32_t write_string(char *c);
uint32_t get_ticks(uint64_t *tick_out);
uint32_t exit_curr(void);
uint32_t read_char(uint32_t esc_wait);
uint32_t yield(void);
uint32_t write_char_color(char c, unsigned char color);
uint32_t write_string_color(char *c, unsigned char color);
uint32_t read_chunk(uint32_t fs, uint32_t inode_n, uint32_t chunk_num, uint32_t *buf);
uint32_t resolve_dir(const char *c, uint32_t *fs_out);
uint32_t write_string_len(const char *buf, uint32_t len);
uint32_t get_stat(uint32_t fs, uint32_t inode_n, uint32_t *buf);
uint32_t mkdir(uint32_t fs, uint32_t inode_n, const char *name, uint32_t *fs_out);
uint32_t rm_inode(uint32_t fs, uint32_t inode_n, const char *name);
uint32_t rm_dir(uint32_t fs, uint32_t inode_n, const char *name);
uint32_t clear_screen(void);
uint32_t set_cursor(uint32_t row, uint32_t col);
uint32_t get_screen_dims(uint32_t *row_out, uint32_t *col_out);
uint32_t fsave(uint32_t fs, uint32_t inode_n, uint16_t *buf, uint32_t f_size);
uint32_t touch(uint32_t fs, uint32_t inode_n, const char *name, uint32_t *fs_out);
uint32_t set_cursor_no_upd(uint32_t row, uint32_t col);
uint32_t write_char_no_upd(char c);
uint32_t write_string_no_upd(char *c);
uint32_t write_string_len_no_upd(const char *buf, uint32_t len);
uint32_t set_scrollback(bool v);
uint32_t get_cursor(uint32_t *row, uint32_t *col);
uint32_t get_epoch(uint64_t *epoch_out);
uint32_t fmove(uint32_t fs, uint32_t old_parent_n, uint32_t new_parent_n, const char *old_name, const char *new_name);
uint32_t fappend(uint32_t fs, uint32_t inode_n, uint16_t *buf, uint32_t f_size);
uint32_t lmake_hard(uint32_t fs, uint32_t inode_n, uint32_t parent_fs, uint32_t parent_n, const char *name);
uint32_t lmake_sym(uint32_t fs, uint32_t parent_n, const char *name, const char *target);
uint32_t resolve_symlink(const char *c, uint32_t *fs_out);
uint32_t ftrunc(uint32_t fs, uint32_t inode_n, uint32_t new_size);
uint32_t is_mountpoint(uint32_t fs, uint32_t inode_n);
uint32_t mount(const char *name);
uint32_t umount(const char *name);
uint32_t halt(void);
uint32_t get_fs_stat(uint32_t fs, struct fs_row *fs_out);
uint32_t get_heap_row(struct region_row *row_out);
uint32_t fork(void);
uint32_t wait(uint32_t pid);
uint32_t exec(const char *path, char **args, uint32_t args_len);
uint32_t pid_alive(uint32_t pid);
uint32_t get_fb_mem_info(struct fb_mem_info *info_out);
uint32_t request_screen(void);
uint32_t release_screen(void);
uint32_t start_drawing(bool wait);
uint32_t done_drawing(void);
uint32_t create_channel(uint32_t *fds_out);
uint32_t close_fd(uint32_t n);
uint32_t dup_fd(uint32_t a, uint32_t n);
uint32_t read_fd_chunk(uint32_t fd, uint8_t *buf, uint32_t len);
uint32_t write_fd(uint32_t fd, const uint8_t *buf, uint32_t len);
uint32_t allow_fd_sleep(uint32_t fd, bool sleep);
uint32_t create_key_event(uint32_t *fd_out);
uint32_t create_log_reader(uint32_t *fd_out);
uint32_t select(uint32_t *r_bitmap, uint32_t *w_bitmap, uint64_t *deadline);
uint32_t write_log(const char *str, uint32_t len);
uint32_t read_char_deadline(uint32_t esc_wait, uint64_t deadline);
uint32_t create_mouse_event(uint32_t *fd_out);
uint32_t create_shared_region(uint32_t sz);
uint32_t map_shared_region(uint32_t id, uint32_t *sz_out);
uint32_t unmap_shared_region(uint32_t addr);
uint32_t release_shared_region(uint32_t id);
uint32_t register_listener(char *name, uint32_t *fd_out);
uint32_t connect_listener(char *name, uint32_t *fds_out);
uint32_t accept_connection(uint32_t fd_n, uint32_t *fds_out);


#endif
