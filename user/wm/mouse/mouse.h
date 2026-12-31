#ifndef WM_MOUSE_H
#define WM_MOUSE_H

#include "keys/input.h"

void wm_handle_mouse_event(MouseEvent *event);
void wm_check_hover(void);
void wm_reset_mouse_info(void);

#endif
