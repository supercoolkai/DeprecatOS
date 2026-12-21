#include "process/channel/channel.h"
#include "process/fd/fd.h"
#include "memory/heap/kernelHeap.h"

#include <stddef.h>

Channel *make_channel(void)
{
  Channel *c = kmalloc(sizeof(Channel));
  if (!c) {
    return NULL;
  }

  for (uint32_t i = 0; i < CHANNEL_BUF_SIZE; i++) {
    c->buf[i] = 0;
  }

  c->buf_len = 0;
  c->read_idx = 0;
  c->write_idx = 0;
  c->writer_cnt = 0;
  c->reader_cnt = 0;

  return c;
}

void inc_channel_user_cnt(Channel *c, uint32_t type)
{
  if (type == FILE_CHANNEL_READ) {
    c->reader_cnt++;
  }
  else if (type == FILE_CHANNEL_WRITE) {
    c->writer_cnt++;
  }
}

bool dec_channel_user_cnt(Channel *c, uint32_t type)
{
  if (type == FILE_CHANNEL_READ && c->reader_cnt > 0) {
    c->reader_cnt--;
  }
  else if (type == FILE_CHANNEL_WRITE && c->writer_cnt > 0) {
    c->writer_cnt--;
  }

  if (c->reader_cnt == 0 && c->writer_cnt == 0){
    kfree(c);
    return false;
  }
  return true;
}
