#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

// -- ports --
#define PS2_DATA 0x60
#define PS2_STATUS 0x64
#define PS2_CMD 0x64

// -- ctrl cmds --
#define PS2_READ_CFG_BYTE 0x20
#define PS2_WRITE_CFG_BYTE 0x60

#define MOUSE_PORT_OFF 0xA7
#define MOUSE_PORT_ON 0xA8

#define KEYBOARD_PORT_OFF 0xAD
#define KEYBOARD_PORT_ON 0xAE

#define PS2_CMD_SEL_MOUSE 0xD4 // NOTE: no keyboard, keyboard is default

// -- mouse cmds --
#define MOUSE_USE_DEFAULT_SETTINGS 0xF6
#define MOUSE_SET_SAMPLE_RATE 0xF3 // NOTE: valid values are: 10, 20, 40, 60, 80, 100, 200
#define MOUSE_GET_ID 0xF2
#define MOUSE_ENABLE_DATA_REPORTING 0xF4
#define MOUSE_DISABLE_DATA_REPORTING 0xF5

// -- responses --
#define PS2_ACK 0xFA // NOTE: OK

// -- status bits --
#define OUTPUT_BUFFER_STATUS 1
#define INPUT_BUFFER_STATUS (1 << 1)

// -- config bits --
#define KEYBOARD_INTERRUPT 1
#define MOUSE_INTERRUPT (1 << 1)
#define KEYBOARD_CLOCK (1 << 4)
#define MOUSE_CLOCK (1 << 5)
#define KEYBOARD_TRANSLATION (1 << 6)

// -- mouse types --
#define MOUSE_SCROLL_TYPE 0x03


uint8_t ps2_identify(void);
void mouse_init(void);
void mouse_irq_handler(void);
void mouse_handler(void);

#endif
