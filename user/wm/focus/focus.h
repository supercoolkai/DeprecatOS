#ifndef WM_FOCUS_H
#define WM_FOCUS_H

#include "wm/record/record.h"
#include "ulib/window/window.h"
#include <stdint.h>

windowRecord *wm_get_focused_record(void);
uint32_t wm_get_border_color(windowRecord *win);
void wm_change_focus(windowRecord *win);
void wm_change_focus_paint(windowRecord *win);
void wm_check_focus(void);
void wm_step_focus(int direction);


#endif
