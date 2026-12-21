#ifndef CHANNEL_H
#define CHANNEL_H

#include <stdint.h>
#include <stdbool.h>

#define CHANNEL_BUF_SIZE 4096

typedef struct {
  uint8_t buf[CHANNEL_BUF_SIZE];
  uint32_t buf_len;

  uint32_t read_idx;
  uint32_t write_idx;

  uint32_t writer_cnt;
  uint32_t reader_cnt;
} Channel;

Channel *make_channel(void);
void inc_channel_user_cnt(Channel *c, uint32_t type);
bool dec_channel_user_cnt(Channel *c, uint32_t type);
uint32_t read_channel(Channel *c, uint8_t *dest, uint32_t len);
uint32_t write_channel(Channel *c, const uint8_t *src, uint32_t len);

#endif
