#include "drivers/keyboard/eventQueue/eventQueue.h"

static KeyEventQueue key_queue;

void kq_clear(void)
{
  key_queue.head = 0;
  key_queue.tail = 0;
}

bool kq_is_empty(void)
{
  return key_queue.head == key_queue.tail;
}

void kq_push(KeyEvent event) 
{
  uint32_t next = (key_queue.head + 1) % KEY_EVENT_QUEUE_SIZE;
  if (next == key_queue.tail) {
    kq_clear();
    next = 1;
    event.mod_flags |= FLAG_LOST_EVENTS;
  }
  key_queue.keys[key_queue.head] = event;
  key_queue.head = next;
}

uint32_t kq_take(KeyEvent *buf, uint32_t len)
{
  uint32_t cnt = 0;
  while (key_queue.tail != key_queue.head && cnt < len) {
    buf[cnt] = key_queue.keys[key_queue.tail];
    key_queue.tail = (key_queue.tail + 1) % KEY_EVENT_QUEUE_SIZE;
    cnt++;
  }

  return cnt;
}

uint32_t kq_get_addr(void)
{
  return (uint32_t)(&key_queue);
}
