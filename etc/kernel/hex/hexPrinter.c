#include "hex/hexPrinter.h"
#include <stdint.h>
#include "ansi/ansi.h"
#include "kprintf/kprintf.h"


void print_hex(uint32_t v, unsigned char clr)
{
  kprintf(get_fb_color_ansi(clr));
  for (int i=7; i >= 0; i--) {
    uint8_t nib = (v >> (i*4)) & 0xF; 
    char c = "0123456789ABCDEF"[nib];
   
    kprintf_len((const char *)&c , 1);
  }
  kprintf(ANSI_RESET);
}
