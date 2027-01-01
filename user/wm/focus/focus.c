#include "wm/focus/focus.h"
#include "wm/message/message.h"
#include "wm/pointer/pointer.h"
#include "wm/wm.h"
#include "min/min.h"
#include "sys/syscall.h"
#include <stddef.h>

uint32_t focused_window_n = 0;
uint32_t last_focus_win_pos = 0;

windowRecord *wm_get_focused_record(void)
{
  if (!focused_window_n)
    return NULL;
  
  uint32_t win_cnt = wm_get_window_record_count();
  for (uint32_t i = 0; i < win_cnt; i++) {
    windowRecord *rec = wm_get_window_record(i);
    if (rec->window.window_n == focused_window_n)
      return rec;
  }

  return NULL;
}

uint32_t wm_get_border_color(windowRecord *win)
{
  return (win->window.window_n == focused_window_n) ? WM_FOCUSED_BORDER_COLOR : WM_BORDER_COLOR;
}

void wm_change_focus(windowRecord *win)
{
  if (win->window.window_n == focused_window_n)
    return;
  
  windowRecord *old_win = wm_get_focused_record();
  if (old_win){
    windowMessage ret_msg = (windowMessage){0};
    ret_msg.window_n = old_win->window.window_n;
    ret_msg.type = MESSAGE_TYPE_LOST_FOCUS;
    if (!window_send_msg(old_win->parent->w_fd_n, &ret_msg))
      old_win->parent->dead = true;
  }

  focused_window_n = win->window.window_n;

  for (uint32_t i = 0; i < wm_get_window_record_count(); i++) {
    if (wm_get_window_record(i)->window.window_n == focused_window_n) {
      last_focus_win_pos = i;
      break;
    }
  }

  windowMessage ret_msg = (windowMessage){0};
  ret_msg.window_n = win->window.window_n;
  ret_msg.type = MESSAGE_TYPE_FOCUS;
  if (!window_send_msg(win->parent->w_fd_n, &ret_msg))
    win->parent->dead = true;
}

void wm_change_focus_paint(windowRecord *win)
{
  if (win->window.window_n == focused_window_n)
    return;
  windowRecord *old = wm_get_focused_record();
  wm_change_focus(win);
  if (wm_is_waiting())
    return;
  if (start_drawing(false) != 1)
    return;
  wm_delete_cursor();
  wm_set_window_border(&win->rect, WM_FOCUSED_BORDER_COLOR);
  if (old){
    wm_set_window_border(&old->rect, WM_BORDER_COLOR);
  }
  wm_draw_cursor();
  wm_show(&win->rect);
  if (old)
    wm_show(&old->rect);
  done_drawing();
}

void wm_check_focus(void)
{
  windowRecord *win = NULL;
  uint32_t win_cnt = wm_get_window_record_count();
  for (uint32_t i = 0; i < win_cnt; i++) {
    windowRecord *rec = wm_get_window_record(i);
    if (rec->window.window_n == focused_window_n){
      win = rec;
      last_focus_win_pos = i;
      break;
    }
  }

  if (win_cnt == 0)
    focused_window_n = 0;

  else if (!win) {
    wm_change_focus(wm_get_window_record(min(win_cnt - 1, last_focus_win_pos)));
  }
}

void wm_step_focus(int direction)
{
  if (focused_window_n == 0)
    return;

  int change = (direction < 0) ? -1 : 1;
  int pos = 0;
  uint32_t win_cnt = wm_get_window_record_count();
  for (uint32_t i = 0; i < win_cnt; i++) {
    windowRecord *rec = wm_get_window_record(i);
    if (rec->window.window_n == focused_window_n){
      pos = i;
      break;
    }
  }
  pos += change;

  if (pos < 0)
    pos = win_cnt - 1;
  if (pos == win_cnt)
    pos = 0;

  wm_change_focus_paint(wm_get_window_record(pos));
}
