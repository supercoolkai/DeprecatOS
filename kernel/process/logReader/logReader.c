#include "process/logReader/logReader.h"
#include "process/scheduler/scheduler.h"
#include "process/fd/fd.h"
#include "kprintf/kprintf.h"
#include "memory/heap/kernelHeap.h"

#include <stddef.h>

logReader *make_log_reader(void)
{
  logReader *r = kmalloc(sizeof(logReader));
  if (!r) {
    return NULL;
  }

  r->read_idx = kprintbuf_get_oldest_idx();
  r->reader_cnt = 0;

  return r;
}

void inc_log_reader_user_cnt(logReader *r, uint32_t type)
{
  if (type & FILE_LOG_READER) {
    r->reader_cnt++;
  }
}

bool dec_log_reader_user_cnt(logReader *r, uint32_t type)
{
  if (!(type & FILE_LOG_READER)) {
    return true;
  }

  if (r->reader_cnt > 0) {
    r->reader_cnt--;
  }

  if (r->reader_cnt == 0){
    kfree(r);
    return false;
  }

  return true;
}

uint32_t read_log(logReader *r, uint8_t *dest, uint32_t len)
{
  return kprintbuf_take(&(r->read_idx), dest, len);
}

void wake_log_readers(void)
{
  if (kprintbuf_check_changed()) {
    wake(kprintbuf_get_addr());
    selwake();
  }
}
