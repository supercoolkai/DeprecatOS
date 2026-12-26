#include "ansi/ansi.h"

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
