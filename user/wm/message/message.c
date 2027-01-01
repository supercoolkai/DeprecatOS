#include "wm/message/message.h"
#include "wm/mouse/mouse.h"
#include "wm/pointer/pointer.h"
#include "wm/focus/focus.h"
#include "wm/layout/layout.h"
#include "wm/wm.h"
#include "errors.h"
#include "sys/syscall.h"

static bool layout_changed = false;
static bool waiting;
static uint64_t deadline;

static void handle_open(programRecord *prog);
static void handle_mem(programRecord *prog, windowMessage *msg);
static void handle_drew(programRecord *prog, windowMessage *msg);
static void handle_close(programRecord *prog, windowMessage *msg);
static void handle_mouse_movement_req(programRecord *prog, windowMessage *msg);


void read_prog(programRecord *record)
{
  windowMessage msg;
  uint32_t result = window_read_msg(record->r_fd_n, &msg);
  if (result == NOTHING_READ)
    return;
  else if (result == sizeof(windowMessage)) {
    switch (msg.type) {
      case MESSAGE_TYPE_OPEN:
        handle_open(record);
        break;
      case MESSAGE_TYPE_MEM:
        handle_mem(record, &msg);
        break;
      case MESSAGE_TYPE_DREW:
        handle_drew(record, &msg);
        break;
      case MESSAGE_TYPE_CLOSE:
        handle_close(record, &msg);
        break;
      case MESSAGE_TYPE_TAKE_ALL_MOUSE_MOVEMENT:
        handle_mouse_movement_req(record, &msg);
    }
  }
  else{
    record->dead = true;
  }
}

static void send_due_dims(windowRecord *win)
{
  if (win->last_size_unanswered)
    return;

  windowRectangle client;
  wm_get_client_area(&win->rect, &client);

  if (client.width == win->last_width && client.height == win->last_height)
    return;

  windowMessage msg = (windowMessage) {0};
  msg.window_n = win->window.window_n;
  msg.type = MESSAGE_TYPE_SZ;
  msg.contents.sz.width = client.width;
  msg.contents.sz.height = client.height;
  if (!window_send_msg(win->parent->w_fd_n, &msg))
    win->parent->dead = true;

  win->last_width = client.width;
  win->last_height = client.height;
  win->last_size_unanswered = true;
}

static void send_copied(programRecord *prog, windowRecord *win)
{
  if (win->owes_copy){
    windowMessage ret_msg = (windowMessage){0};
    ret_msg.window_n = win->window.window_n;
    ret_msg.type = MESSAGE_TYPE_COPIED;
    if (!window_send_msg(prog->w_fd_n, &ret_msg))
      prog->dead = true;

    win->owes_copy = false;
  }
}

static void handle_mouse_movement_req(programRecord *prog, windowMessage *msg)
{
  windowRecord *win = wm_get_prog_window_record(prog, msg->window_n);
  if (!win)
    return;
  win->requests_all_mouse_movement = true;
}

static void handle_open(programRecord *prog)
{
  windowRecord *record = wm_add_window_record(prog);
  if (!record){
    windowMessage msg = (windowMessage){0};
    msg.type = MESSAGE_TYPE_OPENED;
    if (!window_send_msg(prog->w_fd_n, &msg))
      prog->dead = true;
  }
  else{
    layout_changed = true;
  }
}

static void handle_mem(programRecord *prog, windowMessage *msg)
{
  windowRecord *win = wm_get_prog_window_record(prog, msg->window_n);
  if (!win)
    return;

  
  uint32_t w = msg->contents.mem.width;
  uint32_t h = msg->contents.mem.height;
  if (w == 0 || h == 0 || w > 0xFFFFFFFF / 4 / h){
    prog->dead = true;
    return;
  }
  
  win->gave_up = false;
  win->last_size_unanswered = false;
  send_due_dims(win);
  
  uint32_t sz;
  uint32_t map_result = map_shared_region(msg->contents.mem.id, &sz);
  if (map_result == SYSCALL_ERROR)
    return;
  if (sz < w * h * 4) {
    unmap_shared_region(map_result);
    prog->dead = true;
    return;
  }

  if (win->window.pixel_addr)
    unmap_shared_region(win->window.pixel_addr);

  win->window.pixel_addr = map_result;
  win->window.width = w;
  win->window.height = h;
  win->window.id = msg->contents.mem.id;
  win->owes_copy = true;

  if (!waiting){
    if (start_drawing(false) != 1)
      return;
    wm_delete_cursor();
    wm_paint_window(&win->rect, &win->window, wm_get_border_color(win));
    wm_draw_cursor();
    wm_show(&win->rect);
    done_drawing();
  }
  
  send_copied(prog, win);
}

static void handle_drew(programRecord *prog, windowMessage *msg)
{
  windowRecord *win = wm_get_prog_window_record(prog, msg->window_n);
  if (!win || !win->window.pixel_addr)
    return;

  win->owes_copy = true;

  if (!waiting){
    if (start_drawing(false) != 1)
      return;
    wm_delete_cursor();
    wm_paint_window_portion(&win->rect, &win->window, &msg->contents.rect);
    wm_draw_cursor();
    wm_show(&win->rect);
    done_drawing();
  }
  
  send_copied(prog, win);
}

static void handle_close(programRecord *prog, windowMessage *msg)
{
  windowRecord *win = wm_get_prog_window_record(prog, msg->window_n);
  if (!win)
    return;

  wm_remove_window_record(win);

  layout_changed = true;
}

static void upd_layout(void)
{
  uint32_t w;
  uint32_t h;
  wm_get_screen_size(&w, &h);

  uint32_t win_cnt = wm_get_window_record_count();
  wm_prep_win_cnt(w, h, win_cnt);

  for (uint32_t i = 0; i < win_cnt; i++) {
    windowRecord *win = wm_get_window_record(i);
    windowRectangle rect; 
    wm_get_rect_pos(w, h, win_cnt, i, &rect);

    windowMessage msg = (windowMessage){0};
    programRecord *prog = win->parent;
    if (win->rect.width == 0){
      msg.type = MESSAGE_TYPE_OPENED;
      msg.window_n = win->window.window_n;
      windowRectangle client;
      wm_get_client_area(&rect, &client);

      msg.contents.sz.width = client.width;
      msg.contents.sz.height = client.height;
      if (!window_send_msg(prog->w_fd_n, &msg))
        prog->dead = true;
      win->last_height = client.height;
      win->last_width = client.width;
      win->last_size_unanswered = true;
      if (i == 0)
        wm_change_focus(win);
    }
    else if (win->rect.width != rect.width || win->rect.height != rect.height){
      win->rect = rect;
      send_due_dims(win);
    }

    win->rect = rect;
  }
}

void repaint_all(void)
{
  if (start_drawing(false) != 1)
    return;
  wm_delete_cursor();
  
  uint32_t w;
  uint32_t h;
  wm_get_screen_size(&w, &h);

  uint32_t win_cnt = wm_get_window_record_count();
  if (win_cnt == 0){
    windowRectangle area;
    area.width = w;
    area.height = h;
    area.x = 0;
    area.y = 0;
    wm_fill_rect(&area, WM_BACKGROUND_COLOR);
  }
  else{
    for (uint32_t i = 0; i < win_cnt; i++) {
      windowRecord *win = wm_get_window_record(i);
      if (win->rect.width == 0)
        continue;
      wm_paint_window(&win->rect, &win->window, wm_get_border_color(win));
      send_copied(win->parent, win);
    }
  }
  
  windowRectangle rect = (windowRectangle) {0,0, w, h};
  wm_draw_cursor();
  wm_show(&rect);
  done_drawing();
}

void settle(void)
{
  while (true) {
    for (uint32_t i = 0; i < MAX_PROGRAM_RECORDS; i++) {
      programRecord *prog = wm_get_prog_record(i);
      if (!prog) continue;
      if (prog->dead){
        wm_remove_prog_record(prog);
        layout_changed=  true;
      }
    }

    if (waiting) {
      uint64_t curr_tick = 0;

      uint32_t win_cnt = wm_get_window_record_count();
      for (int i = 0; i < win_cnt; i++) {
        windowRecord *win = wm_get_window_record(i);
        if (win->last_size_unanswered && !win->gave_up){
          if (!curr_tick)
            get_ticks(&curr_tick);

          if (curr_tick < deadline)
            return;

          win->gave_up = true;
        }
      }
      waiting = false;
      repaint_all();
    }

    if (!layout_changed)
      return;

    layout_changed = false;
    upd_layout();
    wm_check_focus();
    wm_check_hover();
    
    if (window_record_waiting()) {
      waiting = true;
      get_ticks(&deadline);
      deadline += 200;
    }
    else{
      repaint_all();
    }
  }
}

void set_layout_changed(bool new_layout)
{
  layout_changed = new_layout;
}

bool window_record_waiting(void)
{
  uint32_t win_cnt = wm_get_window_record_count();
  for (int i = 0; i < win_cnt; i++) {
    windowRecord *win = wm_get_window_record(i);
    if (win->last_size_unanswered && !win->gave_up)
      return true;
  }

  return false;
}

bool wm_is_waiting(void)
{
  return waiting;
}

uint64_t wm_get_wait_deadline(void)
{
  return deadline;
}
