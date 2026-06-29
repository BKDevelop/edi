#include "../include/abuf.h"

#include <stdlib.h>
#include <string.h>

void append_buffer_append(struct append_buffer *ab, const char *append_s,
                          int append_len) {
  char *new = realloc(ab->b, ab->len + append_len);

  if (new == NULL)
    return;
  memcpy(&new[ab->len], append_s, append_len);
  ab->b = new;
  ab->len += append_len;
}

void append_buffer_free(struct append_buffer *ab) { free(ab->b); }
