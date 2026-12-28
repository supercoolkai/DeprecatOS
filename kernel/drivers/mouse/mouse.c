#include "drivers/mouse/mouse.h"
#include "idt/idtController.h"
#include "portio/portio.h"
#include "errors.h"
#include "drivers/keyboard/keyboard.h"
#include "drivers/mouse/eventQueue/eventQueue.h"
#include "drivers/fb/fbController.h"
#include "process/scheduler/scheduler.h"

#include <stdbool.h>

#define IDENTIFY_TIMEOUT_TRIES 100000
#define MOUSE_REPORT_PACKET_MAX_SIZE 4
#define MOUSE_REPORT_PACKET_MIN_SIZE 3
#define EXTRACT_BUTTONS_MASK (LMB_BIT | RMB_BIT | MMB_BIT)

static uint8_t mouse_type;
static uint32_t mouse_report_packet_size = MOUSE_REPORT_PACKET_MIN_SIZE;

static bool ps2_output_buffer_full(void)
{
  return (inb(PS2_STATUS) & OUTPUT_BUFFER_STATUS);
}

static bool ps2_input_buffer_clear(void)
{
  return !(inb(PS2_STATUS) & INPUT_BUFFER_STATUS);
}

static bool ps2_wait_input_clear(void)
{
  for (uint32_t i = 0; i < IDENTIFY_TIMEOUT_TRIES; i++) {
    if (ps2_input_buffer_clear())
      return true;
  }

  return false;
}

static bool ps2_wait_output_full(void)
{
  for (uint32_t i = 0; i < IDENTIFY_TIMEOUT_TRIES; i++) {
    if (ps2_output_buffer_full())
      return true;
  }

  return false;
}

static bool send_ps2_cmd_wait(uint8_t cmd)
{
  if (!ps2_wait_input_clear())
    return false;

  outb(PS2_CMD, cmd);

  return true;
}

static bool send_mouse_cmd_wait(uint8_t cmd)
{
  uint8_t ack_test = 0;

  if (!ps2_wait_input_clear())
    return false;

  outb(PS2_CMD, PS2_CMD_SEL_MOUSE);

  if (!ps2_wait_input_clear())
    return false;

  outb(PS2_DATA, cmd);

  for (uint32_t i = 0; i < IDENTIFY_TIMEOUT_TRIES && ack_test != PS2_ACK; i++) {
    if (ps2_output_buffer_full())
      ack_test = inb(PS2_DATA);
  }

  return ack_test == PS2_ACK;
}

static void flush_out_buf(void)
{
  for (uint32_t i = 0; i < IDENTIFY_TIMEOUT_TRIES && ps2_output_buffer_full(); i++)
    inb(PS2_DATA);
}

uint8_t ps2_identify(void)
{
  if (!send_mouse_cmd_wait(MOUSE_DISABLE_DATA_REPORTING)){ // disable so it doesnt get garbled 
    return PS2_IDENTIFY_FAILED;
  }

  if (!send_mouse_cmd_wait(MOUSE_GET_ID)){
    send_mouse_cmd_wait(MOUSE_ENABLE_DATA_REPORTING);
    return PS2_IDENTIFY_FAILED;
  }
  
  uint8_t identify_byte = PS2_IDENTIFY_FAILED;
  if (ps2_wait_output_full())
    identify_byte = inb(PS2_DATA);

  if (identify_byte == PS2_IDENTIFY_FAILED){
    send_mouse_cmd_wait(MOUSE_ENABLE_DATA_REPORTING);
    return PS2_IDENTIFY_FAILED;
  }
  
  send_mouse_cmd_wait(MOUSE_ENABLE_DATA_REPORTING); // re-enable normal functioning
  
  return identify_byte;
}

void mouse_init(void)
{
  // TODO: Whenever i add USB support (Possibly never), init USB here
  // TODO: Check whether PS/2 exists using APCI when i add it (possibly never, once again)
  
  if (!send_ps2_cmd_wait(KEYBOARD_PORT_OFF) || !send_ps2_cmd_wait(MOUSE_PORT_OFF))
    goto fail;

  flush_out_buf();
  
  if (!ps2_wait_input_clear())
    goto fail;
  
  if (!send_ps2_cmd_wait(PS2_READ_CFG_BYTE))
    goto fail;

  if (!ps2_wait_output_full())
    goto fail;

  uint8_t cfg_byte = inb(PS2_DATA);

  cfg_byte &= ~KEYBOARD_INTERRUPT;
  cfg_byte &= ~MOUSE_INTERRUPT;
  cfg_byte &= ~MOUSE_CLOCK;
  
  if (!ps2_wait_input_clear())
    goto fail;

  if (!send_ps2_cmd_wait(PS2_WRITE_CFG_BYTE))
    goto fail;

  if (!ps2_wait_input_clear())
    goto fail;
  outb(PS2_DATA, cfg_byte);

  send_ps2_cmd_wait(MOUSE_PORT_ON);
  send_mouse_cmd_wait(MOUSE_USE_DEFAULT_SETTINGS);
  send_mouse_cmd_wait(MOUSE_SET_SAMPLE_RATE);
  send_mouse_cmd_wait(200);
  send_mouse_cmd_wait(MOUSE_SET_SAMPLE_RATE);
  send_mouse_cmd_wait(100);
  send_mouse_cmd_wait(MOUSE_SET_SAMPLE_RATE);
  send_mouse_cmd_wait(80);

  mouse_type = ps2_identify();

  if (mouse_type == MOUSE_SCROLL_TYPE)
    mouse_report_packet_size = MOUSE_REPORT_PACKET_MAX_SIZE;

  cfg_byte |= KEYBOARD_INTERRUPT;

  if (mouse_type == PS2_IDENTIFY_FAILED)
    cfg_byte |= MOUSE_CLOCK;
  else
    cfg_byte |= MOUSE_INTERRUPT;

  flush_out_buf();

  if (!ps2_wait_input_clear())
    goto fail;

  if (!send_ps2_cmd_wait(PS2_WRITE_CFG_BYTE))
    goto fail;

  if (!ps2_wait_input_clear())
    goto fail;
  outb(PS2_DATA, cfg_byte);

  send_ps2_cmd_wait(KEYBOARD_PORT_ON);

  return;

fail:
  send_ps2_cmd_wait(KEYBOARD_PORT_ON);
}

void mouse_irq_handler(void)
{
  mouse_handler();
  outb(PIC1_CMD, PIC_EOI);
  outb(PIC2_CMD, PIC_EOI);
}

void mouse_handler(void)
{
  static uint8_t report[MOUSE_REPORT_PACKET_MAX_SIZE] = {0};
  static uint32_t report_idx = 0;
  uint8_t byte = inb(PS2_DATA);
  if (report_idx == 0 && !(byte & (1 << 3))) 
    return;
  report[report_idx++] = byte;

  if (report_idx < mouse_report_packet_size)
    return;

  report_idx = 0;

  MouseEvent event;
  event.buttons = report[0] & EXTRACT_BUTTONS_MASK;
  event.x = report[1];
  if (report[0] & X_SIGN_BIT)
    event.x -= 256;
  event.y = report[2];
  if (report[0] & Y_SIGN_BIT)
    event.y -= 256;
  event.y = -event.y;
  event.mod_flags = get_mod_flags();
  event.wheel_diff = 0;

  if (mouse_report_packet_size == MOUSE_REPORT_PACKET_MAX_SIZE) {
    event.wheel_diff = (int8_t) report[3];
  }

  screen_holder *holder = fb_get_holder();
  if (holder && holder->pid) {
    mq_push(event);
    wake(mq_get_addr());
    selwake();
  }
}
