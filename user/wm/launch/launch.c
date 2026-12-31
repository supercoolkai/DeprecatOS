#include "wm/launch/launch.h"
#include "sys/syscall.h"
#include "process/fd/fd.h"
#include "errors.h"
#include <stdint.h>

void wm_start_term(void)
{
  uint32_t child_pid = fork();
  if (child_pid == SYSCALL_ERROR)
    return;

  if (child_pid == 0) {
    for (int i = 0; i < MAX_FDS; i++){
      close_fd(i);
    }

    uint32_t child_child_pid = fork();
    if (child_child_pid == 0) {
      char *args[] = {"/bin/term"};
      exec("/bin/term", args, 1);

      exit_curr();
    }

    exit_curr();
  }

  wait(child_pid);
}
