#ifndef POINTER_H
#define POINTER_H

#include <stdint.h>
#include <stdbool.h>
#include "ulib/window/window.h"

void wm_cursor_init(void);
void wm_move_cursor(int16_t x_change, int16_t y_change);
void wm_get_cursor_pos(int16_t *x_out, int16_t *y_out);
void wm_delete_cursor(void);
void wm_draw_cursor(void);
void wm_redraw_cursor(void);
void wm_get_saved_rect(windowRectangle *rect_out);

#endif
