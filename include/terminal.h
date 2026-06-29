#ifndef TERMINAL_H
#define TERMINAL_H

#include "edi.h"
#include "abuf.h"

void reposition_cursor_at(struct append_buffer *ab, int x, int y);
void reposition_cursor(struct append_buffer *ab);
void clear_screen(struct append_buffer *ab);
void hide_cursor(struct append_buffer *ab);
void show_cursor(struct append_buffer *ab);
void clear_screen_for_quit();
void die(const char *s);

void disable_raw_mode();
void enable_raw_mode();
int get_cursor_position(int *rows, int *cols);
int get_window_size(int *rows, int *cols);

#endif /* TERMINAL_H */
