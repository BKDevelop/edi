#include "../include/edi.h"
#include "../include/terminal.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

struct editor_config EDITOR;

void set_status_message(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(EDITOR.status_message, sizeof(EDITOR.status_message), fmt, ap);
  va_end(ap);
  EDITOR.status_message_time = time(NULL);
}

void init_editor() {
  EDITOR.cursor_x = 0;
  EDITOR.cursor_y = 0;
  EDITOR.render_cursor_x = 0;
  EDITOR.row_offset = 0;
  EDITOR.col_offset = 0;
  EDITOR.number_of_rows = 0;
  EDITOR.row = NULL;
  EDITOR.filename = NULL;
  EDITOR.file_modified = false;
  EDITOR.quit_times = EDI_QUIT_TIMES;
  EDITOR.undo_count = 0;
  EDITOR.undo_capacity = 0;
  EDITOR.undo_stack = NULL;
  EDITOR.status_message[0] = '\0';
  EDITOR.status_message_time = 0;

  if (get_window_size(&EDITOR.screen_rows, &EDITOR.screen_cols) == -1) {
    EDITOR.screen_rows = 24;
    EDITOR.screen_cols = 80;
  }
  EDITOR.screen_rows -= 2;
}
