#ifndef SHADOW_FB_H
#define SHADOW_FB_H

#include <stdint.h>
#include <stdbool.h>

#define PIXEL_SZ 4

bool shadow_fb_init(void);
uint32_t shadow_fb_get_addr(void);
uint32_t shadow_fb_get_pitch(void);
void shadow_fb_get_size(uint32_t *w, uint32_t *h);
void shadow_fb_mark_shown_unmatched(void);
void shadow_fb_show(uint32_t x, uint32_t y, uint32_t width, uint32_t height);

#endif
