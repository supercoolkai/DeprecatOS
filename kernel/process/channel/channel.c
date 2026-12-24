#include "process/channel/channel.h"
#include "process/fd/fd.h"
#include "process/scheduler/scheduler.h"
#include "memory/heap/kernelHeap.h"
#include "mem/mem.h"
#include "min/min.h"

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
  if (type & FILE_CHANNEL_READ) {
    c->reader_cnt++;
  }
  else if (type & FILE_CHANNEL_WRITE) {
    c->writer_cnt++;
  }
}

bool dec_channel_user_cnt(Channel *c, uint32_t type)
{
  if ((type & FILE_CHANNEL_READ) && c->reader_cnt > 0) {
    c->reader_cnt--;
  }
  else if ((type & FILE_CHANNEL_WRITE) && c->writer_cnt > 0) {
    c->writer_cnt--;
  }

  if (c->reader_cnt == 0 && c->writer_cnt == 0){
    kfree(c);
    return false;
  }
  
  if (c->reader_cnt == 0 || c->writer_cnt == 0) {
    wake((uint32_t) c);
    selwake();
  }

  return true;
}

uint32_t read_channel(Channel *c, uint8_t *dest, uint32_t len)
{
  uint32_t cnt = min(len, c->buf_len);
  uint32_t first_run_len = min(CHANNEL_BUF_SIZE - c->read_idx, cnt);

  memcpy(dest, (const uint8_t *)((uint32_t)c->buf + c->read_idx), first_run_len);
  memcpy((uint8_t *)((uint32_t) dest + first_run_len), (const uint8_t *)c->buf, cnt - first_run_len);

  c->read_idx += cnt;
  if (c->read_idx >= CHANNEL_BUF_SIZE) {
    c->read_idx -= CHANNEL_BUF_SIZE;
  }

  c->buf_len -= cnt;

  return cnt;
}

uint32_t write_channel(Channel *c, const uint8_t *src, uint32_t len)
{
  uint32_t cnt = min(len, CHANNEL_BUF_SIZE - c->buf_len);
  uint32_t first_run_len = min(CHANNEL_BUF_SIZE - c->write_idx, cnt);

  memcpy((uint8_t *)((uint32_t)c->buf + c->write_idx),src, first_run_len);
  memcpy(c->buf,(const uint8_t *)((uint32_t) src + first_run_len), cnt - first_run_len);

  c->write_idx += cnt;
  if (c->write_idx >= CHANNEL_BUF_SIZE) {
    c->write_idx -= CHANNEL_BUF_SIZE;
  }

  c->buf_len += cnt;

  return cnt;
}
