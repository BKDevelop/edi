#ifndef EDI_H
#define EDI_H

#include <stdbool.h>
#include <termios.h>
#include <time.h>

#define EDI_VERSION "0.0.1"
#define EDI_TAB_STOP 8
#define CTRL_KEY(k) ((k)&0x1f)
#define EDI_QUIT_TIMES 2
#define ENTER_KEY '\r'

enum editor_keys {
  BACKSPACE = 127,
  ARROW_UP = 1000,
  ARROW_DOWN,
  ARROW_RIGHT,
  ARROW_LEFT,
  DEL_KEY,
  HOME_KEY,
  END_KEY,
  PAGE_UP,
  PAGE_DOWN
};

typedef struct editor_row {
  int size;
  int render_size;
  char *chars;
  char *render;
} editor_row;

typedef struct editor_undo_entry {
  char *text;
  int text_len;
  int cursor_x;
  int cursor_y;
  int render_cursor_x;
  int row_offset;
  int col_offset;
  int number_of_rows;
  bool file_modified;
  int multicursor_count;
  struct {
    int x;
    int y;
  } *multicursors;
} editor_undo_entry;

struct editor_config {
  int cursor_x, cursor_y;
  int render_cursor_x;
  int screen_rows, screen_cols;
  int row_offset;
  int col_offset;

  char status_message[80];
  time_t status_message_time;
  char *filename;
  bool file_modified;
  int quit_times;
  int number_of_rows;
  editor_row *row;

  int multicursor_count;
  struct {
    int x;
    int y;
  } *multicursors;
  int awaiting_ctrl_k;

  int undo_count;
  int undo_capacity;
  editor_undo_entry *undo_stack;

  struct termios original_terminal_state;
};

extern struct editor_config EDITOR;

/* functions used by `main` */
void enable_raw_mode();
void disable_raw_mode();
void init_editor();
void open_file(char *filename);
void set_status_message(const char *fmt, ...);
void refresh_screen();
void process_keypress();

#endif /* EDI_H */
