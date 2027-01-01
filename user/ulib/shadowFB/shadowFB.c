#include "ulib/shadowFB/shadowFB.h"
#include "drivers/fb/fbController.h"
#include "ulib/malloc/malloc.h"
#include "errors.h"
#include "sys/syscall.h"
#include "mem/mem.h"

static uint32_t *shadow;
static uint32_t *shown;
static bool shown_matches_fb = false;

static uint32_t fb_base;
static uint32_t fb_pitch;
static uint32_t fb_width;
static uint32_t fb_height;

bool shadow_fb_init(void)
{
  struct fb_mem_info info;
  if (get_fb_mem_info(&info) == SYSCALL_ERROR)
    return false;

  fb_base = PROC_FB_START + info.sub_page_off;
  fb_pitch = info.pitch;
  fb_width = info.width;
  fb_height = info.height;

  shadow = malloc(fb_width * fb_height * PIXEL_SZ);
  if (!shadow)
    return false;

  shown = malloc(fb_width * fb_height * PIXEL_SZ);
  if (!shown) {
    free(shadow);
    return false;
  }

  return true;
}

uint32_t shadow_fb_get_addr(void)
{
  return (uint32_t) shadow;
}

uint32_t shadow_fb_get_pitch(void)
{
  return fb_width * PIXEL_SZ;
}

void shadow_fb_get_size(uint32_t *w, uint32_t *h)
{
  *w = fb_width;
  *h = fb_height;
}

void shadow_fb_mark_shown_unmatched(void)
{
  shown_matches_fb = false;
}

void shadow_fb_show(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
  if (!shown_matches_fb) {
    memcpy(shown, (const uint32_t *) shadow, fb_width * fb_height * PIXEL_SZ);
    for (uint32_t r = 0; r < fb_height; r ++) {
      memcpy((uint32_t *)(fb_base + r * fb_pitch), (const uint32_t *)(shown + r * fb_width), fb_width * PIXEL_SZ);
    }

    shown_matches_fb = true;
    return;
  }

  if (x >= fb_width || y >= fb_height)
    return;

  if (x + width > fb_width)
    width = fb_width - x;
  if (y + height > fb_height)
    height = fb_height - y;
  
  for (uint32_t r = y; r < y + height; r++) {
    uint32_t first_differ_c = 0;
    uint32_t last_differ_c = 0;
    bool found_differ = false;

    for (uint32_t c = x; c < x + width; c++) {
      if (shadow[r * fb_width + c] != shown[r * fb_width + c]){
        found_differ = true;
        first_differ_c = c;
        break;
      }
    }

    if (!found_differ){
      continue;
    }

    for (uint32_t c = x + width - 1; c >= first_differ_c; c--) {
      if (shadow[r * fb_width + c] != shown[r * fb_width + c]){
        last_differ_c = c;
        break;
      }
    }

    memcpy(shown + r * fb_width + first_differ_c, (const uint32_t *)(shadow + r * fb_width + first_differ_c), (last_differ_c - first_differ_c + 1) * PIXEL_SZ);
    memcpy((uint32_t *)(fb_base + r * fb_pitch + first_differ_c * PIXEL_SZ), (const uint32_t *)(shadow + r * fb_width + first_differ_c), (last_differ_c - first_differ_c + 1) * PIXEL_SZ);
  }
}
