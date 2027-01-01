#include "term/term.h"
#include "keys/input.h"
#include "ansi/ansi.h"
#include "isalpha/isalpha.h"
#include "ulib/malloc/malloc.h"
#include "ulib/print/print.h"
#include "colors/colors.h"
#include "sys/syscall.h"
#include "userland/syscall/syscallController.h"
#include "drivers/fb/fbController.h"
#include "colors/palette.h"
#include "errors.h"
#include "mem/mem.h"
#include "ulib/window/window.h"
#include <stdbool.h>

extern uint8_t font8x16[];

static FBChar *shadow;
static FBChar *history;
static bool *changed_rows;
static int head;
static int count;
static int view_offset;

static uint32_t base;
static uint32_t pitch;
static uint32_t width;
static uint32_t height;

static int col;
static int row;
static int cursor_col;
static int cursor_row;
static int max_cols;
static int max_rows;
static int cols;
static int rows;

static int real_col;
static int cut_row;
static int cut_col;

static unsigned char curr_clr;

static parser_mode mode;
static uint32_t nums[MAX_ESC_NUMS];
static uint32_t num_i;

static uint8_t parse_buf[4096];
static uint8_t key_event_buf[512 * sizeof(KeyEvent)];

static uint32_t child_fd_in;

static uint32_t connection_fds[2]; // 0 = r, 1 = w
static Window win;
static bool windowed;
static bool copy_owed;

static uint32_t pending_w;
static uint32_t pending_h;

static uint32_t first_paint_r;
static uint32_t last_paint_r;
static bool need_paint;

#define CTRL_MODIFY_MASK 0x1F
#define SHIFT_MODIFY_MASK 0xDF

static void resize_term(int new_rows, int new_cols);
static void parse_byte(uint8_t b);
static void paint(void);
static void scrollback(int delta);
static void key_event_to_bytes(KeyEvent *e, uint8_t *dest, uint32_t *len_out);
static void send_rowcol_dims(bool is_dims);

static bool make_pixels(uint32_t w, uint32_t h)
{
  if (w < GLYPH_WIDTH || h < GLYPH_HEIGHT)
    return false;
  

  if (!window_make_pixels(w, h, &win))
    return false;

  base = win.pixel_addr;
  pitch = win.width * 4;

  resize_term(h / GLYPH_HEIGHT, w/GLYPH_WIDTH);

  paint();
  need_paint = false;

  if (!window_send_msg_mem(connection_fds[1], &win))
    return false;

  copy_owed = true;
  return true;
}

static bool open_win(void)
{
  window_send_msg_open(connection_fds[1]);

  windowMessage msg;
  for (;;) {
    if (window_read_msg(connection_fds[0], &msg) != sizeof(windowMessage))
        return false;

    if (msg.type == MESSAGE_TYPE_OPENED)
      break;
  }

  if (msg.contents.sz.width == 0 && msg.contents.sz.height == 0)
    return false;

  win.window_n = msg.window_n;

  return make_pixels(msg.contents.sz.width, msg.contents.sz.height);
}

static void handle_key(KeyEvent *event)
{
  uint8_t key_buf[ANSI_KEY_MAX_LEN];

  if (event->mod_flags & FLAG_GOT_SCREEN) {
    for (uint32_t r = 0; r < rows; r++) {
      changed_rows[r] = true;
    }
    return;
  }

  if (event->released)
    return;

  if ((event->mod_flags & MOD_LSHIFT)|| (event->mod_flags & MOD_RSHIFT)){
    int delta = 0;
    if (event->code == KEY_UP) {
      delta = 1;
    }
    else if (event->code == KEY_DOWN) {
      delta = -1;
    }

    scrollback(delta);

    if (delta) return;
  }

  if (event->code == KEY_PGUP) {
    scrollback(rows - 1);
    return;
  }

  if (event->code == KEY_PGDN){
    scrollback(-(rows-1));
    return;
  } 

  uint32_t buf_len;
  key_event_to_bytes(event, key_buf, &buf_len);
  if (!buf_len)
    return;

  write_fd(child_fd_in, key_buf, buf_len);
}

static bool setup(void)
{
  struct fb_mem_info fb_info;
  if (get_fb_mem_info(&fb_info) == SYSCALL_ERROR) {
    return false;
  }

  base = PROC_FB_START + fb_info.sub_page_off;
  pitch = fb_info.pitch;
  height = fb_info.height;
  width = fb_info.width;

  cursor_col = 0;
  cursor_row = 0;
  
  col = 0;
  row = 0;
  
  max_cols = width/GLYPH_WIDTH;
  max_rows = height/GLYPH_HEIGHT;
  cols = max_cols;
  rows = max_rows;

  curr_clr = PALETTE_SIZE - 1;
  
  shadow = malloc(max_rows * max_cols * sizeof(FBChar));
  for (uint32_t i = 0; i < max_rows * max_cols; i++) {
    shadow[i] = (FBChar) {0, 0};
  }

  changed_rows = malloc(max_rows);
  for (uint32_t i = 0; i < max_rows; i++) {
    changed_rows[i] = true;
  }

  mode = MODE_PLAIN;
  
  history = malloc(HISTORY_LINES * max_cols * sizeof(FBChar));
  for (uint32_t i =0; i < HISTORY_LINES * max_cols; i++) {
    history[i] = (FBChar) {0, 0};
  }
  
  head = 0;
  count = 0;
  view_offset = 0;
  
  return true;
}

int main(int argc, char **argv)
{
  if (!setup()) {
    return 0;
  }

  if (!window_connect_wm(connection_fds)){
    request_screen();
  }
  else{
    windowed = true;
    if (!open_win())
      return 0;
  }

  uint32_t fds[2]; // output channel
  uint32_t fds_b[2]; // input channel
  if (create_channel(fds) == SYSCALL_ERROR || create_channel(fds_b) == SYSCALL_ERROR) {
    return 0;
  }
  
  uint32_t child_pid = fork();
  if (child_pid == SYSCALL_ERROR) {
    return 0;
  }
  
  if (child_pid == 0) {
    if (windowed){
      close_fd(connection_fds[0]);
      close_fd(connection_fds[1]);
    }

    close_fd(fds[0]);
    if (dup_fd(fds_b[0], 0) == SYSCALL_ERROR){
      return 0;
    }
    if (fds_b[0] != 0){
      close_fd(fds_b[0]);
    }
    if (fds_b[1] != 1){
      close_fd(fds_b[1]);
    }

    if (dup_fd(fds[1], 1) == SYSCALL_ERROR) {
      return 0;
    }
    if (fds[1] != 1) {
      close_fd(fds[1]);
    }

    char *args[] = {"/bin/depsh"};
    exec("/bin/depsh", args, 1);
    return 0;
  }
  if (close_fd(fds_b[0]) == SYSCALL_ERROR)
    return 0;
  if (close_fd(fds[1]) == SYSCALL_ERROR)
    return 0;

  uint32_t key_fd_n;
  if (!windowed && create_key_event(&key_fd_n) == SYSCALL_ERROR)
    return 0;

  if (windowed)
    key_fd_n = connection_fds[0];

  child_fd_in = fds_b[1];
  allow_fd_sleep(child_fd_in, false);
  
  bool lost_screen = false;

  for (;;) {
    uint32_t r_bitmap = (1 << fds[0]) | (1 << key_fd_n);
    uint32_t w_bitmap = 0;
    uint64_t deadline = FOREVER_SLEEP_TICK;
    select(&r_bitmap, &w_bitmap, &deadline);
    uint32_t c = 0;
    if (r_bitmap & (1 << fds[0])){
      c = read_fd_chunk(fds[0], parse_buf, sizeof(parse_buf));
      if (c == 0 || c == SYSCALL_ERROR)
        return 0;
      need_paint = true;
      if (view_offset > 0) {
        view_offset = 0;
        for (uint32_t r = 0; r < rows; r++) {
          changed_rows[r] = true;
        }
      }
    }
    for (uint32_t i = 0; i < c; i++) {
      parse_byte(parse_buf[i]);
    }

    if(!windowed && (r_bitmap & (1 << key_fd_n))) {
      uint32_t e_c = read_fd_chunk(key_fd_n, key_event_buf, sizeof(key_event_buf));
      if (e_c == 0 || e_c == SYSCALL_ERROR)
        return 0;
  

      for (uint32_t i = 0; i < e_c; i++) {
        handle_key(&((KeyEvent *)key_event_buf)[i]);
      }
    }
    if (windowed && (r_bitmap & (1 << connection_fds[0]))) {
      windowMessage msg;
      if (window_read_msg(connection_fds[0], &msg) != sizeof(windowMessage))
        return 0;

      switch (msg.type){
        case MESSAGE_TYPE_KEY:
          handle_key(&msg.contents.key);
          break; 
        case MESSAGE_TYPE_COPIED:
          copy_owed = false;
          break; 
        case MESSAGE_TYPE_SZ:
          pending_w = msg.contents.sz.width;
          pending_h = msg.contents.sz.height;
          break; 
        case MESSAGE_TYPE_CLOSE_ASK:
          return 0;
      }
    }

    if (windowed && pending_w && !copy_owed) {
      uint32_t w = pending_w;
      uint32_t h = pending_h;
      pending_w = 0;
      if (make_pixels(w, h))
        send_rowcol_dims(true);
    }

    if (!windowed && start_drawing(false) == 1) {
      if (lost_screen) {
        for (uint32_t r = 0; r < rows; r++) {
          changed_rows[r] = true;
        }
        lost_screen = false;
      }
      paint();
      done_drawing();
    }
    else if (windowed && need_paint && !copy_owed) {
      paint();
      if (!window_send_msg_drew(connection_fds[1], &win, 0, first_paint_r * GLYPH_HEIGHT, win.width, (last_paint_r - first_paint_r + 1) * GLYPH_HEIGHT))
        return 0;
      copy_owed = true;
      need_paint = false;
    }
    else {
      lost_screen = true;
    }
  }
}

static void blit_glyph(int r, int c, unsigned char ch, unsigned char color)
{
  if (color >= PALETTE_SIZE) 
    return;

  uint32_t color_val = palette[color];

  const uint8_t *glyph = &font8x16[ch * GLYPH_HEIGHT];

  for (int i = 0; i < GLYPH_HEIGHT; i ++) {
    uint32_t *line = (uint32_t *)(base + (r * GLYPH_HEIGHT + i) * pitch);
    for (int b = 0; b < GLYPH_WIDTH; b++) {
      int val = (glyph[i] >> (7 - b)) & 1;

      if (!val) {
        line[c * GLYPH_WIDTH + b] = palette[BLACK];
        continue;
      }
      
      line[c * GLYPH_WIDTH + b] = color_val;
    }
  }
}

static void draw_cursor(void)
{
  uint32_t color_val = palette[WHITE];
  int screen_row = row + view_offset;

  cursor_col = col;
  cursor_row = row;

  if (screen_row >= rows)
    return;

  for(int r = 0; r < GLYPH_HEIGHT; r++){
    uint32_t *line = (uint32_t *)(base + (screen_row * GLYPH_HEIGHT + r) * pitch);
    for (int b = 0; b < GLYPH_WIDTH; b++) {

      line[col * GLYPH_WIDTH + b] = color_val;
    }
  }

  if (shadow[row * max_cols + col].c != ' ') {
    const uint8_t *glyph = &font8x16[shadow[row*max_cols+col].c * GLYPH_HEIGHT];
    for (int r = 0; r < GLYPH_HEIGHT; r++) {
      uint32_t *line = (uint32_t *)(base + (screen_row * GLYPH_HEIGHT + r) * pitch);
      for (int b = 0; b < GLYPH_WIDTH; b++) {
        int val = (glyph[r] >> (7 - b)) & 1;
        if (val) 
          line[col * GLYPH_WIDTH + b] = palette[BLACK];
      }
    }
  }
}

static void paint_row(uint32_t r) 
{
  int logical = count + (int) r - view_offset;

  FBChar *src;
  if (logical < count)
    src = &history[((head - count + logical + HISTORY_LINES) % HISTORY_LINES) * max_cols];
  else
    src = &shadow[(logical - count) * max_cols];

  for (int c = 0; c < cols; c++) {
    blit_glyph(r, c, src[c].c, src[c].color);
  }
}

static void paint(void)
{
  first_paint_r = rows;
  last_paint_r = 0;
  changed_rows[cursor_row] = true;
  for (int r = 0; r < rows; r++) {
    int logical = count + r - view_offset;

    if (logical < count) {
      paint_row(r);
      if (r < first_paint_r)
        first_paint_r = r;
      if (r > last_paint_r)
        last_paint_r = r;
      continue;
    }

    int shadow_row = logical - count;
    if (changed_rows[shadow_row]) {
      paint_row(r);
      if (r < first_paint_r)
        first_paint_r = r;
      if (r > last_paint_r)
        last_paint_r = r;
      changed_rows[shadow_row] = false;
    }
  
    if (row + view_offset < rows){
      if (row + view_offset < first_paint_r)
        first_paint_r = row + view_offset;
      if (row + view_offset > last_paint_r)
        last_paint_r = row + view_offset;
    }
  }
  

  draw_cursor();
}

static void mark_char(uint32_t r, uint32_t c, unsigned char ch, unsigned char clr)
{
  if (r >= rows || c >= cols)
    return;
  shadow[r * max_cols + c].c = ch;
  shadow[r * max_cols + c].color = clr;

  changed_rows[r] = true;
}

static void push_row_to_history(uint32_t r)
{
  memcpy(&history[head*max_cols], &shadow[r * max_cols], max_cols * sizeof(FBChar));
  head = (head + 1) % HISTORY_LINES;
  if (count < HISTORY_LINES)
    count++;
}

static void scroll(void)
{
  push_row_to_history(0);

  for (int r = 1; r < rows; r++) {
    for (int c = 0; c < max_cols; c++){
      FBChar curr = shadow[r * max_cols + c];
      shadow[(r-1) * max_cols + c].c = curr.c;
      shadow[(r-1) * max_cols + c].color = curr.color;
    }
  }
  
  FBChar blank;
  blank.c = ' ';
  blank.color = 0;
  for (int c = 0; c < max_cols; c++) {
    shadow[(rows-1) * max_cols + c].c = blank.c;
    shadow[(rows-1) * max_cols + c].color = blank.color;
  }
  
  row = rows-1;
  col = 0;

  for (uint32_t r = 0; r < rows; r++) {
    changed_rows[r] = true;
  }
}

static void put_char(unsigned char c)
{
  if (c != '\b' && c != '\n') {
    mark_char(row, col, c, curr_clr);
    col++;
  }
  else if (c == '\b') {
    if (col > 0)
      col--;
    mark_char(row, col, ' ', 0);
  }
  else {
    row++;
    col = 0;
  }

  if (col >= cols) {
    col = 0;
    row++;
  }
  if (row >= rows) {
    row--;
    scroll();
  }
}

static void clear(void)
{
  for (uint32_t r = 0; r < rows; r++) {
    for (uint32_t c = 0; c < max_cols; c++) {
      shadow[r * max_cols + c].c = ' ';
      shadow[r * max_cols + c].color = 0;
    }
    changed_rows[r] = true;
  }
}

static void set_rowcol(uint32_t r, uint32_t c)
{
  if (r >= rows || c >= cols) 
    return;

  row = r;
  col = c;
}

static void set_color(unsigned char clr) 
{
  if (clr >= PALETTE_SIZE)
    return;
  curr_clr = clr;
}

static void parse_byte(uint8_t b)
{
  if (mode == MODE_PLAIN) {
    if (b == ESC_PREFIX[0]){
      mode = MODE_SAW_ESC;
      return;
    }
    put_char(b);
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
    put_char(b);
  }
  else {
    if (isalpha(b)) {
      if (b == 'm') {
        uint32_t clr_n = nums[0];
        if (clr_n == 0 || clr_n == 39) {
          set_color(WHITE);
        }
        else if (clr_n >= 30 && clr_n <= 37) {
          set_color(esc_clr_palette_foregrnd[clr_n - 30].fb_clr);
        }
        else if (clr_n >= 90 && clr_n <= 97) {
          set_color(esc_clr_palette_bright[clr_n - 90].fb_clr);
        }
      }
      else if (b == 'H') {
        uint32_t r = nums[0];
        uint32_t c = nums[1];
        if (r == 0)
          r = 1;
        if (c == 0)
          c = 1;
        set_rowcol(r-1, c-1);
      }
      else if (b == 'J') {
        if (nums[0] == 2) {
          clear();
        }
      }
      else if (b == 'n') {
        if (nums[0] == 6) {
          send_rowcol_dims(false);
        }
      }
      else if (b == 't') {
        if (nums[0] == 18) {
          send_rowcol_dims(true);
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
static void scrollback(int delta)
{
  int off = view_offset + delta;

  if (off > count) off = count;
  if (off < 0) off = 0;
  if (off == view_offset) return;
  view_offset = off;
  need_paint = true;
  for (uint32_t r = 0; r < rows; r++) {
    changed_rows[r] = true;
  }
}

static void key_event_to_bytes(KeyEvent *e, uint8_t *dest, uint32_t *len_out)
{
  if (e->released){
    *len_out = 0;
    return;
  }
  for (uint32_t i = 0; i < KEY_SEQ_COUNT; i++) {
    if (key_seqs[i].code == e->code) {
      uint32_t j = 0;
      while (j < ANSI_KEY_MAX_LEN && key_seqs[i].seq[j]) {
        dest[j] = key_seqs[i].seq[j];
        j++;
      }
      *len_out = j;
      return;
    }
  }
  if (!e->c){
    *len_out = 0;
    return;
  }

  dest[0] = e->c;
  *len_out = 1;

  if (((e->mod_flags & MOD_RCTRL) || (e->mod_flags & MOD_LCTRL)) && isalpha(e->c)){
    dest[0] &= CTRL_MODIFY_MASK;
  }
}

static void send_rowcol_dims(bool is_dims)
{
  uint8_t buf[32] = {ESC_PREFIX[0], '['};
  uint32_t buf_idx = 2;

  if (is_dims){
    buf[buf_idx++] = '8';
    buf[buf_idx++] = ';';
    
    uint8_t rows_digits[11];
    uint32_t rows_len = uint32_to_digits(rows, rows_digits);

    for (uint32_t  i = 0; i < rows_len; i++) {
      buf[buf_idx++] = rows_digits[i];
    }

    buf[buf_idx++] = ';';

    uint8_t cols_digits[11];
    uint32_t cols_len = uint32_to_digits(cols, cols_digits);

    for (uint32_t  i = 0; i < cols_len; i++) {
      buf[buf_idx++] = cols_digits[i];
    }

    buf[buf_idx++] = 't';
  }
  else{
    uint8_t row_digits[11];
    uint32_t row_len = uint32_to_digits(row + 1, row_digits);
    
    for (uint32_t  i = 0; i < row_len; i++) {
      buf[buf_idx++] = row_digits[i];
    }

    buf[buf_idx++] = ';';

    uint8_t col_digits[11];
    uint32_t col_len = uint32_to_digits(col + 1, col_digits);

    for (uint32_t  i = 0; i < col_len; i++) {
      buf[buf_idx++] = col_digits[i];
    }

    buf[buf_idx++] = 'R';
  }

  write_fd(child_fd_in, buf, buf_idx);
}

static void resize_term(int new_rows, int new_cols)
{
  if (row == cut_row && col == cut_col)
    col = real_col;
  if (new_rows < 1)
    new_rows = 1;
  if (new_rows > max_rows)
    new_rows = max_rows;
  if (new_cols < 1)
    new_cols = 1;
  if (new_cols > max_cols)
    new_cols = max_cols;

  if (row >= new_rows){
    uint32_t mv_amt = row - (new_rows - 1);
    for (int r = 0; r < mv_amt; r++)
      push_row_to_history(r);

    for (int r = mv_amt; r < rows; r++) {
      memcpy(&shadow[(r - mv_amt) * max_cols], &shadow[r * max_cols], max_cols * sizeof(FBChar));
    }

    row -= mv_amt;
  }
  
  for (int r = new_rows; r < max_rows; r++) {
    for(int c = 0; c < max_cols; c++) {
      shadow[r * max_cols + c].c = ' ';
      shadow[r * max_cols + c].color = 0;
    }
  }


  if (new_rows > rows) {
    uint32_t mv_amt = new_rows - rows;
    if (count < mv_amt)
      mv_amt = count;

    for (int r = rows-1; r >= 0; r--) {
      memcpy(&shadow[(r + mv_amt) * max_cols],&shadow[r * max_cols], max_cols * sizeof(FBChar));
    }

    for (int r = 0; r < mv_amt; r++) {
      memcpy(&shadow[r * max_cols], &history[((head - mv_amt + r + HISTORY_LINES) % HISTORY_LINES) * max_cols], max_cols * sizeof(FBChar));
    }

    head = (head  - mv_amt + HISTORY_LINES) % HISTORY_LINES;
    count -= mv_amt;
    row += mv_amt;
  }

  cols = new_cols;
  real_col = col;
  if (col >= cols)
    col = cols-1;
  cut_row = row;
  cut_col = col;
  rows = new_rows;

  view_offset = 0;
  cursor_row = row;
  cursor_col = col;
  
  for (int r= 0; r < rows; r++)
    changed_rows[r] = true;
}
