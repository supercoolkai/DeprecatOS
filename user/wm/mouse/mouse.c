#include "wm/mouse/mouse.h"
#include "wm/layout/layout.h"
#include "wm/wm.h"
#include "wm/message/message.h"
#include "wm/pointer/pointer.h"
#include "wm/record/record.h"
#include "sys/syscall.h"
#include "wm/focus/focus.h"
#include <stdint.h>

static uint8_t last_buttons = 0;
static uint32_t drag_window_n = 0;
static uint32_t hover_window_n = 0;

static bool split_held;
static int32_t stack_div_held = -1; // -1 = no stack div held
static int32_t grab_dist_x;
static int32_t grab_dist_y;
static uint32_t grab_win_cnt;

static bool find_div_at_point(int32_t x, int32_t y)
{
  uint32_t win_cnt = wm_get_window_record_count();
  if (win_cnt < 2)
    return false;
  
  windowRecord *master_win = wm_get_window_record(0);
  int32_t split_x = master_win->rect.width;
  
  bool found = false;

  if (split_x - x >= -6 && split_x - x <= 6){
    split_held = true;
    grab_dist_x = split_x - x;
    found = true;
  }
  for (int i = 0; x >= split_x - 6 && i < win_cnt - 2; i++) {
    windowRecord *win = wm_get_window_record(i + 2);
    int32_t div_y = win->rect.y;

    if (div_y - y >= -6 && div_y - y <= 6){
      found = true;
      stack_div_held = i;
      grab_dist_y = div_y - y;
      break;
    }
  }
  if (found)
    grab_win_cnt = win_cnt;

  return found;
}

static void move_held_divs(int32_t x, int32_t y)
{
  if (wm_get_window_record_count() != grab_win_cnt){
    split_held = false;
    stack_div_held = -1;
    return;
  }
    
  uint32_t screen_w;
  uint32_t screen_h;

  wm_get_screen_size(&screen_w, &screen_h);
  
  bool good = false;
  if (split_held){
    int32_t wanted_x = x + grab_dist_x;
    if (wanted_x < 0)
      wanted_x = 0;
    good = wm_move_master_stack_split(wanted_x, screen_w);
  }
  if (stack_div_held >= 0) {
    int32_t wanted_y = y + grab_dist_y;
    if (wanted_y < 0)
      wanted_y = 0;
    good |= wm_move_stack_div(stack_div_held, wanted_y);
  }

  if (good)
    set_layout_changed(true);
}

void wm_handle_mouse_event(MouseEvent *event)
{
  wm_move_cursor(event->x, event->y);
  int16_t x;
  int16_t y;
  wm_get_cursor_pos(&x, &y);
  
  if (!last_buttons && event->buttons && !find_div_at_point(x, y)) {
    windowRecord *win = wm_find_window_at_point(x, y);
    if (win) {
      wm_change_focus_paint(win);
      int32_t rel_x;
      int32_t rel_y;
      if (wm_find_point_pos_in_window(win, x, y, &rel_x, &rel_y)){
        drag_window_n = win->window.window_n;
      }
    }
  }

  if (split_held || stack_div_held >= 0) {
    move_held_divs(x, y);
  }

  if (drag_window_n) {
    windowRecord *win = wm_get_window_record_by_n(drag_window_n);
    if (win){
      int32_t rel_x;
      int32_t rel_y;
      wm_find_point_pos_in_window(win, x, y, &rel_x, &rel_y);

      windowMessage ret_msg = (windowMessage){0};
      ret_msg.window_n = win->window.window_n;
      ret_msg.type = MESSAGE_TYPE_MOUSE;
      ret_msg.contents.mouse.x = rel_x;
      ret_msg.contents.mouse.y = rel_y;
      ret_msg.contents.mouse.wheel = event->wheel_diff;
      ret_msg.contents.mouse.mod_flags = event->mod_flags;
      ret_msg.contents.mouse.buttons = event->buttons;
      if (!window_send_msg(win->parent->w_fd_n, &ret_msg))
        win->parent->dead = true;
    }
  }
  else if (!event->buttons && !last_buttons) {
    windowRecord *win = wm_find_window_at_point(x, y);
    if (win){
      int32_t rel_x;
      int32_t rel_y;
      if (wm_find_point_pos_in_window(win, x, y, &rel_x, &rel_y) && (event->wheel_diff != 0 || win->requests_all_mouse_movement)){
        windowMessage ret_msg = (windowMessage){0};
        ret_msg.window_n = win->window.window_n;
        ret_msg.type = MESSAGE_TYPE_MOUSE;
        ret_msg.contents.mouse.x = rel_x;
        ret_msg.contents.mouse.y = rel_y;
        ret_msg.contents.mouse.wheel = event->wheel_diff;
        ret_msg.contents.mouse.mod_flags = event->mod_flags;
        ret_msg.contents.mouse.buttons = event->buttons;
        if (!window_send_msg(win->parent->w_fd_n, &ret_msg))
          win->parent->dead = true;
      }
    }
  }

  if (!event->buttons){
    split_held = false;
    stack_div_held = -1;
    drag_window_n = 0;
  }

  last_buttons = event->buttons;

  wm_check_hover();
}

void wm_check_hover(void)
{
  if (drag_window_n || split_held || stack_div_held >= 0)
    return;

  int16_t x;
  int16_t y;
  wm_get_cursor_pos(&x, &y);
  
  uint32_t new_n = 0;

  int32_t rel_x;
  int32_t rel_y;

  windowRecord *win = wm_find_window_at_point(x, y);
  if (win && win->requests_all_mouse_movement && wm_find_point_pos_in_window(win, x, y, &rel_x, &rel_y)) {
    new_n = win->window.window_n;
  }

  if (new_n == hover_window_n)
    return;

  windowRecord *old_hover = wm_get_window_record_by_n(hover_window_n);
  if (old_hover) {
    windowMessage ret_msg = (windowMessage){0};
    ret_msg.window_n = old_hover->window.window_n;
    ret_msg.type = MESSAGE_TYPE_MOUSE_LEFT;
    if (!window_send_msg(old_hover->parent->w_fd_n, &ret_msg))
      old_hover->parent->dead = true;
  }
  hover_window_n = new_n;
}

void wm_reset_mouse_info(void)
{
  split_held = false;
  stack_div_held = -1;
  last_buttons = 0;
  drag_window_n = 0;
}
