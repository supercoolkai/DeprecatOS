#ifndef WM_RECORD_H
#define WM_RECORD_H

#include <stdint.h>
#include <stdbool.h>

#include "ulib/window/window.h"

#define MAX_PROGRAM_RECORDS 16
#define MAX_WINDOW_RECORDS 16

typedef struct {
  bool used;
  uint32_t r_fd_n;
  uint32_t w_fd_n;

  bool dead;
} programRecord;

typedef struct {
  programRecord *parent;

  Window window;
  windowRectangle rect;

  bool owes_copy;
  bool requests_all_mouse_movement;

  uint32_t last_width;
  uint32_t last_height;
  bool last_size_unanswered;

  bool gave_up; // for waiting
} windowRecord;

programRecord *wm_add_prog_record(uint32_t r_fd_n, uint32_t w_fd_n);
programRecord *wm_get_prog_record(uint32_t slot);
void wm_remove_prog_record(programRecord *prog);
windowRecord *wm_add_window_record(programRecord *prog);
uint32_t wm_get_window_record_count(void);
windowRecord *wm_get_window_record(uint32_t slot);
windowRecord *wm_get_prog_window_record(programRecord *parent, uint32_t window_n);
void wm_remove_window_record(windowRecord *win);
windowRecord *wm_find_window_at_point(uint32_t x, uint32_t y);
bool wm_find_point_pos_in_window(windowRecord *win, uint32_t x, uint32_t y, int32_t *rel_x, int32_t *rel_y);
void wm_send_window_to_front(windowRecord *win);
windowRecord *wm_get_window_record_by_n(uint32_t window_n);
bool wm_swap_window_records(uint32_t idx_a, uint32_t idx_b);
uint32_t wm_get_window_record_idx(windowRecord *win);

#endif
