#ifndef PARSE_ANSI_H
#define PARSE_ANSI_H

#include <stdint.h>

#define CURSOR_READ 0x83848444
#define SIZE_READ 0x38384444

uint32_t parse_ansi(uint64_t default_deadline, uint32_t esc_wait, uint32_t *row_sz_out, uint32_t *col_sz_out);
uint32_t read_key(uint32_t esc_wait, uint64_t deadline);
uint32_t handle_size_cursor(uint32_t handle_case, uint64_t deadline, uint32_t esc_wait, uint32_t *out_a, uint32_t *out_b);
void get_new_rowscols(uint32_t *rows, uint32_t *cols);

#endif
