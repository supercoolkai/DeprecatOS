#ifndef WM_LAYOUT_H
#define WM_LAYOUT_H

#include <stdint.h>
#include <stdbool.h>
#include "ulib/window/window.h"

bool wm_get_rect_pos(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt, uint32_t rect_pos, windowRectangle *rect_out);

#endif
