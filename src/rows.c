#include "../include/rows.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "../include/terminal.h"
#include "../include/input.h"

int cursor_x_to_render_x(editor_row *row, int cursor_x) {
  int render_cursor_x = 0;
  for (int i = 0; i < cursor_x; i++) {
    if (row->chars[i] == '\t') {
      render_cursor_x += (EDI_TAB_STOP - 1) - (render_cursor_x % EDI_TAB_STOP);
    }
    render_cursor_x++;
  }

  return render_cursor_x;
}

void update_render_row(editor_row *row) {
  int tabs = 0;
  for (int j = 0; j < row->size; j++) {
    if (row->chars[j] == '\t')
      tabs++;
  }

  free(row->render);
  row->render = malloc((row->size) + (tabs * (EDI_TAB_STOP - 1)) + 1);
  int idx = 0;

  for (int j = 0; j < row->size; j++) {
    if (row->chars[j] == '\t') {
      row->render[idx++] = ' ';
      while (idx % EDI_TAB_STOP != 0)
        row->render[idx++] = ' ';
    } else {
      row->render[idx++] = row->chars[j];
    }
  }

  row->render[idx] = '\0';
  row->render_size = idx;
}

void insert_editor_row_at(int at_y, char *line, ssize_t line_length) {
  if (at_y < 0 || at_y > EDITOR.number_of_rows)
    return;

  EDITOR.row =
      realloc(EDITOR.row, sizeof(editor_row) * (EDITOR.number_of_rows + 1));
  memmove(&EDITOR.row[at_y + 1], &EDITOR.row[at_y],
          sizeof(editor_row) * (EDITOR.number_of_rows - at_y));

  EDITOR.row[at_y].size = line_length;
  EDITOR.row[at_y].chars = malloc(line_length + 1);
  memcpy(EDITOR.row[at_y].chars, line, line_length);
  EDITOR.row[at_y].chars[line_length] = '\0';
  EDITOR.number_of_rows++;

  EDITOR.row[at_y].render_size = 0;
  EDITOR.row[at_y].render = NULL;
  update_render_row(&EDITOR.row[at_y]);

  EDITOR.file_modified = true;
}

void insert_char_in_row(editor_row *row, int at, int c) {
  if (at < 0 || at > row->size)
    at = row->size;
  row->chars = realloc(row->chars, row->size + 2);
  memmove(&row->chars[at + 1], &row->chars[at], row->size - at + 1);
  row->size++;
  row->chars[at] = c;
  update_render_row(row);

  EDITOR.file_modified = true;
}

void append_string_to_row(editor_row *row, char *string, size_t length) {
  row->chars = realloc(row->chars, row->size + length + 1);
  memcpy(&row->chars[row->size], string, length);
  row->size += length;
  row->chars[row->size] = '\0';

  update_render_row(row);
  EDITOR.file_modified = true;
}

void delete_char_in_row(editor_row *row, int at) {
  if (at < 0 || at >= row->size)
    return;
  memmove(&row->chars[at], &row->chars[at + 1], row->size - at);
  row->size--;
  update_render_row(row);
  EDITOR.file_modified = true;
}

void free_row(editor_row *row) {
  free(row->chars);
  free(row->render);
}

void delete_row(int at) {
  if (at < 0 || at >= EDITOR.number_of_rows)
    return;

  free_row(&EDITOR.row[at]);
  memmove(&EDITOR.row[at], &EDITOR.row[at + 1],
          sizeof(editor_row) * (EDITOR.number_of_rows - at - 1));
  EDITOR.number_of_rows--;
  EDITOR.file_modified = true;
}

static void free_undo_entry(editor_undo_entry *entry) {
  free(entry->text);
  free(entry->multicursors);
}

static void restore_buffer_from_text(const char *text, int len) {
  for (int i = 0; i < EDITOR.number_of_rows; i++)
    free_row(&EDITOR.row[i]);
  free(EDITOR.row);
  EDITOR.row = NULL;
  EDITOR.number_of_rows = 0;

  const char *end = text + len;
  const char *line_start = text;
  while (line_start < end) {
    const char *p = memchr(line_start, '\n', end - line_start);
    if (!p)
      p = end;
    int line_len = p - line_start;
    insert_editor_row_at(EDITOR.number_of_rows, (char *)line_start, line_len);
    line_start = p + (p < end ? 1 : 0);
  }

  if (len == 0) {
    EDITOR.row = NULL;
    EDITOR.number_of_rows = 0;
  }
}

static void restore_undo_entry(editor_undo_entry *entry) {
  restore_buffer_from_text(entry->text, entry->text_len);
  EDITOR.cursor_x = entry->cursor_x;
  EDITOR.cursor_y = entry->cursor_y;
  EDITOR.render_cursor_x = entry->render_cursor_x;
  EDITOR.row_offset = entry->row_offset;
  EDITOR.col_offset = entry->col_offset;
  EDITOR.file_modified = entry->file_modified;
  EDITOR.multicursor_count = entry->multicursor_count;
  free(EDITOR.multicursors);
  if (EDITOR.multicursor_count > 0) {
    EDITOR.multicursors = malloc(sizeof(*EDITOR.multicursors) * EDITOR.multicursor_count);
    memcpy(EDITOR.multicursors, entry->multicursors, sizeof(*EDITOR.multicursors) * EDITOR.multicursor_count);
  } else {
    EDITOR.multicursors = NULL;
  }
  EDITOR.awaiting_ctrl_k = 0;
}

static void push_undo_state(void) {
  if (EDITOR.undo_capacity == 0) {
    EDITOR.undo_capacity = 8;
    EDITOR.undo_stack = malloc(sizeof(editor_undo_entry) * EDITOR.undo_capacity);
  } else if (EDITOR.undo_count == EDITOR.undo_capacity) {
    int new_capacity = EDITOR.undo_capacity * 2;
    if (new_capacity > 100)
      new_capacity = 100;
    if (new_capacity == EDITOR.undo_capacity) {
      free_undo_entry(&EDITOR.undo_stack[0]);
      memmove(EDITOR.undo_stack, &EDITOR.undo_stack[1], sizeof(editor_undo_entry) * (EDITOR.undo_capacity - 1));
      EDITOR.undo_count--;
    } else {
      EDITOR.undo_stack = realloc(EDITOR.undo_stack, sizeof(editor_undo_entry) * new_capacity);
      EDITOR.undo_capacity = new_capacity;
    }
  }

  if (EDITOR.undo_count == EDITOR.undo_capacity)
    return;

  editor_undo_entry *entry = &EDITOR.undo_stack[EDITOR.undo_count++];
  entry->text = editor_row_to_string(&entry->text_len);
  entry->cursor_x = EDITOR.cursor_x;
  entry->cursor_y = EDITOR.cursor_y;
  entry->render_cursor_x = EDITOR.render_cursor_x;
  entry->row_offset = EDITOR.row_offset;
  entry->col_offset = EDITOR.col_offset;
  entry->number_of_rows = EDITOR.number_of_rows;
  entry->file_modified = EDITOR.file_modified;
  entry->multicursor_count = EDITOR.multicursor_count;
  if (EDITOR.multicursor_count > 0) {
    entry->multicursors = malloc(sizeof(*entry->multicursors) * EDITOR.multicursor_count);
    memcpy(entry->multicursors, EDITOR.multicursors, sizeof(*entry->multicursors) * EDITOR.multicursor_count);
  } else {
    entry->multicursors = NULL;
  }
}

void editor_undo() {
  if (EDITOR.undo_count == 0) {
    set_status_message("Nothing to undo");
    return;
  }

  EDITOR.undo_count--;
  editor_undo_entry entry = EDITOR.undo_stack[EDITOR.undo_count];
  restore_undo_entry(&entry);
  free_undo_entry(&entry);
  set_status_message("Undo");
}

void insert_char(int c) {
  push_undo_state();
  if (EDITOR.cursor_y == EDITOR.number_of_rows) {
    insert_editor_row_at(EDITOR.number_of_rows, "", 0);
  }
  /* Insert at primary cursor */
  insert_char_in_row(&EDITOR.row[EDITOR.cursor_y], EDITOR.cursor_x, c);
  EDITOR.cursor_x++;

  /* Also insert for each multicursor */
  if (EDITOR.multicursor_count > 0 && EDITOR.multicursors) {
    /* To avoid shifting issues, sort or process per-row descending x could help.
       For simplicity, process in order — acceptable for rudimentary support. */
    for (int i = 0; i < EDITOR.multicursor_count; i++) {
      int y = EDITOR.multicursors[i].y;
      int x = EDITOR.multicursors[i].x;
      if (y < 0 || y > EDITOR.number_of_rows)
        continue;
      insert_char_in_row(&EDITOR.row[y], x, c);
      EDITOR.multicursors[i].x++;
    }
  }
}

void insert_new_line() {
  push_undo_state();
  if (EDITOR.cursor_x == 0) {
    insert_editor_row_at(EDITOR.cursor_y, "", 0);
  } else {
    editor_row *row = &EDITOR.row[EDITOR.cursor_y];
    insert_editor_row_at(EDITOR.cursor_y + 1, &row->chars[EDITOR.cursor_x],
                         row->size - EDITOR.cursor_x);

    row = &EDITOR.row[EDITOR.cursor_y];
    row->size = EDITOR.cursor_x;
    row->chars[row->size] = '\0';
    update_render_row(row);
  }

  EDITOR.cursor_y++;
  EDITOR.cursor_x = 0;
}

void delete_char() {
  if (EDITOR.cursor_y == EDITOR.number_of_rows)
    return;

  if (EDITOR.cursor_x == 0 && EDITOR.cursor_y == 0)
    return;

  push_undo_state();

  editor_row *row = &EDITOR.row[EDITOR.cursor_y];
  if (EDITOR.cursor_x > 0) {
    delete_char_in_row(row, EDITOR.cursor_x - 1);
    EDITOR.cursor_x--;
  } else {
    EDITOR.cursor_x = EDITOR.row[EDITOR.cursor_y - 1].size;
    append_string_to_row(&EDITOR.row[EDITOR.cursor_y - 1], row->chars,
                         row->size);
    delete_row(EDITOR.cursor_y);
    EDITOR.cursor_y--;
  }

  /* Apply delete for multicursors as well */
  if (EDITOR.multicursor_count > 0 && EDITOR.multicursors) {
    for (int i = 0; i < EDITOR.multicursor_count; i++) {
      int y = EDITOR.multicursors[i].y;
      int x = EDITOR.multicursors[i].x;
      if (y < 0 || y >= EDITOR.number_of_rows)
        continue;
      if (x > 0) {
        delete_char_in_row(&EDITOR.row[y], x - 1);
        EDITOR.multicursors[i].x--;
      } else if (y > 0) {
        int prev_size = EDITOR.row[y - 1].size;
        append_string_to_row(&EDITOR.row[y - 1], EDITOR.row[y].chars, EDITOR.row[y].size);
        delete_row(y);
        EDITOR.multicursors[i].y--;
        EDITOR.multicursors[i].x = prev_size;
      }
    }
  }
}

char *editor_row_to_string(int *buffer_length) {
  int total_length = 0;

  for (int j = 0; j < EDITOR.number_of_rows; j++)
    total_length += EDITOR.row[j].size + 1;

  *buffer_length = total_length;

  char *buffer = malloc(total_length);
  char *p = buffer;
  for (int j = 0; j < EDITOR.number_of_rows; j++) {
    memcpy(p, EDITOR.row[j].chars, EDITOR.row[j].size);
    p += EDITOR.row[j].size;
    *p = '\n';
    p++;
  }

  return buffer;
}

void open_file(char *filename) {
  free(EDITOR.filename);
  EDITOR.filename = strdup(filename);

  FILE *file = fopen(filename, "r");
  if (!file) {
    /* If file doesn't exist, treat as a new empty buffer rather than dying. */
    if (errno == ENOENT) {
      EDITOR.file_modified = false;
      EDITOR.quit_times = EDI_QUIT_TIMES;
      refresh_screen();
      return;
    }
    die("open_file");
  }

  char *line = NULL;
  size_t line_cap = 0;
  ssize_t line_length;

  while ((line_length = getline(&line, &line_cap, file)) != -1) {
    while (line_length > 0 && (line[line_length - 1] == ENTER_KEY ||
                               line[line_length - 1] == '\n'))
      line_length--;
    insert_editor_row_at(EDITOR.number_of_rows, line, line_length);
  }

  free(line);
  fclose(file);

  EDITOR.file_modified = false;
}

void save_file() {
  if (EDITOR.filename == NULL) {
    EDITOR.filename = editor_prompt("Save as: %s");
    if (EDITOR.filename == NULL) {
      set_status_message("Saving aborted...");
      return;
    }
  }

  int length;
  char *write_buffer = editor_row_to_string(&length);

  int fd = open(EDITOR.filename, O_RDWR | O_CREAT, 0644);
  if (fd != -1) {
    if (ftruncate(fd, length) != -1) {
      if (write(fd, write_buffer, length) == length) {
        close(fd);
        free(write_buffer);
        EDITOR.file_modified = false;
        EDITOR.quit_times = EDI_QUIT_TIMES;
        set_status_message("%d bytes written to disk", length);
        refresh_screen();
        return;
      }
    }
    close(fd);
  }

  free(write_buffer);
  set_status_message("Error while saving: %s", strerror(errno));
}

void editor_find() {
  char *query = editor_prompt("Search: %s");
  if (query == NULL)
    return;

  bool found = false;

  for (int i = 0; i < EDITOR.number_of_rows; i++) {
    editor_row *row = &EDITOR.row[i];
    char *match = strstr(row->render, query);

    if (match) {
      EDITOR.cursor_y = i;
      EDITOR.cursor_x = match - row->render;
      EDITOR.row_offset = EDITOR.number_of_rows;
      break;
    }
  }

  if (!found)
    set_status_message("'%s' not found.", query);

  free(query);
}
