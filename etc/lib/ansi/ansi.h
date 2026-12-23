#ifndef ANSI_H
#define ANSI_H

#include "colors/colors.h"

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

typedef struct {
  const char *esc_clr;
  unsigned char fb_clr;
} PrintfColor;

extern PrintfColor esc_clr_palette_foregrnd[];

#endif
