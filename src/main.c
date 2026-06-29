#include "../include/edi.h"

#include <stdlib.h>

int main(int argc, char *argv[]) {
  enable_raw_mode();
  init_editor();
  if (argc >= 2) {
    open_file(argv[1]);
  }

  set_status_message("HELP: Ctrl-S = save | Ctrl-Q = quit | Ctrl-F = find");
  while (true) {
    refresh_screen();
    process_keypress();
  }
  disable_raw_mode();
  return EXIT_SUCCESS;
}
