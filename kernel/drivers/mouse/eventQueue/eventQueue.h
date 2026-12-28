#ifndef MOUSE_EVENT_QUEUE_H
#define MOUSE_EVENT_QUEUE_H

#include <stdint.h>
#include "keys/input.h"

#define MOUSE_EVENT_QUEUE_SIZE 512

typedef struct {
  MouseEvent clicks[MOUSE_EVENT_QUEUE_SIZE];
  uint32_t head;
  uint32_t tail;
} MouseEventQueue; //NOTE: head and tail are positions in the array

void mq_clear(void);
bool mq_is_empty(void);
void mq_push(MouseEvent event);
uint32_t mq_take(MouseEvent *buf, uint32_t len);
uint32_t mq_get_addr(void);

#endif
