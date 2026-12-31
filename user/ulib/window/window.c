#include "ulib/window/window.h"
#include "sys/syscall.h"
#include "errors.h"

bool window_send_msg(uint32_t fd_n, windowMessage *msg)
{
  return write_fd(fd_n, (const uint8_t *)msg, sizeof(windowMessage)) == sizeof(windowMessage);
}

uint32_t window_read_msg(uint32_t fd_n, windowMessage *msg_out)
{
  return read_fd_chunk(fd_n, (uint8_t *)msg_out, sizeof(windowMessage));
}

bool window_connect_wm(uint32_t *fds_out)
{
  return connect_listener(WM_NAME,fds_out) != SYSCALL_ERROR;
}

bool window_send_msg_open(uint32_t fd_n)
{
  windowMessage msg = {0};
  msg.type = MESSAGE_TYPE_OPEN;

  return window_send_msg(fd_n, &msg);
}

bool window_make_pixels(uint32_t w, uint32_t h, Window *win)
{
  if (w == 0 || h == 0 || w > 0xFFFFFFFF / 4 / h)
    return false;

  uint32_t region_id = create_shared_region(w * h * 4);
  if (region_id == SYSCALL_ERROR)
    return false;

  uint32_t pixel_addr;
  uint32_t throwaway;
  if ((pixel_addr = map_shared_region(region_id, &throwaway)) == SYSCALL_ERROR){
    release_shared_region(region_id);
    return false;
  }
  release_shared_region(region_id);

  if (win->pixel_addr) {
    unmap_shared_region(win->pixel_addr);
  }

  win->pixel_addr = pixel_addr;
  win->width = w;
  win->height = h;
  win->id = region_id;

  return true;
}

bool window_send_msg_mem(uint32_t fd_n, Window *win)
{
  windowMessage msg = {0};
  msg.type = MESSAGE_TYPE_MEM;
  msg.window_n = win->window_n;
  msg.contents.mem = (windowMemory){win->id, win->width, win->height};
  
  return window_send_msg(fd_n, &msg);
}

bool window_send_msg_drew(uint32_t fd_n, Window *win, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
  windowMessage msg = {0};
  msg.type = MESSAGE_TYPE_DREW;
  msg.window_n = win->window_n;
  msg.contents.rect = (windowRectangle){x, y, w, h};
  
  return window_send_msg(fd_n, &msg);
}

bool window_send_msg_close(uint32_t fd_n, Window *win)
{
  windowMessage msg = {0};
  msg.type = MESSAGE_TYPE_CLOSE;
  msg.window_n = win->window_n;
  
  if (win->pixel_addr) {
    unmap_shared_region(win->pixel_addr);
    win->pixel_addr = 0;
  }

  return window_send_msg(fd_n, &msg);
}

bool window_send_msg_request_mouse_movement(uint32_t fd_n, Window *win)
{
  windowMessage msg = {0};
  msg.type = MESSAGE_TYPE_TAKE_ALL_MOUSE_MOVEMENT;
  msg.window_n = win->window_n;

  return window_send_msg(fd_n, &msg);
}
