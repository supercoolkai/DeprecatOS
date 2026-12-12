#include "sys/syscall.h"
#include "colors/colors.h"
#include "errors.h"
#include <stdbool.h>

struct init_entry {
  const char *path;
  uint32_t pid;
  bool regen;
};

static struct init_entry init_entries[] = {
  {"/bin/depsh", 0, true},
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
          write_string_color("regenerating a dead init process unexpectedly failed", YELLOW);
          halt();
        }

        if (new_pid == 0) {
          char *args[] = {(char *) init_entries[i].path};
          exec(init_entries[i].path, args, 1);
          clear_screen();
          write_string_color("regenerating a dead init process unexpectedly failed", YELLOW);
          halt();
        }

        init_entries[i].pid = new_pid;
      }
    }
    yield();
  }
}
