#ifndef RENDER_H
#define RENDER_H

#include "edi.h"
#include "abuf.h"

void write_buffer(struct append_buffer *ab);
void draw_welcome_message(struct append_buffer *ab);
void draw_rows(struct append_buffer *ab);
void draw_status_bar(struct append_buffer *ab);
void draw_message_bar(struct append_buffer *ab);
void refresh_screen();
void scroll();

#endif /* RENDER_H */
