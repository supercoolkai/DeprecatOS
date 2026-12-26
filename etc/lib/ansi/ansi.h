#ifndef ANSI_H
#define ANSI_H

#include "colors/colors.h"
#include "keys/input.h"

#define ESC_PREFIX "\x1b"
#define ESC_SUFFIX_LEN 5

#define ANSI_BLACK ESC_PREFIX "[30m"
#define ANSI_RED ESC_PREFIX "[31m"
#define ANSI_GREEN ESC_PREFIX "[32m"
#define ANSI_YELLOW ESC_PREFIX "[33m"
#define ANSI_BLUE ESC_PREFIX "[34m"
#define ANSI_MAGENTA ESC_PREFIX "[35m"
#define ANSI_CYAN ESC_PREFIX "[36m"
#define ANSI_WHITE ESC_PREFIX "[37m"
#define ANSI_RESET ESC_PREFIX "[39m"

#define ANSI_BRIGHT_BLACK ESC_PREFIX "[90m"
#define ANSI_BRIGHT_RED ESC_PREFIX "[91m"
#define ANSI_BRIGHT_GREEN ESC_PREFIX "[92m"
#define ANSI_BRIGHT_YELLOW ESC_PREFIX "[93m"
#define ANSI_BRIGHT_BLUE ESC_PREFIX "[94m"
#define ANSI_BRIGHT_MAGENTA ESC_PREFIX "[95m"
#define ANSI_BRIGHT_CYAN ESC_PREFIX "[96m"
#define ANSI_BRIGHT_WHITE ESC_PREFIX "[97m"

#define ANSI_KEY_UP ESC_PREFIX "[A"
#define ANSI_KEY_DOWN ESC_PREFIX "[B"
#define ANSI_KEY_RIGHT ESC_PREFIX "[C"
#define ANSI_KEY_LEFT ESC_PREFIX "[D"
#define ANSI_KEY_HOME ESC_PREFIX "[H"
#define ANSI_KEY_END ESC_PREFIX "[F"
#define ANSI_KEY_INSERT ESC_PREFIX "[2~"
#define ANSI_KEY_DELETE ESC_PREFIX "[3~"
#define ANSI_KEY_PGUP ESC_PREFIX "[5~"
#define ANSI_KEY_PGDN ESC_PREFIX "[6~"
#define ANSI_KEY_MAX_LEN 4

#define MAX_ESC_NUMS 4

typedef struct {
  KeyCode code;
  const char *seq;
  uint8_t ctrl_key;
} key_seq;

#define KEY_SEQ_COUNT 10

extern const key_seq key_seqs[KEY_SEQ_COUNT];

typedef struct {
  const char *esc_clr;
  unsigned char fb_clr;
} PrintfColor;

// NOTE: for parsing ansi esc codes
typedef enum parser_mode{
  MODE_PLAIN,
  MODE_SAW_ESC,
  MODE_COLLECT_CODE,
} parser_mode;

extern PrintfColor esc_clr_palette_foregrnd[];
extern PrintfColor esc_clr_palette_bright[];

#define FB_CLR_COUNT 16

extern const char *const fb_clr_to_ansi[FB_CLR_COUNT];
const char *get_fb_color_ansi(unsigned char clr);

#endif
