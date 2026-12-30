#include "wm/wm.h"
#include "errors.h"
#include "drivers/fb/fbController.h"
#include "mem/mem.h"
#include "sys/syscall.h"
#include "min/min.h"

static bool initialized = false;
static uint32_t width;
static uint32_t height;
static uint32_t pitch;
static uint32_t base;

bool wm_init(void)
{
  struct fb_mem_info info;
  if (get_fb_mem_info(&info) == SYSCALL_ERROR)
    return false;

  initialized = true;
  width = info.width;
  height = info.height;
  pitch = info.pitch;
  base = PROC_FB_START + info.sub_page_off;

  return true;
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
