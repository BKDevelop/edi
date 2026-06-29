#ifndef INPUT_H
#define INPUT_H

#include "edi.h"

int read_keypress();
void process_keypress();
char *editor_prompt(char *prompt);
void move_cursor(int key_pressed);
void add_next_occurrence();
void skip_next_occurrence();
void editor_undo();

#endif /* INPUT_H */
