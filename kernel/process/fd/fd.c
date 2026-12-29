#include "process/fd/fd.h"
#include "process/logReader/logReader.h"
#include "process/channel/channel.h"
#include "process/listener/listener.h"
#include "errors.h"
#include <stddef.h>

uint32_t find_free_fd(proc_fd *fds)
{
  for (uint32_t i = 0; i < MAX_FDS; i++) {
    if (fds[i].flags & FILE_EMPTY){
      return i;
    }
  }

  return GENERAL_ERROR;
}

uint32_t close_fd_n(proc_fd *fds, uint32_t n) {
  if (n >= MAX_FDS || (fds[n].flags & FILE_EMPTY))
    return GENERAL_ERROR;

  if ((fds[n].flags & FILE_CHANNEL_READ) || (fds[n].flags & FILE_CHANNEL_WRITE))
    dec_channel_user_cnt(fds[n].ptr, fds[n].flags);
  if (fds[n].flags & FILE_LISTENER)
    dec_listener_user_cnt(fds[n].ptr);
  dec_log_reader_user_cnt(fds[n].ptr, fds[n].flags);
  fds[n] = (proc_fd){NULL, FILE_EMPTY};
  return GENERAL_SUCCESS;
}

uint32_t dup_fd_n(proc_fd *fds, uint32_t a, uint32_t n)
{
  if (a >= MAX_FDS || n >= MAX_FDS) {
    return GENERAL_ERROR;
  }

  if (fds[a].flags & FILE_EMPTY)
    return GENERAL_ERROR;

  if (a == n)
    return GENERAL_SUCCESS;

  if (!(fds[n].flags & FILE_EMPTY)){
    close_fd_n(fds, n);
  }

  fds[n] = fds[a];
  inc_log_reader_user_cnt(fds[n].ptr, fds[n].flags);
  inc_channel_user_cnt(fds[n].ptr, fds[n].flags);
  if (fds[n].flags & FILE_LISTENER)
    inc_listener_user_cnt(fds[n].ptr);

  return GENERAL_SUCCESS;
}
