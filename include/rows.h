#ifndef ROWS_H
#define ROWS_H

#include "edi.h"
#include <sys/types.h>

int cursor_x_to_render_x(editor_row *row, int cursor_x);
void update_render_row(editor_row *row);
void insert_editor_row_at(int at_y, char *line, ssize_t line_length);
void insert_char_in_row(editor_row *row, int at, int c);
void append_string_to_row(editor_row *row, char *string, size_t length);
void delete_char_in_row(editor_row *row, int at);
void free_row(editor_row *row);
void delete_row(int at);

void insert_char(int c);
void insert_new_line();
void delete_char();

char *editor_row_to_string(int *buffer_length);
void open_file(char *filename);
void save_file();
void editor_find();

#endif /* ROWS_H */
