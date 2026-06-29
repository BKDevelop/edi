#include "../include/render.h"

#include "../include/terminal.h"
#include "../include/rows.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <ctype.h>

void write_buffer(struct append_buffer *ab) {
  write(STDOUT_FILENO, ab->b, ab->len);
  append_buffer_free(ab);
}

static char *get_word_under_cursor(int *out_len) {
  if (EDITOR.cursor_y >= EDITOR.number_of_rows)
    return NULL;
  editor_row *row = &EDITOR.row[EDITOR.cursor_y];
  if (row->size == 0)
    return NULL;

  int cx = EDITOR.cursor_x;
  if (cx >= row->size)
    cx = row->size - 1;

  int start = cx;
  while (start > 0 && (isalnum((unsigned char)row->chars[start - 1]) || row->chars[start - 1] == '_'))
    start--;
  int end = cx;
  while (end < row->size && (isalnum((unsigned char)row->chars[end]) || row->chars[end] == '_'))
    end++;
  if (end <= start)
    return NULL;

  int len = end - start;
  char *s = malloc(len + 1);
  memcpy(s, &row->chars[start], len);
  s[len] = '\0';
  *out_len = len;
  return s;
}

static int find_next_render_occurrence(int start_row, int start_col, const char *query, int *out_row, int *out_col) {
  int rows = EDITOR.number_of_rows;
  for (int r = start_row; r < rows; r++) {
    editor_row *row = &EDITOR.row[r];
    int search_render = cursor_x_to_render_x(row, start_col);
    if (search_render > row->render_size)
      search_render = row->render_size;
    char *found = NULL;
    if (search_render < row->render_size)
      found = strstr(&row->render[search_render], query);
    if (found) {
      *out_row = r;
      *out_col = found - row->render;
      return 1;
    }
  }
  return 0;
}

static int is_multicursor_start(editor_row *row, int file_row, int render_index) {
  for (int i = 0; i < EDITOR.multicursor_count; i++) {
    if (EDITOR.multicursors[i].y != file_row)
      continue;
    int start_render = cursor_x_to_render_x(row, EDITOR.multicursors[i].x);
    if (start_render == render_index)
      return 1;
  }
  return 0;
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

static int is_multicursor_render_start(editor_row *row, int file_row, int render_index) {
  for (int i = 0; i < EDITOR.multicursor_count; i++) {
    if (EDITOR.multicursors[i].y != file_row)
      continue;
    int start_render = cursor_x_to_render_x(row, EDITOR.multicursors[i].x);
    if (start_render == render_index)
      return 1;
  }
  return 0;
}

static int get_pending_match_position(int *out_row, int *out_col, int *out_len) {
  int query_len;
  char *query = get_word_under_cursor(&query_len);
  if (!query)
    return 0;

  int search_row = EDITOR.cursor_y;
  int search_col = EDITOR.cursor_x + 1;
  if (EDITOR.multicursor_count > 0) {
    search_row = EDITOR.multicursors[EDITOR.multicursor_count - 1].y;
    search_col = EDITOR.multicursors[EDITOR.multicursor_count - 1].x + 1;
  }

  int row, col;
  int found = find_next_render_occurrence(search_row, search_col, query, &row, &col);
  free(query);
  if (!found)
    return 0;

  *out_row = row;
  *out_col = col;
  *out_len = query_len;
  return 1;
}

void draw_rows(struct append_buffer *ab) {
  int pending_row = -1;
  int pending_col = -1;
  int pending_len = 0;
  get_pending_match_position(&pending_row, &pending_col, &pending_len);

  for (int y = 0; y < EDITOR.screen_rows; y++) {
    int file_row = y + EDITOR.row_offset;
    if (file_row >= EDITOR.number_of_rows) {
      if (EDITOR.number_of_rows == 0 && y == EDITOR.screen_rows / 3) {
        draw_welcome_message(ab);
      } else {
        append_buffer_append(ab, "~", 1);
      }
    } else {
      editor_row *row = &EDITOR.row[file_row];
      int len = row->render_size - EDITOR.col_offset;
      if (len < 0)
        len = 0;
      if (len > EDITOR.screen_cols)
        len = EDITOR.screen_cols;

      for (int i = 0; i < len; i++) {
        int render_index = i + EDITOR.col_offset;
        int in_pending = (file_row == pending_row && render_index >= pending_col && render_index < pending_col + pending_len);
        int is_accepted = is_multicursor_render_start(row, file_row, render_index);

        if (in_pending) {
          append_buffer_append(ab, "\x1b[43m", 5);
          append_buffer_append(ab, &row->render[render_index], 1);
          append_buffer_append(ab, "\x1b[0m", 4);
        } else if (is_accepted) {
          append_buffer_append(ab, "\x1b[45m", 5);
          append_buffer_append(ab, &row->render[render_index], 1);
          append_buffer_append(ab, "\x1b[0m", 4);
        } else {
          append_buffer_append(ab, &row->render[render_index], 1);
        }
      }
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
