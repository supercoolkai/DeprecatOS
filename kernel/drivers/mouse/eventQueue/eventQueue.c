#include "drivers/mouse/eventQueue/eventQueue.h"

static MouseEventQueue mouse_queue;

void mq_clear(void)
{
  mouse_queue.head = 0;
  mouse_queue.tail = 0;
}

bool mq_is_empty(void)
{
  return mouse_queue.head == mouse_queue.tail;
}

void mq_push(MouseEvent event) 
{
  uint32_t next = (mouse_queue.head + 1) % MOUSE_EVENT_QUEUE_SIZE;
  if (next == mouse_queue.tail) {
    mq_clear();
    next = 1;
    event.mod_flags |= FLAG_LOST_EVENTS;
  }
  mouse_queue.clicks[mouse_queue.head] = event;
  mouse_queue.head = next;
}

uint32_t mq_take(MouseEvent *buf, uint32_t len)
{
  uint32_t cnt = 0;
  while (mouse_queue.tail != mouse_queue.head && cnt < len) {
    buf[cnt] = mouse_queue.clicks[mouse_queue.tail];
    mouse_queue.tail = (mouse_queue.tail + 1) % MOUSE_EVENT_QUEUE_SIZE;
    cnt++;
  }

  return cnt;
}

uint32_t mq_get_addr(void)
{
  return (uint32_t)(&mouse_queue);
}
