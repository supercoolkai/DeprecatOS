#ifndef LOG_READER_H
#define LOG_READER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
  uint32_t read_idx;
  uint32_t reader_cnt;
} logReader;

logReader *make_log_reader(void);
void inc_log_reader_user_cnt(logReader *r, uint32_t type);
bool dec_log_reader_user_cnt(logReader *r, uint32_t type);
uint32_t read_log(logReader *r, uint8_t *dest, uint32_t len);
void wake_log_readers(void);

#endif
