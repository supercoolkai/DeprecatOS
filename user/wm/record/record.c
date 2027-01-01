#include "wm/record/record.h"
#include "mem/mem.h"
#include "wm/wm.h"
#include "sys/syscall.h"
#include <stddef.h>

static programRecord prog_records[MAX_PROGRAM_RECORDS] = {0};

static windowRecord win_records[MAX_WINDOW_RECORDS] = {0};
static uint32_t win_len = 0;
static uint32_t next_win_n = 1;

programRecord *wm_add_prog_record(uint32_t r_fd_n, uint32_t w_fd_n)
{
  for (uint32_t i = 0; i < MAX_PROGRAM_RECORDS; i++) {
    if (prog_records[i].used)
      continue;

    prog_records[i] = (programRecord){true, r_fd_n, w_fd_n, false};
    return &prog_records[i];
  }

  return NULL;
}

programRecord *wm_get_prog_record(uint32_t slot)
{
  if (!prog_records[slot].used)
    return NULL;

  return &prog_records[slot];
}

windowRecord *wm_add_window_record(programRecord *prog)
{
  if (win_len == MAX_WINDOW_RECORDS)
    return NULL;
  
  if (win_len > 0){
    memmove(&win_records[1], &win_records[0], win_len * sizeof(windowRecord));
    win_records[0] = (windowRecord){0};
  }
  
  win_len++;

  Window win = (Window){next_win_n++, 0, 0, 0, 0};
  windowRectangle rect = (windowRectangle){0,0,0,0};
  win_records[0] = (windowRecord){prog, win, rect, false, false};

  return &win_records[0];
}

uint32_t wm_get_window_record_count(void)
{
  return win_len;
}

windowRecord *wm_get_window_record(uint32_t slot)
{
  if (slot >= win_len)
    return NULL;

  return &win_records[slot];
}

windowRecord *wm_get_prog_window_record(programRecord *parent, uint32_t window_n)
{
  for (int i = 0; i < win_len; i++){
    if (win_records[i].parent == parent && win_records[i].window.window_n == window_n)
      return &win_records[i];
  }

  return NULL;
}

void wm_remove_window_record(windowRecord *win)
{
  if (win->window.pixel_addr != 0) {
    unmap_shared_region(win->window.pixel_addr);
  }

  uint32_t slot = win - win_records;
  if (slot < win_len - 1){
    memmove(&win_records[slot], &win_records[slot+1], (win_len - slot - 1) * sizeof(windowRecord));
  }

  win_len--;
}

void wm_remove_prog_record(programRecord *prog)
{
  for (int i = win_len - 1; i >= 0; i--) {
    if (win_records[i].parent == prog)
      wm_remove_window_record(&win_records[i]);
  }

  close_fd(prog->r_fd_n);
  close_fd(prog->w_fd_n);

  prog->used = false;
  prog->dead = true;
}

windowRecord *wm_find_window_at_point(uint32_t x, uint32_t y)
{
  for (uint32_t i = 0; i < win_len; i++) {
    uint32_t x_lo = win_records[i].rect.x;
    uint32_t x_hi = win_records[i].rect.x + win_records[i].rect.width;

    uint32_t y_lo = win_records[i].rect.y;
    uint32_t y_hi = win_records[i].rect.y + win_records[i].rect.height;

    if (x >= x_lo && x < x_hi && y >= y_lo && y < y_hi)
      return &win_records[i];
  }
  return NULL;
}

bool wm_find_point_pos_in_window(windowRecord *win, uint32_t x, uint32_t y, int32_t *rel_x, int32_t *rel_y)
{
  windowRectangle rect;
  wm_get_client_area(&win->rect, &rect);

  uint32_t x_lo = rect.x;
  uint32_t x_hi = rect.x + rect.width;

  uint32_t y_lo = rect.y;
  uint32_t y_hi = rect.y + rect.height;

  *rel_x = x - x_lo;
  *rel_y = y - y_lo;

  if (x < x_lo || x >= x_hi || y < y_lo || y >= y_hi)
    return false;

  return true;
}

void wm_send_window_to_front(windowRecord *win)
{
  uint32_t slot = win - win_records;
  if (slot == 0)
    return;

  windowRecord copy_win = *win;
  memmove(&win_records[1], &win_records[0], slot * sizeof(windowRecord));
  win_records[0] = copy_win;
}

windowRecord *wm_get_window_record_by_n(uint32_t window_n)
{
  for (int  i = 0; i < win_len; i++) {
    if (win_records[i].window.window_n == window_n)
      return &win_records[i];
  }

  return NULL;
}

bool wm_swap_window_records(uint32_t idx_a, uint32_t idx_b)
{
  if (idx_a >= win_len || idx_b >= win_len)
    return false;

  windowRecord tmp = win_records[idx_a];
  win_records[idx_a] = win_records[idx_b];
  win_records[idx_b] = tmp;

  return true;
}

uint32_t wm_get_window_record_idx(windowRecord *win)
{
  return win - win_records;
}
