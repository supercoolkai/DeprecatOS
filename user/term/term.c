#include "term/term.h"
#include "ansi/ansi.h"
#include "isalpha/isalpha.h"
#include "ulib/malloc/malloc.h"
#include "colors/colors.h"
#include "sys/syscall.h"
#include "userland/syscall/syscallController.h"
#include "drivers/fb/fbController.h"
#include "colors/palette.h"
#include "errors.h"
#include <stdbool.h>

#define MAX_ESC_NUMS 4

extern uint8_t font8x16[];

static FBChar *shadow;
static bool *changed_rows;

static uint32_t base;
static uint32_t pitch;
static uint32_t width;
static uint32_t height;

static int col;
static int row;
static int cursor_col;
static int cursor_row;
static int cols;
static int rows;

static unsigned char curr_clr;

typedef enum parser_mode{
  MODE_PLAIN,
  MODE_SAW_ESC,
  MODE_COLLECT_CODE,
} parser_mode;

static parser_mode mode;
static uint32_t nums[MAX_ESC_NUMS];
static uint32_t num_i;

static uint8_t parse_buf[4096];

static void parse_byte(uint8_t b);
static void paint(void);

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
  
  cols = width/GLYPH_WIDTH;
  rows = height/GLYPH_HEIGHT;

  curr_clr = PALETTE_SIZE - 1;
  
  shadow = malloc(rows * cols * sizeof(FBChar));
  for (uint32_t i = 0; i < rows * cols; i++) {
    shadow[i] = (FBChar) {0, 0};
  }

  changed_rows = malloc(rows);
  for (uint32_t i = 0; i < rows; i++) {
    changed_rows[i] = true;
  }

  mode = MODE_PLAIN;
  
  request_screen();

  return true;
}

int main(int argc, char **argv)
{
  if (!setup()) {
    return 0;
  }

  uint32_t fds[2];
  if (create_channel(fds) == SYSCALL_ERROR) {
    return 0;
  }
  
  uint32_t child_pid = fork();
  if (child_pid == SYSCALL_ERROR) {
    return 0;
  }
  
  if (child_pid == 0) {
    if (dup_fd(fds[1], 1) == SYSCALL_ERROR) {
      return 0;
    }
    if (fds[1] != 1) {
      close_fd(fds[1]);
    }
    if (fds[0] != 1) {
      close_fd(fds[0]);
    }

    char *args[] = {"/bin/depsh"};
    exec("/bin/depsh", args, 1);
    return 0;
  }
  if (close_fd(fds[1]) == SYSCALL_ERROR)
    return 0;
  
  bool lost_screen = false;

  for (;;) {
    uint32_t c = read_fd_chunk(fds[0], parse_buf, sizeof(parse_buf));
    if (c == 0 || c == SYSCALL_ERROR)
      return 0;
    for (uint32_t i = 0; i < c; i++) {
      parse_byte(parse_buf[i]);
    }
    if (start_drawing(false) == 1) {
      if (lost_screen) {
        for (uint32_t r = 0; r < rows; r++) {
          changed_rows[r] = true;
        }
        lost_screen = false;
      }
      paint();
      done_drawing();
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

  for(int r = 0; r < GLYPH_HEIGHT; r++){
    uint32_t *line = (uint32_t *)(base + (row * GLYPH_HEIGHT + r) * pitch);
    for (int b = 0; b < GLYPH_WIDTH; b++) {

      line[col * GLYPH_WIDTH + b] = color_val;
    }
  }

  if (shadow[row * cols + col].c != ' ') {
    const uint8_t *glyph = &font8x16[shadow[row*cols+col].c * GLYPH_HEIGHT];
    for (int r = 0; r < GLYPH_HEIGHT; r++) {
      uint32_t *line = (uint32_t *)(base + (row * GLYPH_HEIGHT + r) * pitch);
      for (int b = 0; b < GLYPH_WIDTH; b++) {
        int val = (glyph[r] >> (7 - b)) & 1;
        if (val) 
          line[col * GLYPH_WIDTH + b] = palette[BLACK];
      }
    }
  }

  cursor_col = col;
  cursor_row = row;
}

static void paint_row(uint32_t r) 
{
  for (uint32_t c = 0; c < cols; c++) {
    blit_glyph(r, c, shadow[r * cols + c].c, shadow[r * cols + c].color);
  }
}

static void paint(void)
{
  changed_rows[cursor_row] = true;
  for (uint32_t r = 0; r < rows; r++) {
    if (changed_rows[r]) {
      paint_row(r);
      changed_rows[r] = false;
    }
  }

  draw_cursor();
}

static void mark_char(uint32_t r, uint32_t c, unsigned char ch, unsigned char clr)
{
  if (r >= rows || c >= cols)
    return;
  shadow[r * cols + c].c = ch;
  shadow[r * cols + c].color = clr;

  changed_rows[r] = true;
}

static void scroll(void)
{
  for (int r = 1; r < rows; r++) {
    for (int c = 0; c < cols; c++){
      FBChar curr = shadow[r * cols + c];
      shadow[(r-1) * cols + c].c = curr.c;
      shadow[(r-1) * cols + c].color = curr.color;
    }
  }
  
  FBChar blank;
  blank.c = ' ';
  blank.color = 0;
  for (int c = 0; c < cols; c++) {
    shadow[(rows-1) * cols + c].c = blank.c;
    shadow[(rows-1) * cols + c].color = blank.color;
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
    for (uint32_t c = 0; c < cols; c++) {
      mark_char(r, c, ' ', 0);
    }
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
