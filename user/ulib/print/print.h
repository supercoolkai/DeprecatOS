#ifndef PRINT_H
#define PRINT_H

#include <stdint.h>
#include <stdbool.h>

void pflush(void);
bool pappend(const void *buf, uint32_t len);
uint32_t uint32_to_digits(uint32_t n, uint8_t *out);

#endif
