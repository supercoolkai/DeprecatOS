#include "kprintf/kprintf.h"
#include "drivers/fb/fbController.h"
#include "drivers/serial/serialController.h"
#include "streq/streq.h"
#include "colors/colors.h"
#include "ansi/ansi.h"
#include "isalpha/isalpha.h"
#include "mem/mem.h"
#include "min/min.h"
#include "errors.h"
#include <stdint.h>
#include <stdbool.h>

#define PALETTE_LENGTH 8
#define BUFFER_SIZE 65536

#define HELPER_SERIAL_FLAG (1 << 1)
#define HELPER_FB_FLAG (1 << 2)
#define HELPER_STORE_IN_BUF_FLAG (1 << 3)

static bool good_to_fb = false;
static uint8_t buf[BUFFER_SIZE];
static uint32_t curr_buf_ind = 0;

static uint32_t nums[MAX_ESC_NUMS];
static uint32_t num_i;

static parser_mode mode = MODE_PLAIN;
static unsigned char clr = WHITE;

static bool buf_changed = false;

static void parse_byte(uint8_t b, unsigned char *ch, unsigned char *clr)
{
  if (mode == MODE_PLAIN) {
    if (b == ESC_PREFIX[0]){
      mode = MODE_SAW_ESC;
      return;
    }
    *ch = b;
  }
  else if (mode == MODE_SAW_ESC) {
    if (b == '[') {
      for (uint32_t i = 0; i < MAX_ESC_NUMS; i++) {
        nums[i] = 0;
      }
      num_i = 0;
      mode = MODE_COLLECT_CODE;
      return;
    }
    mode = MODE_PLAIN;
    *ch = b;
  }
  else {
    if (isalpha(b)) {
      if (b == 'm') {
        uint32_t clr_n = nums[0];
        if (clr_n == 0 || clr_n == 39) {
          *clr = WHITE;
        }
        else if (clr_n >= 30 && clr_n <= 37) {
          *clr = esc_clr_palette_foregrnd[clr_n - 30].fb_clr;
        }
        else if (clr_n >= 90 && clr_n <= 97) {
          *clr = esc_clr_palette_bright[clr_n - 90].fb_clr;
        }
      }
      mode = MODE_PLAIN;
      return;
    }
    else if (b == ';') {
      if (num_i < MAX_ESC_NUMS - 1) 
        num_i++;
      return;
    }
    else if (b >= '0' && b <= '9') {
      nums[num_i] = nums[num_i] * 10 + (b - '0'); 
    }
  }
}

static void kprintf_s(const char *str, uint32_t size, uint8_t flags)
{
  bool serial = flags & HELPER_SERIAL_FLAG;
  bool fb = flags & HELPER_FB_FLAG;
  bool store = flags & HELPER_STORE_IN_BUF_FLAG;
  unsigned char ch = 0;

  for (uint32_t i = 0; i < size; i++) {
    if (store){
      buf[(curr_buf_ind++) % BUFFER_SIZE] = str[i];
      buf_changed = true;
    }

    parse_byte(str[i], &ch, &clr);

    if (ch){
      if (fb) {
        fb_draw_char_upd(ch, clr);
      }
      if (serial){
        serial_write_char(ch);
      }

      ch = 0;
    }
  }
}


void kprintf_init(void)
{
  good_to_fb = true;
  mode = MODE_PLAIN;
  clr = WHITE;

  if (curr_buf_ind <= BUFFER_SIZE) {
    kprintf_s((const char *) buf, curr_buf_ind, HELPER_FB_FLAG);
    return;
  }

  uint32_t oldest = curr_buf_ind % BUFFER_SIZE;

  kprintf_s((const char *) buf + oldest, BUFFER_SIZE - oldest, HELPER_FB_FLAG);
  kprintf_s((const char *) buf, oldest, HELPER_FB_FLAG);
}

void kprintf(const char *str)
{
  uint32_t size = 0;
  while (str[size])
    size++;

  uint32_t flags = HELPER_SERIAL_FLAG | HELPER_STORE_IN_BUF_FLAG;
  if (good_to_fb) {
    flags |= HELPER_FB_FLAG; 
  }
  
  kprintf_s(str, size, flags);
}

void kprintf_len(const char *str, uint32_t size)
{
  uint32_t flags = HELPER_SERIAL_FLAG | HELPER_STORE_IN_BUF_FLAG;
  if (good_to_fb) {
    flags |= HELPER_FB_FLAG; 
  }
  
  kprintf_s(str, size, flags);
}

uint32_t kprintbuf_take(uint32_t *idx, uint8_t *dest, uint32_t len)
{
  uint32_t cnt = min(len, curr_buf_ind - *idx);
  uint32_t wrapped_idx = (*idx) % BUFFER_SIZE;
  uint32_t first_run_len = min(BUFFER_SIZE - wrapped_idx, cnt);

  if (curr_buf_ind - *idx > BUFFER_SIZE) {
    *idx = curr_buf_ind - BUFFER_SIZE;
    return IDX_LAPPED;
  }

  memcpy(dest, (const uint8_t *)((uint32_t)buf + wrapped_idx), first_run_len);
  memcpy((uint8_t *)((uint32_t) dest + first_run_len), (const uint8_t *)buf, cnt - first_run_len);
  
  *idx += cnt;

  return cnt;
}

uint32_t kprintbuf_get_oldest_idx(void)
{
  if (curr_buf_ind >= BUFFER_SIZE)
    return curr_buf_ind - BUFFER_SIZE;

  return 0;
}

bool kprintbuf_has_unread(uint32_t idx)
{
  return curr_buf_ind != idx;
}

bool kprintbuf_check_changed(void)
{
  bool old = buf_changed;
  buf_changed = false;
  return old;
}

uint32_t kprintbuf_get_addr(void)
{
  return (uint32_t) buf;
}
