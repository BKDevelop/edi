#include "../include/input.h"
#include "../include/terminal.h"
#include "../include/rows.h"

#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

int read_keypress() {
  int read_return;
  char c;
  while ((read_return = read(STDIN_FILENO, &c, 1)) != 1) {
    if (read_return == -1 && errno != EAGAIN)
      die("read");
  }

  char esc = '\x1b';

  if (c == esc) {
    char sequence[3];
    if ((read_return = read(STDIN_FILENO, &sequence[0], 1)) != 1)
      return esc;
    if ((read_return = read(STDIN_FILENO, &sequence[1], 1)) != 1)
      return esc;

    if (sequence[0] == '[') {
      if (sequence[1] >= '0' && sequence[1] <= '9') {
        if ((read_return = read(STDIN_FILENO, &sequence[2], 1)) != 1)
          return esc;
        if (sequence[2] == '~') {
          switch (sequence[1]) {
          case '1':
            return HOME_KEY;
          case '3':
            return DEL_KEY;
          case '4':
            return END_KEY;
          case '5':
            return PAGE_UP;
          case '6':
            return PAGE_DOWN;
          }
        }
      } else {
        switch (sequence[1]) {
        case 'A':
          return ARROW_UP;
        case 'B':
          return ARROW_DOWN;
        case 'C':
          return ARROW_RIGHT;
        case 'D':
          return ARROW_LEFT;
        case 'H':
          return HOME_KEY;
        case 'F':
          return END_KEY;
        default:
          return esc;
        }
      }
    } else if (sequence[0] == '0') {
      switch (sequence[1]) {
      case 'H':
        return HOME_KEY;
      case 'F':
        return END_KEY;
      }
    }

    return esc;
  } else {
    return c;
  }
}

char *editor_prompt(char *prompt) {
  size_t buffer_max_length = 128;
  char *buffer = malloc(buffer_max_length);

  size_t buffer_length = 0;
  buffer[0] = '\0';

  while (true) {
    set_status_message(prompt, buffer);
    refresh_screen();

    int c = read_keypress();

    if (c == '\x1b') {
      set_status_message("");
      free(buffer);
      return NULL;

    } else if (c == BACKSPACE || c == CTRL_KEY('h') || c == DEL_KEY) {
      if (buffer_length != 0) {
        buffer_length--;
        buffer[buffer_length] = '\0';
      }
    } else if (c == ENTER_KEY) {
      if (buffer_length != 0) {
        set_status_message("");
        return buffer;
      }

    } else if (!iscntrl(c) && c < 128) {
      if (buffer_length == buffer_max_length - 1) {
        buffer_max_length *= 2;
        buffer = realloc(buffer, buffer_max_length);
      }
      buffer[buffer_length] = c;
      buffer_length++;
      buffer[buffer_length] = '\0';
    }
  }
}

void move_cursor(int key_pressed) {
  editor_row *row = (EDITOR.cursor_y >= EDITOR.number_of_rows)
                        ? NULL
                        : &EDITOR.row[EDITOR.cursor_y];
  switch (key_pressed) {
  case ARROW_LEFT:
    if (EDITOR.cursor_x > 0) {
      EDITOR.cursor_x--;
    } else if (EDITOR.cursor_y > 0) {
      EDITOR.cursor_y--;
      EDITOR.cursor_x = EDITOR.row[EDITOR.cursor_y].size;
    }
    break;

  case ARROW_DOWN:
    if (EDITOR.cursor_y < EDITOR.number_of_rows)
      EDITOR.cursor_y++;
    break;

  case ARROW_UP:
    if (EDITOR.cursor_y > 0)
      EDITOR.cursor_y--;
    break;

  case ARROW_RIGHT:
    if (row && (EDITOR.cursor_x < (row->size))) {
      EDITOR.cursor_x++;
    } else if (EDITOR.cursor_y < EDITOR.number_of_rows) {
      EDITOR.cursor_y++;
      EDITOR.cursor_x = 0;
    }
    break;

  default:
    break;
  }

  row = (EDITOR.cursor_y >= EDITOR.number_of_rows) ? NULL : &EDITOR.row[EDITOR.cursor_y];
  int row_length = row ? row->size : 0;
  if (EDITOR.cursor_x > row_length)
    EDITOR.cursor_x = row_length;
}

void process_keypress() {
  static int quit_times = EDI_QUIT_TIMES;

  int key_pressed = read_keypress();

  switch (key_pressed) {
  case ENTER_KEY:
    insert_new_line();
    break;

  case CTRL_KEY('q'):
    if (EDITOR.file_modified && quit_times > 0) {
      set_status_message("WARNING: File has unsaved changes. "
                         "Press Ctrl-Q %d more times to quit.",
                         quit_times);
      quit_times--;
      return;
    }
    clear_screen_for_quit();
    exit(EXIT_SUCCESS);

  case ARROW_UP:
  case ARROW_DOWN:
  case ARROW_RIGHT:
  case ARROW_LEFT:
    move_cursor(key_pressed);
    break;

  case PAGE_UP:
  case PAGE_DOWN: {
    if (key_pressed == PAGE_UP) {
      EDITOR.cursor_y = EDITOR.row_offset;
    } else {
      EDITOR.cursor_y = EDITOR.row_offset + EDITOR.screen_rows - 1;
      if (EDITOR.cursor_y > EDITOR.number_of_rows)
        EDITOR.cursor_y = EDITOR.number_of_rows;
    }

    int times = EDITOR.screen_rows;
    while (times--)
      move_cursor(key_pressed == PAGE_UP ? ARROW_UP : ARROW_DOWN);
  } break;
  case HOME_KEY:
    EDITOR.cursor_x = 0;
    break;
  case END_KEY:
    if (EDITOR.cursor_y < EDITOR.number_of_rows) {
      EDITOR.cursor_x = EDITOR.row[EDITOR.cursor_y].render_size;
    }
    break;

  case BACKSPACE:
  case CTRL_KEY('h'):
  case DEL_KEY:
    if (key_pressed == DEL_KEY)
      move_cursor(ARROW_RIGHT);

    delete_char();
    break;

  case CTRL_KEY('l'):
  case '\x1b':
    break;

  case CTRL_KEY('f'):
    editor_find();
    break;

  case CTRL_KEY('s'):
    save_file();
    break;

  default:
    insert_char(key_pressed);
  }

  quit_times = EDI_QUIT_TIMES;
}
