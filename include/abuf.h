#ifndef ABUF_H
#define ABUF_H

struct append_buffer {
  char *b;
  int len;
};

#define ABUF_INIT { NULL, 0 }

void append_buffer_append(struct append_buffer *ab, const char *append_s,
                          int append_len);
void append_buffer_free(struct append_buffer *ab);

#endif /* ABUF_H */
