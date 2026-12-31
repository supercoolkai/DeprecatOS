#include "ulib/parseAnsi/parseAnsi.h"
#include "sys/syscall.h"
#include "userland/syscall/syscallController.h"
#include "ansi/ansi.h"
#include "streq/streq.h"
#include "isalpha/isalpha.h"
#include "errors.h"

#define ANSI_BUF_LEN 4096
#define ANSI_PARSE_BUF_LEN 32
#define SAVE_BUF_LEN 256

static uint8_t ansi_buf[ANSI_BUF_LEN];
static uint32_t buf_idx = 0;
static uint32_t buf_len = 0;

static uint8_t saved_keys[SAVE_BUF_LEN];
static uint32_t saved_idx = 0;
static uint32_t saved_len = 0;

static uint32_t newest_rows = 0;
static uint32_t newest_cols = 0;
static bool size_changed = false;

static uint32_t read_byte_timed(uint64_t deadline)
{
  if(buf_len && buf_idx < buf_len) {
    uint8_t old = ansi_buf[buf_idx];
    buf_idx++;
    return old;
  }
  uint32_t r_bitmap = 1 << FD_IN;
  uint32_t w_bitmap = 0; // unused
  
  if (select(&r_bitmap, &w_bitmap, &deadline) == SYSCALL_ERROR) {
    exit_curr();
    return SENTINEL;
  }

  if (r_bitmap) {
    uint32_t read_amt = read_fd_chunk(FD_IN, ansi_buf, ANSI_BUF_LEN);
    if (!read_amt || read_amt == SYSCALL_ERROR) {
      exit_curr();
      return SENTINEL;
    }

    buf_idx = 0;
    buf_len = read_amt;
    return (uint32_t) ansi_buf[buf_idx++];
  }

  return SENTINEL;
}

uint32_t parse_ansi(uint64_t default_deadline, uint32_t esc_wait, uint32_t *row_sz_out, uint32_t *col_sz_out)
{
  uint8_t parse_buf[ANSI_PARSE_BUF_LEN];
  uint32_t pbuf_idx = 0;

  for (;;) {
    uint64_t deadline;
    get_ticks(&deadline);
    deadline+=esc_wait;
    if (pbuf_idx == 0)
      deadline = default_deadline;
    uint32_t byte = read_byte_timed(deadline);
    parse_buf[pbuf_idx] = (uint8_t) byte;
    if (byte == SENTINEL){
      if (pbuf_idx > 0 && parse_buf[pbuf_idx-1] == ESC_PREFIX[0])
        return ESC_PREFIX[0];
      return SENTINEL;
    }

    else if (pbuf_idx > 0 && parse_buf[pbuf_idx-1] == ESC_PREFIX[0]) {
      if (parse_buf[pbuf_idx] != '[') {
        buf_idx--;
        return ESC_PREFIX[0];
      }

      uint32_t nums[MAX_ESC_NUMS] = {0};
      uint32_t num_i = 0;
      for (;;) {
        uint32_t byte = read_byte_timed(deadline);
        if (byte == SENTINEL){
          pbuf_idx = 0;
          break;
        }

        if (isalpha(byte) || byte == '~') {
          parse_buf[++pbuf_idx] = byte;
          parse_buf[++pbuf_idx] = 0;
          break;
        }
        else if (byte == ';' && num_i < MAX_ESC_NUMS - 1)
          num_i++;
        
        if (byte >= '0' && byte <= '9'){
          nums[num_i] = nums[num_i] * 10 + (byte - '0');
          if (pbuf_idx < ANSI_PARSE_BUF_LEN - 3)
            parse_buf[++pbuf_idx] = byte;
        }
      }
      if (!pbuf_idx)
        continue;

      for (uint32_t i = 0; i < KEY_SEQ_COUNT; i++) {
        if (streq((const char *) parse_buf, key_seqs[i].seq) && key_seqs[i].ctrl_key != 0){
          return key_seqs[i].ctrl_key;
        } 
      }
      
      if (parse_buf[pbuf_idx-1] == 'R') {
        *row_sz_out = nums[0] - 1;
        *col_sz_out = nums[1] - 1;
        return CURSOR_READ;
      }

      else if (parse_buf[pbuf_idx-1] == 't' && nums[0] == 8) {
        if (nums[2] != 0 && nums[1] != 0){
          newest_rows = nums[1];
          newest_cols = nums[2];
          size_changed = true;

          *row_sz_out = nums[1];
          *col_sz_out = nums[2];
          return SIZE_READ;
        }
      }

      pbuf_idx = 0;
      continue;
    }

    else if (parse_buf[pbuf_idx] != ESC_PREFIX[0]){
      return parse_buf[pbuf_idx];
    }

    pbuf_idx++;
  }
}

uint32_t handle_size_cursor(uint32_t handle_case, uint64_t deadline, uint32_t esc_wait, uint32_t *out_a, uint32_t *out_b)
{
  if (handle_case != CURSOR_READ && handle_case != SIZE_READ)
    return GENERAL_ERROR;

  for (;;) {
    uint32_t b = parse_ansi(deadline, esc_wait, out_a, out_b);
    if (b == handle_case){
      if (b == SIZE_READ) {
        size_changed = false;
      }
      return GENERAL_SUCCESS;
    }
    else if (b == SENTINEL)
      return GENERAL_ERROR;
    else if (b == CURSOR_READ || b == SIZE_READ)
      continue;
    else if (saved_len < SAVE_BUF_LEN){
      saved_keys[saved_len++] = (uint8_t) b;
    }
  }
}

uint32_t read_key(uint32_t esc_wait, uint64_t deadline)
{
  if (size_changed){
    size_changed = false;
    return SIZE_READ;
  }

  uint32_t ret_val = 0;
  if (saved_idx < saved_len)
    ret_val= saved_keys[saved_idx++];
  if (saved_idx == saved_len){
    saved_idx = 0;
    saved_len = 0;
  }
  if (ret_val)
    return ret_val;

  uint32_t throwaway_a;
  uint32_t throwaway_b;
  for (;;) {
    if ((ret_val = parse_ansi(deadline, esc_wait, &throwaway_a, &throwaway_b)) != CURSOR_READ && ret_val != SIZE_READ) 
      return ret_val;
    if (ret_val == SIZE_READ){
      if (size_changed){
        size_changed = false;
        return SIZE_READ;
      }
    }
 }
}

void get_new_rowscols(uint32_t *rows, uint32_t *cols)
{
  *rows = newest_rows;
  *cols = newest_cols;
}
