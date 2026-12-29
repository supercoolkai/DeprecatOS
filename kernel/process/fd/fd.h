#ifndef FD_H
#define FD_H

#include <stdint.h>

#define FILE_EMPTY 1
#define FILE_CHANNEL_READ (1 << 1)
#define FILE_CHANNEL_WRITE (1 << 2)
#define FILE_NO_SLEEP (1 << 3)
#define FILE_KEY_EVENT (1 << 4)
#define FILE_LOG_READER (1 << 5)
#define FILE_MOUSE_EVENT (1 << 6)
#define FILE_LISTENER (1 << 7)
#define FILE_NO_KILL (1 << 8)

#define MAX_FDS 32

typedef struct{
  void *ptr;
  uint32_t flags;
} proc_fd;

uint32_t find_free_fd(proc_fd *fds);
uint32_t close_fd_n(proc_fd *fds, uint32_t n);
uint32_t dup_fd_n(proc_fd *fds, uint32_t a, uint32_t n);

#endif
