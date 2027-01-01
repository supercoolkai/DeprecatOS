#include "wm/key/key.h"
#include "wm/layout/layout.h"
#include "ulib/window/window.h"
#include "wm/message/message.h"
#include "wm/focus/focus.h"
#include "wm/record/record.h"
#include "wm/launch/launch.h"
#include "sys/syscall.h"
#include "errors.h"

static bool quit_requested = false;
static bool term_requested = false;

void wm_handle_key(KeyEvent *key)
{
  if (key->mod_flags & FLAG_GOT_SCREEN || key->mod_flags &FLAG_LOST_EVENTS) {
    quit_requested = false;
    term_requested = false;
    if (key->mod_flags & FLAG_GOT_SCREEN)
      return;
  }

  if (key->code == KEY_Q && key->released)
    quit_requested = false;
  if (key->code == KEY_ENTER && key->released)
    term_requested = false;

  if ((key->mod_flags & MOD_LGUI || key->mod_flags & MOD_RGUI) && !key->released) {
    bool is_arrow = key->code == KEY_LEFT || key->code == KEY_RIGHT || key->code == KEY_UP || key->code == KEY_DOWN;
    if (is_arrow && (key->mod_flags & MOD_LSHIFT || key->mod_flags & MOD_RSHIFT)) {
      windowRecord *win = wm_get_focused_record();
      if (!win)
        return;
      uint32_t win_idx = wm_get_window_record_idx(win);
      if (key->code == KEY_LEFT){
        uint32_t adj = wm_find_adj_window(win_idx, DIRECTION_LEFT);
        if (adj == GENERAL_ERROR)
          return;
        
        wm_swap_window_records(win_idx, adj);
      }
      if (key->code == KEY_RIGHT){
        uint32_t adj = wm_find_adj_window(win_idx, DIRECTION_RIGHT);
        if (adj == GENERAL_ERROR)
          return;
        
        wm_swap_window_records(win_idx, adj);
      }
      if (key->code == KEY_UP){
        uint32_t adj = wm_find_adj_window(win_idx, DIRECTION_UP);
        if (adj == GENERAL_ERROR)
          return;
        
        wm_swap_window_records(win_idx, adj);
      }
      if (key->code == KEY_DOWN){
        uint32_t adj = wm_find_adj_window(win_idx, DIRECTION_DOWN);
        if (adj == GENERAL_ERROR)
          return;
        
        wm_swap_window_records(win_idx, adj);
      }

      set_layout_changed(true);
    }
    else if (key->code == KEY_LEFT)
      wm_step_focus(-1);
    else if (key->code == KEY_RIGHT)
      wm_step_focus(1);
    if (key->code == KEY_I){
      windowRecord *win = wm_get_focused_record();
      if (win){
        wm_send_window_to_front(win);
        set_layout_changed(true);
      }
    }
    if (key->code == KEY_Q && (key->mod_flags & MOD_LSHIFT || key->mod_flags & MOD_RSHIFT) && !quit_requested){
      windowRecord *win = wm_get_focused_record();
      if (!win)
        return;
      quit_requested = true;
      windowMessage ret_msg = (windowMessage){0};
      ret_msg.window_n = win->window.window_n;
      ret_msg.type = MESSAGE_TYPE_CLOSE_ASK;

      if (!window_send_msg(win->parent->w_fd_n, &ret_msg))
        win->parent->dead = true;
    }
    if(key->code == KEY_ENTER && !term_requested) {
      wm_start_term();
      term_requested = true;
    }
  }
  else{
    windowRecord *win = wm_get_focused_record();
    if (!win)
      return;

    windowMessage ret_msg = (windowMessage){0};
    ret_msg.window_n = win->window.window_n;
    ret_msg.type = MESSAGE_TYPE_KEY;
    ret_msg.contents.key = *key;

    if (!window_send_msg(win->parent->w_fd_n, &ret_msg))
      win->parent->dead = true;
  }
}
