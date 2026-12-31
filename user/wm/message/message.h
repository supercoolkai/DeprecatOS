#ifndef WM_MESSAGE_H
#define WM_MESSAGE_H

#include "ulib/window/window.h"
#include "wm/record/record.h"
#include <stdint.h>

void read_prog(programRecord *record);
void repaint_all(void);
void settle(void);
void set_layout_changed(bool new_layout);

#endif
