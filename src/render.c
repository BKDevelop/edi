#include "../include/render.h"

#include "../include/terminal.h"
#include "../include/rows.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

void write_buffer(struct append_buffer *ab) {
  write(STDOUT_FILENO, ab->b, ab->len);
  append_buffer_free(ab);
}

void draw_welcome_message(struct append_buffer *ab) {
  char welcome_string[80];
  int welcome_length =
      snprintf(welcome_string, sizeof(welcome_string),
               "Edi - a small text editor -- Version: %s", EDI_VERSION);

  if (welcome_length > EDITOR.screen_cols)
    welcome_length = EDITOR.screen_cols;
  int padding = (EDITOR.screen_cols - welcome_length) / 2;
  if (padding) {
    append_buffer_append(ab, "~", 1);
    padding--;
  }
  while (padding) {
    append_buffer_append(ab, " ", 1);
    padding--;
  }

  append_buffer_append(ab, welcome_string, welcome_length);
}

void draw_rows(struct append_buffer *ab) {
  for (int y = 0; y < EDITOR.screen_rows; y++) {
    int file_row = y + EDITOR.row_offset;
    if (file_row >= EDITOR.number_of_rows) {
      if (EDITOR.number_of_rows == 0 && y == EDITOR.screen_rows / 3) {
        draw_welcome_message(ab);
      } else {
        append_buffer_append(ab, "~", 1);
      }
    } else {
      int len = EDITOR.row[file_row].render_size - EDITOR.col_offset;
      if (len < 0)
        len = 0;
      if (len > EDITOR.screen_cols)
        len = EDITOR.screen_cols;
      append_buffer_append(ab, &EDITOR.row[file_row].render[EDITOR.col_offset],
                           len);
    }

    append_buffer_append(ab, "\x1b[K", 3);
    append_buffer_append(ab, "\r\n", 2);
  }
}

void draw_status_bar(struct append_buffer *ab) {
  append_buffer_append(ab, "\x1b[7m", 4);
  char left_status[80], right_status[80];

  int left_len =
      snprintf(left_status, sizeof(left_status), "%.20s - %d lines %s",
               EDITOR.filename ? EDITOR.filename : "[No Name]",
               EDITOR.number_of_rows, EDITOR.file_modified ? "(modified)" : "");
  int right_len = snprintf(right_status, sizeof(right_status), "%d/%d",
                           EDITOR.cursor_y + 1, EDITOR.number_of_rows);

  if (left_len > EDITOR.screen_cols)
    left_len = EDITOR.screen_cols;
  append_buffer_append(ab, left_status, left_len);

  while (left_len < EDITOR.screen_cols) {
    if (EDITOR.screen_cols - left_len == right_len) {
      append_buffer_append(ab, right_status, right_len);
      break;
    } else {
      append_buffer_append(ab, " ", 1);
      left_len++;
    }
  }

  append_buffer_append(ab, "\x1b[m", 3);
  append_buffer_append(ab, "\r\n", 2);
}

void draw_message_bar(struct append_buffer *ab) {
  append_buffer_append(ab, "\x1b[K", 3);
  int status_length = strlen(EDITOR.status_message);
  if (status_length > EDITOR.screen_cols)
    status_length = EDITOR.screen_cols;
  if (status_length && time(NULL) - EDITOR.status_message_time < 5)
    append_buffer_append(ab, EDITOR.status_message, status_length);
}

void scroll() {
  EDITOR.render_cursor_x = 0;
  if (EDITOR.cursor_y < EDITOR.number_of_rows) {
    EDITOR.render_cursor_x =
        cursor_x_to_render_x(&EDITOR.row[EDITOR.cursor_y], EDITOR.cursor_x);
  }
  if (EDITOR.cursor_y < EDITOR.row_offset) {
    EDITOR.row_offset = EDITOR.cursor_y;
  }
  if (EDITOR.cursor_y >= EDITOR.row_offset + EDITOR.screen_rows) {
    EDITOR.row_offset = EDITOR.cursor_y - EDITOR.screen_rows + 1;
  }
  if (EDITOR.render_cursor_x < EDITOR.col_offset) {
    EDITOR.col_offset = EDITOR.render_cursor_x;
  }
  if (EDITOR.render_cursor_x >= EDITOR.col_offset + EDITOR.screen_cols) {
    EDITOR.col_offset = EDITOR.render_cursor_x - EDITOR.screen_cols + 1;
  }
}

void refresh_screen() {
  scroll();

  struct append_buffer ab = ABUF_INIT;
  reposition_cursor(&ab);
  hide_cursor(&ab);
  draw_rows(&ab);
  draw_status_bar(&ab);
  draw_message_bar(&ab);
  reposition_cursor_at(&ab, (EDITOR.render_cursor_x - EDITOR.col_offset) + 1,
                       (EDITOR.cursor_y - EDITOR.row_offset) + 1);
  show_cursor(&ab);
  write_buffer(&ab);
}
