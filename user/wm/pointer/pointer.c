#include "wm/pointer/pointer.h"
#include "sys/syscall.h"
#include "wm/wm.h"
#include "min/min.h"
#include "mem/mem.h"

#define CURSOR_HEIGHT 19
#define CURSOR_WIDTH 12

static const uint16_t cursor_outline[CURSOR_HEIGHT] = {
  0b100000000000,
  0b110000000000,
  0b101000000000,
  0b100100000000,
  0b100010000000,
  0b100001000000,
  0b100000100000,
  0b100000010000,
  0b100000001000,
  0b100000000100,
  0b100000000010,
  0b100000011111,
  0b100010010000,
  0b100110010000,
  0b101001001000,
  0b110001001000,
  0b100000100100,
  0b000000100100,
  0b000000011000,
};

static const uint16_t cursor_fill[CURSOR_HEIGHT] = {
  0b000000000000,
  0b000000000000,
  0b010000000000,
  0b011000000000,
  0b011100000000,
  0b011110000000,
  0b011111000000,
  0b011111100000,
  0b011111110000,
  0b011111111000,
  0b011111111100,
  0b011111100000,
  0b011101100000,
  0b011001100000,
  0b010000110000,
  0b000000110000,
  0b000000011000,
  0b000000011000,
  0b000000000000,
};
  
static uint32_t sw; // screen width 
static uint32_t sh; // screen height

static int16_t x;
static int16_t y;

static uint32_t saved_pixels[CURSOR_HEIGHT][CURSOR_WIDTH];
static windowRectangle saved_rect;

static bool cursor_drawn;

void wm_cursor_init(void)
{
  wm_get_screen_size(&sw, &sh);
  x = sw/2;
  y = sh/2;
}

void wm_move_cursor(int16_t x_change, int16_t y_change)
{
  x += x_change;
  y += y_change;

  if (x < 0) x = 0;
  if (y < 0) y = 0;

  x = min(x, sw-1);
  y = min(y, sh-1);
}

void wm_get_cursor_pos(int16_t *x_out, int16_t *y_out)
{
  *x_out = x;
  *y_out = y;
}

void wm_delete_cursor(void)
{
  if (!cursor_drawn)
    return;
  for (uint32_t r = 0; r < saved_rect.height; r++) {
    memcpy((uint32_t *) wm_get_screen_pos_addr(saved_rect.x, saved_rect.y + r), (const uint32_t *) saved_pixels[r], saved_rect.width * 4);
  }
  cursor_drawn = false;
}

void wm_draw_cursor(void)
{
  if (cursor_drawn)
    return;
  saved_rect.width = min(CURSOR_WIDTH, sw - x);
  saved_rect.height = min(CURSOR_HEIGHT, sh - y);

  saved_rect.x = x;
  saved_rect.y = y;

  for (uint32_t r = 0; r < saved_rect.height; r++) {
    memcpy((uint32_t *) saved_pixels[r], (const uint32_t *)wm_get_screen_pos_addr(saved_rect.x, saved_rect.y + r), saved_rect.width * 4);
  }

  for (uint32_t r = 0; r < saved_rect.height; r++) {
    for (uint32_t b = 0; b < saved_rect.width; b++) {
      uint32_t clr;
      if (cursor_outline[r] & (1 << (11 - b)))
        clr = 0;
      else if (cursor_fill[r] & (1 << (11 - b)))
        clr = 0xFFFFFFFF;
      else
        continue;
      *((uint32_t *)wm_get_screen_pos_addr(x + b, y + r)) = clr;
    }
  }

  cursor_drawn = true;
}

void wm_redraw_cursor(void)
{
  if (start_drawing(false) != 1)
    return;

  wm_delete_cursor();
  wm_draw_cursor();
  
  windowRectangle rect = (windowRectangle){0,0,0,0};
  wm_show(&rect);
  done_drawing();
}

void wm_get_saved_rect(windowRectangle *rect_out)
{
  *rect_out = saved_rect;
}
