#include "wm/layout/layout.h"
#include "wm/record/record.h"
#include "errors.h"

static uint32_t split_x; // NOTE: basically intersection between master and stack
static uint32_t stack_heights[MAX_WINDOW_RECORDS-1];
static uint32_t stack_win_cnt;

void wm_prep_win_cnt(uint32_t screen_w, uint32_t screen_h, uint32_t win_cnt)
{
  if (split_x == 0)
    split_x = screen_w / 2;
  if (win_cnt > 1 && stack_win_cnt != win_cnt - 1){
    uint32_t sum = 0;
    for (uint32_t i = 0; i < win_cnt - 2; i++) {
      stack_heights[i] = screen_h / (win_cnt-1);
      sum += stack_heights[i];
    }
    stack_heights[win_cnt-2] = screen_h - sum;
    stack_win_cnt = win_cnt - 1;
  }
  if (win_cnt < 2)
    stack_win_cnt = 0;
}

bool wm_move_master_stack_split(uint32_t wanted_x, uint32_t screen_w)
{
  if (wanted_x < 25)
    wanted_x = 25;
  if (wanted_x > screen_w - 25)
    wanted_x = screen_w - 25;
  uint32_t old = split_x;
  split_x = wanted_x;
  
  return old != split_x;
}

bool wm_move_stack_div(uint32_t div_n, uint32_t wanted_y)
{
  if (div_n + 1 >= stack_win_cnt)
    return false;
  uint32_t old_bottom = stack_heights[div_n + 1];
  uint32_t old_top = stack_heights[div_n];

  uint32_t upper_top = 0;
  for (uint32_t i= 0; i < div_n; i++)
    upper_top+=stack_heights[i];
  
  uint32_t lower_bottom = upper_top + old_bottom + old_top;

  if (wanted_y > lower_bottom - 25)
    wanted_y = lower_bottom - 25;
  if (wanted_y < upper_top + 25)
    wanted_y = upper_top + 25;

  stack_heights[div_n] = wanted_y - upper_top;
  stack_heights[div_n + 1] = lower_bottom - wanted_y;

  return old_bottom != stack_heights[div_n + 1] || old_top != stack_heights[div_n];
}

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
    rect_out->width = split_x;
    rect_out->height = screen_h;
    return true;
  }

  rect_out->x = split_x;
  rect_out->width = screen_w - rect_out->x;
  
  uint32_t tile_row = rect_pos - 1;

  rect_out->height = stack_heights[tile_row];
  uint32_t sum = 0;
  for (uint32_t i = 0; i < tile_row; i++) 
    sum+=stack_heights[i];
  
  rect_out->y = sum;

  return true;
}

uint32_t wm_find_adj_window(uint32_t win_pos, uint32_t direction)
{
  uint32_t win_cnt = wm_get_window_record_count();
  if (win_cnt < 2)
    return GENERAL_ERROR;

  static uint32_t last_stack_place = 1;

  if (last_stack_place >= win_cnt)
    last_stack_place = win_cnt - 1;

  if (win_pos == 0) { // master
    if (direction != DIRECTION_RIGHT)
      return GENERAL_ERROR;

    return last_stack_place;
  }

  // stack

  if (direction == DIRECTION_LEFT){
    last_stack_place = win_pos;
    return 0;
  }

  if (direction == DIRECTION_UP && win_pos > 1){
    return win_pos - 1;
  }

  if (direction == DIRECTION_DOWN && win_pos < win_cnt - 1)
    return win_pos + 1;

  return GENERAL_ERROR;
}
