#include "wm/mouse/mouse.h"
#include "wm/pointer/pointer.h"
#include "wm/record/record.h"
#include "sys/syscall.h"
#include "wm/focus/focus.h"
#include <stdint.h>

static uint8_t last_buttons = 0;
static uint32_t drag_window_n = 0;
static uint32_t hover_window_n = 0;

void wm_handle_mouse_event(MouseEvent *event)
{
  wm_move_cursor(event->x, event->y);
  int16_t x;
  int16_t y;
  wm_get_cursor_pos(&x, &y);
  
  if (!last_buttons && event->buttons) {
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

  if (!event->buttons)
    drag_window_n = 0;

  last_buttons = event->buttons;

  wm_check_hover();
}

void wm_check_hover(void)
{
  if (drag_window_n)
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
  last_buttons = 0;
  drag_window_n = 0;
}
