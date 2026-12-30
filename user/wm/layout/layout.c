#include "wm/layout/layout.h"

bool wm_get_rect_pos(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt, uint32_t rect_pos, windowRectangle *rect_out)
{
  if (rect_pos >= win_cnt)
    return false;

  if (win_cnt == 1) {
    rect_out->x = 0;
    rect_out->y = 0;
    rect_out->width = screen_w;
    rect_out->height = screen_h;
    return true;
  }

  if (rect_pos == 0 && win_cnt > 1) {
    rect_out->x = 0;
    rect_out->y = 0;
    rect_out->width = screen_w/2;
    rect_out->height = screen_h;
    return true;
  }

  rect_out->x = screen_w/2;
  rect_out->width = screen_w - rect_out->x;
  
  uint32_t tile_cnt = win_cnt - 1;
  uint32_t tile_row = rect_pos - 1;

  rect_out->height = screen_h / tile_cnt;
  rect_out->y = tile_row * rect_out->height;

  if (rect_pos == tile_cnt) {
    rect_out->height = screen_h - rect_out->y;
  }

  return true;
}
