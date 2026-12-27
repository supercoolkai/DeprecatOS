#include "sys/syscall.h"
#include "colors/colors.h"
#include "ansi/ansi.h"
#include "strlen/strlen.h"
#include "errors.h"
#include <stdbool.h>

struct init_entry {
  const char *path;
  uint32_t pid;
  bool regen;
};

static struct init_entry init_entries[] = {
  {"/bin/term", 0, true},
};

static uint32_t entry_cnt;

int main(int argc, char **argv)
{
  entry_cnt = sizeof(init_entries) / sizeof(init_entries[0]);

  for (;;) {
    for (uint32_t i = 0; i < entry_cnt; i++) {
      if (init_entries[i].regen && !pid_alive(init_entries[i].pid)) {
        wait(init_entries[i].pid);
        uint32_t new_pid = fork();
        if (new_pid == SYSCALL_ERROR) {
          clear_screen();
          const char *err_msg = ANSI_YELLOW "regenerating a dead init process unexpectedly failed (fork)" ANSI_RESET;
          write_log(err_msg, strlen(err_msg));
          halt();
        }

        if (new_pid == 0) {
          char *args[] = {(char *) init_entries[i].path};
          exec(init_entries[i].path, args, 1);
          clear_screen();
          const char *err_msg = ANSI_YELLOW "regenerating a dead init process unexpectedly failed (exec)" ANSI_RESET;
          write_log(err_msg, strlen(err_msg));
          halt();
        }

        init_entries[i].pid = new_pid;
      }
    }
    yield();
  }
}
