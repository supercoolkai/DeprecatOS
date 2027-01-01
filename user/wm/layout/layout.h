#ifndef WM_LAYOUT_H
#define WM_LAYOUT_H

#include <stdint.h>
#include <stdbool.h>
#include "ulib/window/window.h"

void wm_prep_win_cnt(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt);
bool wm_move_master_stack_split(uint32_t wanted_x, uint32_t screen_w);
bool wm_move_stack_div(uint32_t div_n, uint32_t wanted_y);
bool wm_get_rect_pos(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt, uint32_t rect_pos, windowRectangle *rect_out);

#endif
