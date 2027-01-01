#ifndef WM_H
#define WM_H

#define WM_BORDER_THICKNESS 2 // px
#define WM_BACKGROUND_COLOR 0x00AAAAAA
#define WM_BORDER_COLOR 0x00333333
#define WM_FOCUSED_BORDER_COLOR 0x00FFFFFF

#include "ulib/window/window.h"
#include <stdint.h>
#include <stdbool.h>

bool wm_init(void);
void wm_get_client_area(windowRectangle *rect, windowRectangle *out);
void wm_fill_rect(windowRectangle *area, uint32_t clr);
void wm_set_window_border(windowRectangle *win, uint32_t clr);
void wm_paint_window_portion(windowRectangle *rect, Window *win, windowRectangle *portion);
void wm_paint_window(windowRectangle *rect, Window *win, uint32_t border_clr);
void wm_get_screen_size(uint32_t *w, uint32_t *h);
uint32_t wm_get_screen_pos_addr(uint32_t x, uint32_t y);
void wm_show(windowRectangle *rect);

#endif
