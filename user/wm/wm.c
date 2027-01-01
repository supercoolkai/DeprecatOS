#include "wm/wm.h"
#include "ulib/shadowFB/shadowFB.h"
#include "wm/mouse/mouse.h"
#include "wm/key/key.h"
#include "wm/pointer/pointer.h"
#include "keys/input.h"
#include "wm/message/message.h"
#include "wm/record/record.h"
#include "errors.h"
#include "drivers/fb/fbController.h"
#include "mem/mem.h"
#include "sys/syscall.h"
#include "min/min.h"

static uint32_t width;
static uint32_t height;
static uint32_t pitch;
static uint32_t base;
static uint8_t key_event_buf[512 * sizeof(KeyEvent)];
static uint8_t mouse_event_buf[512 * sizeof(MouseEvent)];

bool wm_init(void)
{
  if (!shadow_fb_init())
    return false;

  base = shadow_fb_get_addr();
  pitch = shadow_fb_get_pitch();
  shadow_fb_get_size(&width, &height);
  
  windowRectangle screen = (windowRectangle){0,0,width,height};
  wm_fill_rect(&screen, WM_BACKGROUND_COLOR);

  return true;
}

int main(int argc, char *argv[])
{
  uint32_t w_bitmap_throwaway = 0;
  if (!wm_init())
    return 0;
  wm_cursor_init();

  uint32_t listen_fd;
  if (register_listener(WM_NAME, &listen_fd) == SYSCALL_ERROR)
    return 0;
  
  uint32_t key_fd;
  if (create_key_event(&key_fd) == SYSCALL_ERROR)
    return 0;
  allow_fd_sleep(key_fd, false);
  
  uint32_t mouse_fd;
  if (create_mouse_event(&mouse_fd) == SYSCALL_ERROR)
    return 0;
  allow_fd_sleep(mouse_fd, false);

  uint32_t max_progs = MAX_PROGRAM_RECORDS;

  if (request_screen() == SYSCALL_ERROR)
    return 0;

  for (;;) {
    uint32_t cnt = 0;
    uint32_t fds[2];
    uint32_t r_bitmap = (1 << key_fd) | (1 << mouse_fd);
    for (uint32_t i = 0; i < MAX_PROGRAM_RECORDS; i++) {
      programRecord *prog = wm_get_prog_record(i);
      if (prog){
        r_bitmap |= (1 << prog->r_fd_n);
        cnt++;
      }
    }

    if (cnt < max_progs) {
      r_bitmap |= (1 << listen_fd);
    }
    
    uint64_t deadline= FOREVER_SLEEP_TICK;
    if (wm_is_waiting()) {
      deadline = wm_get_wait_deadline();
    }
    select(&r_bitmap, &w_bitmap_throwaway, &deadline);

    if (r_bitmap & (1 << mouse_fd)) {
      uint32_t e_c = read_fd_chunk(mouse_fd, mouse_event_buf, sizeof(mouse_event_buf));
      if (e_c == 0 || e_c == SYSCALL_ERROR)
        return 0;
      
      if (e_c != NOTHING_READ){
        for (uint32_t i = 0; i < e_c; i++) {
          MouseEvent event = ((MouseEvent *)(mouse_event_buf))[i];
          if (event.mod_flags & FLAG_GOT_SCREEN){
            shadow_fb_mark_shown_unmatched();
            wm_reset_mouse_info();
            repaint_all();
          }
          wm_handle_mouse_event(&event);
        }
        wm_redraw_cursor();
      }
    }

    if (r_bitmap & (1 << key_fd)) {
      uint32_t e_c = read_fd_chunk(key_fd, key_event_buf, sizeof(key_event_buf));
      if (e_c == 0 || e_c == SYSCALL_ERROR)
        return 0;
      
      if (e_c != NOTHING_READ){
        for (uint32_t i = 0; i < e_c; i++) {
          KeyEvent event = ((KeyEvent *)(key_event_buf))[i];
          if (event.mod_flags & FLAG_GOT_SCREEN){
            shadow_fb_mark_shown_unmatched();
            wm_reset_mouse_info();
            repaint_all();
          }
          wm_handle_key(&event);
        }
      }
    }
    
    for (int i= 0; i < MAX_PROGRAM_RECORDS; i++) {
      programRecord *prog = wm_get_prog_record(i);
      if (!prog)
        continue;
      if (r_bitmap & (1 << prog->r_fd_n))
        read_prog(prog);
    }

    if (r_bitmap & (1 << listen_fd)) {
      if (accept_connection(listen_fd, fds) == SYSCALL_ERROR)
        max_progs = cnt;
      else {
        allow_fd_sleep(fds[1], false);
        if (!wm_add_prog_record(fds[0], fds[1])) {
          close_fd(fds[0]);
          close_fd(fds[1]);
        }
      }
    }

    settle();
  }
}

void wm_get_client_area(windowRectangle *rect, windowRectangle *out)
{
  out->x = rect->x + WM_BORDER_THICKNESS;
  out->y = rect->y + WM_BORDER_THICKNESS;
  out->width = rect->width - WM_BORDER_THICKNESS * 2;
  out->height = rect->height - WM_BORDER_THICKNESS * 2;
}

void wm_fill_rect(windowRectangle *area, uint32_t clr) // NOTE: clr is a hex btw
{
  for (uint32_t r = area->y; r < area->y + area->height; r++) {
    memset_dword((uint32_t *)(base + r * pitch + area->x * 4), clr, area->width);
  }
}

void wm_set_window_border(windowRectangle *win, uint32_t clr)
{
  uint32_t x = win->x;
  uint32_t y = win->y;
  uint32_t w = win->width;
  uint32_t h = win->height;

  windowRectangle curr_line;
  curr_line = (windowRectangle){x, y, w, WM_BORDER_THICKNESS}; // top
  wm_fill_rect(&curr_line, clr);

  curr_line = (windowRectangle){x, y + h - WM_BORDER_THICKNESS, w, WM_BORDER_THICKNESS}; // bottom
  wm_fill_rect(&curr_line, clr);

  curr_line = (windowRectangle){x, y, WM_BORDER_THICKNESS, h}; // left
  wm_fill_rect(&curr_line, clr);

  curr_line = (windowRectangle){x + w - WM_BORDER_THICKNESS, y, WM_BORDER_THICKNESS, h}; // right
  wm_fill_rect(&curr_line, clr);
}

void wm_paint_window_portion(windowRectangle *rect, Window *win, windowRectangle *portion)
{
  uint32_t addr = win->pixel_addr;
  if (!addr)
    return;

  windowRectangle client_area;
  wm_get_client_area(rect, &client_area);

  uint32_t w = min(client_area.width, win->width);
  uint32_t h = min(client_area.height, win->height);
  uint32_t x = portion->x;
  uint32_t y = portion->y;

  if (x >= w || y >= h)
    return;
  
  client_area.width = min(portion->width, w - x);
  client_area.height = min(portion->height, h - y);

  for (uint32_t r = y; r < y + client_area.height; r++) {
    memcpy((uint32_t *)(base + (client_area.y + r) * pitch + (client_area.x + x) * 4), (const uint32_t *)(addr + r * win->width * 4 + x * 4), client_area.width * 4);
  }
}

void wm_paint_window(windowRectangle *rect, Window *win, uint32_t border_clr)
{
  wm_set_window_border(rect, border_clr);

  windowRectangle client_area;
  wm_get_client_area(rect, &client_area);
  
  uint32_t addr = win->pixel_addr;
  if (!addr) {
    wm_fill_rect(&client_area, WM_BACKGROUND_COLOR);
    return;
  }
  
  windowRectangle full = (windowRectangle){0,0,client_area.width,client_area.height};
  wm_paint_window_portion(rect, win, &full);

  if (client_area.width > win->width) {
    uint32_t fill_x = client_area.x + win->width;
    uint32_t fill_y= client_area.y;
    uint32_t fill_w = client_area.width - win->width;
    uint32_t fill_h = client_area.height;

    windowRectangle fill_rect = (windowRectangle){fill_x, fill_y, fill_w, fill_h};

    wm_fill_rect(&fill_rect, WM_BACKGROUND_COLOR);
  }
  if (client_area.height > win->height){
    uint32_t fill_x = client_area.x;
    uint32_t fill_y= client_area.y + win->height;
    uint32_t fill_w = client_area.width;
    uint32_t fill_h = client_area.height - win->height;

    windowRectangle fill_rect = (windowRectangle){fill_x, fill_y, fill_w, fill_h};

    wm_fill_rect(&fill_rect, WM_BACKGROUND_COLOR);
  }
}


void wm_get_screen_size(uint32_t *w, uint32_t *h)
{
  *w = width;
  *h = height;
}

uint32_t wm_get_screen_pos_addr(uint32_t x, uint32_t y)
{
  return base + y * pitch + x * 4;
}

void wm_show(windowRectangle *rect)
{
  static windowRectangle cursor_last_loc = (windowRectangle){0,0,0,0};
  shadow_fb_show(rect->x, rect->y, rect->width, rect->height);
  shadow_fb_show(cursor_last_loc.x, cursor_last_loc.y, cursor_last_loc.width, cursor_last_loc.height);
  
  wm_get_saved_rect(&cursor_last_loc);

  shadow_fb_show(cursor_last_loc.x, cursor_last_loc.y, cursor_last_loc.width, cursor_last_loc.height);
}
