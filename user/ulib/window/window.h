#ifndef WINDOW_H
#define WINDOW_H

#include "keys/input.h"
#include <stdint.h>
#include <stdbool.h>

#define MESSAGE_TYPE_OPEN 1
#define MESSAGE_TYPE_MEM 2
#define MESSAGE_TYPE_DREW 3
#define MESSAGE_TYPE_CLOSE 4
#define MESSAGE_TYPE_OPENED 5
#define MESSAGE_TYPE_SZ 6
#define MESSAGE_TYPE_COPIED 7
#define MESSAGE_TYPE_KEY 8
#define MESSAGE_TYPE_MOUSE 9
#define MESSAGE_TYPE_FOCUS 10
#define MESSAGE_TYPE_LOST_FOCUS 11
#define MESSAGE_TYPE_CLOSE_ASK 12
#define MESSAGE_TYPE_TAKE_ALL_MOUSE_MOVEMENT 13
#define MESSAGE_TYPE_MOUSE_LEFT 14

#define WM_NAME "sdcwm" // super duper cool wm

// NOTE: x/y for all of these structs are for upper left corner

typedef struct {
  uint32_t width;
  uint32_t height;
} windowSize;

typedef struct{
  uint32_t id; // shared memory regoin id 
  uint32_t width;
  uint32_t height;
} windowMemory;

typedef struct {
  uint32_t x;
  uint32_t y;

  uint32_t width;
  uint32_t height;
} windowRectangle;

typedef struct {
  int32_t x;
  int32_t y;

  int32_t wheel;
  uint32_t buttons;

  uint32_t mod_flags;
} windowMouse;

typedef struct {
  uint32_t type;
  uint32_t window_n;

  union {
    windowSize sz;
    windowMemory mem;
    windowRectangle rect;
    windowMouse mouse;
    KeyEvent key;
    uint8_t data[24];
  } contents;
} windowMessage;
_Static_assert(sizeof(windowMessage) == 32, "windowMessage must be 32 bytes");

typedef struct {
  uint32_t window_n;
  
  uint32_t width;
  uint32_t height;

  uint32_t id; // shared memory region id

  uint32_t pixel_addr; // ret from allocating the shared memory
} Window;

bool window_send_msg(uint32_t fd_n, windowMessage *msg);
uint32_t window_read_msg(uint32_t fd_n, windowMessage *msg_out);
bool window_connect_wm(uint32_t *fds_out);
bool window_send_msg_open(uint32_t fd_n);
bool window_make_pixels(uint32_t w, uint32_t h, Window *win);
bool window_send_msg_mem(uint32_t fd_n, Window *win);
bool window_send_msg_drew(uint32_t fd_n, Window *win, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
bool window_send_msg_close(uint32_t fd_n, Window *win);
bool window_send_msg_request_mouse_movement(uint32_t fd_n, Window *win);

#endif
