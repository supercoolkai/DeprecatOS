#ifndef WM_LAYOUT_H
#define WM_LAYOUT_H

#include <stdint.h>
#include <stdbool.h>
#include "ulib/window/window.h"

#define DIRECTION_UP 0
#define DIRECTION_DOWN 1
#define DIRECTION_LEFT 2
#define DIRECTION_RIGHT 3

void wm_prep_win_cnt(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt);
bool wm_move_master_stack_split(uint32_t wanted_x, uint32_t screen_w);
bool wm_move_stack_div(uint32_t div_n, uint32_t wanted_y);
bool wm_get_rect_pos(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt, uint32_t rect_pos, windowRectangle *rect_out);
uint32_t wm_find_adj_window(uint32_t win_pos, uint32_t direction);

#endif
