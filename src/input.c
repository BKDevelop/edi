#include "../include/input.h"
#include "../include/terminal.h"
#include "../include/rows.h"
#include "../include/input.h"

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

static char *get_word_under_cursor() {
  if (EDITOR.cursor_y >= EDITOR.number_of_rows)
    return NULL;
  editor_row *row = &EDITOR.row[EDITOR.cursor_y];
  if (row->size == 0)
    return NULL;

  int cx = EDITOR.cursor_x;
  if (cx >= row->size)
    cx = row->size - 1;
  int start = cx;
  while (start > 0 && (isalnum(row->chars[start - 1]) || row->chars[start - 1] == '_'))
    start--;
  int end = cx;
  while (end < row->size && (isalnum(row->chars[end]) || row->chars[end] == '_'))
    end++;
  if (end <= start)
    return NULL;
  int len = end - start;
  char *s = malloc(len + 1);
  memcpy(s, &row->chars[start], len);
  s[len] = '\0';
  return s;
}

static int find_next_occurrence_from(int start_row, int start_col, const char *query, int *out_row, int *out_col) {
  int rows = EDITOR.number_of_rows;
  for (int r = start_row; r < rows; r++) {
    editor_row *row = &EDITOR.row[r];
    char *found = NULL;
    if (r == start_row) {
      if (start_col < row->size)
        found = strstr(&row->chars[start_col], query);
    } else {
      found = strstr(row->chars, query);
    }
    if (found) {
      *out_row = r;
      *out_col = found - row->chars;
      return 1;
    }
  }
  return 0;
}

void add_next_occurrence() {
  char *q = get_word_under_cursor();
  if (!q) {
    set_status_message("No word under cursor");
    return;
  }

  int search_row = EDITOR.cursor_y;
  int search_col = EDITOR.cursor_x + 1;
  if (EDITOR.multicursor_count > 0) {
    /* start after last multicursor */
    search_row = EDITOR.multicursors[EDITOR.multicursor_count - 1].y;
    search_col = EDITOR.multicursors[EDITOR.multicursor_count - 1].x + 1;
  }

  int r, c;
  if (find_next_occurrence_from(search_row, search_col, q, &r, &c)) {
    EDITOR.multicursors = realloc(EDITOR.multicursors, sizeof(*EDITOR.multicursors) * (EDITOR.multicursor_count + 1));
    EDITOR.multicursors[EDITOR.multicursor_count].x = c;
    EDITOR.multicursors[EDITOR.multicursor_count].y = r;
    EDITOR.multicursor_count++;
    set_status_message("Added cursor at %d:%d", r + 1, c + 1);
  } else {
    set_status_message("No more occurrences");
  }
  free(q);
}

void skip_next_occurrence() {
  char *q = get_word_under_cursor();
  if (!q) {
    set_status_message("No word under cursor");
    return;
  }

  int search_row = EDITOR.cursor_y;
  int search_col = EDITOR.cursor_x + 1;
  if (EDITOR.multicursor_count > 0) {
    search_row = EDITOR.multicursors[EDITOR.multicursor_count - 1].y;
    search_col = EDITOR.multicursors[EDITOR.multicursor_count - 1].x + 1;
  }

  int r1, c1;
  if (!find_next_occurrence_from(search_row, search_col, q, &r1, &c1)) {
    set_status_message("No more occurrences to skip");
    free(q);
    return;
  }
  /* find the following occurrence after the one we skipped */
  int r2, c2;
  if (find_next_occurrence_from(r1, c1 + 1, q, &r2, &c2)) {
    EDITOR.multicursors = realloc(EDITOR.multicursors, sizeof(*EDITOR.multicursors) * (EDITOR.multicursor_count + 1));
    EDITOR.multicursors[EDITOR.multicursor_count].x = c2;
    EDITOR.multicursors[EDITOR.multicursor_count].y = r2;
    EDITOR.multicursor_count++;
    set_status_message("Added cursor at %d:%d (skipped one)", r2 + 1, c2 + 1);
  } else {
    set_status_message("No further occurrences after skipped one");
  }
  free(q);
}


void process_keypress() {
  int key_pressed = read_keypress();

  switch (key_pressed) {
  case ENTER_KEY:
    insert_new_line();
    break;

  case CTRL_KEY('q'):
    if (EDITOR.file_modified && EDITOR.quit_times > 0) {
      set_status_message("WARNING: File has unsaved changes. "
                         "Press Ctrl-Q %d more times to quit.",
                         EDITOR.quit_times);
      EDITOR.quit_times--;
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

  case CTRL_KEY('k'):
    /* start chord: await Ctrl-D to skip next occurrence */
    EDITOR.awaiting_ctrl_k = 1;
    set_status_message("Chord: press Ctrl-D to skip next occurrence");
    return;

  case CTRL_KEY('d'):
    if (EDITOR.awaiting_ctrl_k) {
      /* chord Ctrl-K then Ctrl-D => skip occurrence */
      skip_next_occurrence();
      EDITOR.awaiting_ctrl_k = 0;
    } else {
      add_next_occurrence();
    }
    break;

  case CTRL_KEY('z'):
    editor_undo();
    break;

  case CTRL_KEY('s'):
    save_file();
    break;

  default:
    insert_char(key_pressed);
  }

  EDITOR.quit_times = EDI_QUIT_TIMES;
}
