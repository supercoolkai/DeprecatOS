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

bool pappend(const void *buf, uint32_t len)
{
  const uint8_t *bytes = buf;
  bool flushed = false;
  for (uint32_t i = 0; i < len; i++) {
    if (buf_len >= PRINT_BUF_SZ){
      pflush();
      flushed = true;
    }
    print_buf[buf_len++] = bytes[i];
  }
  return flushed;
}

uint32_t uint32_to_digits(uint32_t n, uint8_t *out)
{
  uint32_t cnt = 0;
  uint32_t curr = n;
  uint8_t tmp[11];

  do {
    tmp[cnt] = '0' + curr % 10;
    curr /= 10;
    cnt++;
  } while (curr > 0);

  for (uint32_t i = cnt; i > 0; i--) {
    out[cnt - i] = tmp[i-1];
  }

  return cnt;
}
