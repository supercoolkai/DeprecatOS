#ifndef FBCONTROLLER_H
#define FBCONTROLLER_H

#define GLYPH_WIDTH 8
#define GLYPH_HEIGHT 16

#include "memory/mmap/memoryMap.h"

#define TIME_BUSY_KICK_THRESHOLD 30000
#define PROC_FB_START 0x70000000

#define HISTORY_LINES 256

typedef struct {
  unsigned char c;
  unsigned char color;
} FBChar;

typedef struct {
  uint32_t pid;
  bool mapped;

  bool busy;
  bool switch_asked;
  uint64_t finish_deadline; // NOTE: in ticks
} screen_holder;

typedef struct screen_hold_req {
  uint32_t pid;

  struct screen_hold_req *next;
} screen_hold_req;

void fb_init(MBIInfo *info);
void fb_draw_char_upd(unsigned char c, unsigned char color);
void fb_draw_string(const char *str, unsigned char color);
void fb_get_screen_dims(uint32_t *rows_out, uint32_t *cols_out);
bool fb_set_cursor(uint32_t in_row, uint32_t in_col);
bool fb_set_cursor_no_upd(uint32_t in_row, uint32_t in_col);
void fb_draw_char_no_upd(unsigned char c, unsigned char color);
void fb_draw_string_no_upd(const char *str, unsigned char color);
void fb_clear_screen(void);
void fb_scrollback(int delta);
void fb_set_scrollback(bool b);
void fb_get_cursor(uint32_t *row_out, uint32_t *col_out);
void map_fb_pages(uint32_t tree_addr);
void unmap_fb_pages(uint32_t tree_addr);
bool fb_get_mem_info(uint32_t *width_out, uint32_t *height_out, uint32_t *pitch_out, uint32_t *sub_page_off_out);
void fb_set_graphics_mode(bool b);
screen_hold_req *fb_get_request(uint32_t pid);
bool fb_request_exists(uint32_t pid);
bool fb_request_screen(uint32_t pid);
bool fb_remove_request(uint32_t pid);
bool fb_switch_holder(bool skip_kernel);
screen_holder *fb_get_holder(void);
void fb_schedule_holder(void);
bool fb_line_empty(void);
bool fb_request_switch(void);
bool fb_enforce_deadline(void);

#endif
