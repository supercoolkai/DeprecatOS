#ifndef KPRINTF_H
#define KPRINTF_H

#include "ansi/ansi.h"
#include <stdint.h>

void kprintf(const char *str);
void kprintf_len(const char *str, uint32_t size);
void kprintf_init(void);
uint32_t kprintbuf_take(uint32_t *idx, uint8_t *dest, uint32_t len);
uint32_t kprintbuf_get_oldest_idx(void);
bool kprintbuf_has_unread(uint32_t idx);
bool kprintbuf_check_changed(void);
uint32_t kprintbuf_get_addr(void);

#endif
