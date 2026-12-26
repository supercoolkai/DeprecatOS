#include "ulib/print/print.h"
#include "sys/syscall.h"

#define PRINT_BUF_SZ 4096

static uint8_t print_buf[PRINT_BUF_SZ] = {0};
static uint32_t buf_len = 0;

void pflush(void)
{
  if (buf_len == 0)
    return;
  write_fd(FD_OUT, print_buf, buf_len);
  buf_len = 0;
}

bool pappend(const uint8_t *buf, uint32_t len)
{
  bool flushed = false;
  for (uint32_t i = 0; i < len; i++) {
    if (buf_len >= PRINT_BUF_SZ){
      pflush();
      flushed = true;
    }
    print_buf[buf_len++] = buf[i];
  }
  return flushed;
}


