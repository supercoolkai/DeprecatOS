#ifndef PRINT_H
#define PRINT_H

#include <stdint.h>
#include <stdbool.h>

void pflush(void);
bool pappend(const uint8_t *buf, uint32_t len);

#endif
