#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>
#include <stdbool.h>
#include "drivers/keyboard/keyboard.h"

#define MOD_LSHIFT (1)
#define MOD_RSHIFT (1 << 1)
#define MOD_LCTRL (1 << 2)
#define MOD_RCTRL (1 << 3)
#define MOD_LALT (1 << 4)
#define MOD_RALT (1 << 5)
#define MOD_LGUI (1 << 6)
#define MOD_RGUI (1 << 7)
#define MOD_CAPSLOCK (1 << 8)
#define MOD_NUMLOCK (1 << 9)
#define MOD_SCROLLLOCK (1 << 10)

#define FLAG_GOT_SCREEN (1u << 31)
#define FLAG_LOST_EVENTS (1u << 30)

#define LMB_BIT 1
#define RMB_BIT (1 << 1)
#define MMB_BIT (1 << 2)
#define X_SIGN_BIT (1 << 4)
#define Y_SIGN_BIT (1 << 5)


typedef struct {
  KeyCode code;
  bool released;
  
  unsigned char c;
  uint32_t mod_flags; // modifier keys which are on (and also flags)
} __attribute__((packed)) KeyEvent;

typedef struct {
  uint8_t buttons;
  uint32_t mod_flags;

  int16_t x;
  int16_t y;
  int16_t wheel_diff;
} __attribute__((packed)) MouseEvent;

#endif
