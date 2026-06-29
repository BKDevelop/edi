#ifndef INPUT_H
#define INPUT_H

#include "edi.h"

int read_keypress();
void process_keypress();
char *editor_prompt(char *prompt);
void move_cursor(int key_pressed);

#endif /* INPUT_H */
