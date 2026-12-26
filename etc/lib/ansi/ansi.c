#include "ansi/ansi.h"
#include "keys/ctrlkeys.h"

PrintfColor esc_clr_palette_foregrnd[] = {
  {"30", BLACK},
  {"31", RED},
  {"32", GREEN},
  {"33", YELLOW},
  {"34", BLUE},
  {"35", MAGENTA},
  {"36", CYAN},
  {"37", WHITE},
  {"39", WHITE},
};

PrintfColor esc_clr_palette_bright[] = {
  {"90", DARK_GRAY},
  {"91", LIGHT_RED},
  {"92", LIGHT_GREEN},
  {"93", YELLOW},
  {"94", LIGHT_BLUE},
  {"95", LIGHT_MAGENTA},
  {"96", LIGHT_CYAN},
  {"97", WHITE},
};

const key_seq key_seqs[KEY_SEQ_COUNT] = {
  {KEY_UP, ANSI_KEY_UP, CTRL_KEY_UP},
  {KEY_DOWN, ANSI_KEY_DOWN, CTRL_KEY_DOWN},
  {KEY_RIGHT, ANSI_KEY_RIGHT, CTRL_KEY_RIGHT},
  {KEY_LEFT, ANSI_KEY_LEFT, CTRL_KEY_LEFT},
  {KEY_HOME, ANSI_KEY_HOME, CTRL_KEY_HOME},
  {KEY_END, ANSI_KEY_END, CTRL_KEY_END},
  {KEY_INSERT, ANSI_KEY_INSERT, 0},
  {KEY_DELETE, ANSI_KEY_DELETE, CTRL_KEY_DELETE},
  {KEY_PGUP, ANSI_KEY_PGUP, CTRL_KEY_PGUP},
  {KEY_PGDN, ANSI_KEY_PGDN, CTRL_KEY_PGDN},
};
