#ifndef KEY_EVENT_QUEUE_H
#define KEY_EVENT_QUEUE_H

#include "keys/input.h"
#include <stdbool.h>
#include <stdint.h>

#define KEY_EVENT_QUEUE_SIZE 512

typedef struct {
  KeyEvent keys[KEY_EVENT_QUEUE_SIZE];
  uint32_t head;
  uint32_t tail;
} KeyEventQueue; //NOTE: head and tail are positions in the array

void kq_clear(void);
bool kq_is_empty(void);
void kq_push(KeyEvent event);
uint32_t kq_take(KeyEvent *buf, uint32_t len);
uint32_t kq_get_addr(void);

#endif
