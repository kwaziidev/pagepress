#include "file_util.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *file_read_all(const char *path, size_t *len_out) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;

  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (size < 0) {
    fclose(f);
    return NULL;
  }

  char *content = malloc((size_t)size + 1);
  if (!content) {
    fclose(f);
    return NULL;
  }
  if (fread(content, 1, (size_t)size, f) != (size_t)size) {
    free(content);
    fclose(f);
    return NULL;
  }
  content[size] = '\0';
  fclose(f);
  if (len_out)
    *len_out = (size_t)size;
  return content;
}

char *file_read_text(const char *path) { return file_read_all(path, NULL); }

char *file_read_stdin(void) {
  size_t cap = 4096;
  size_t len = 0;
  char *buf = malloc(cap);
  if (!buf)
    return NULL;

  while (1) {
    if (len + 1 >= cap) {
      cap *= 2;
      char *next = realloc(buf, cap);
      if (!next) {
        free(buf);
        return NULL;
      }
      buf = next;
    }
    size_t n = fread(buf + len, 1, cap - len - 1, stdin);
    len += n;
    if (n == 0) {
      if (ferror(stdin)) {
        free(buf);
        return NULL;
      }
      break;
    }
  }
  buf[len] = '\0';
  return buf;
}

void path_dir_of(const char *file, char *out, size_t size) {
  out[0] = '\0';
  char resolved[PATH_MAX];
  if (!realpath(file, resolved))
    return;
  char *slash = strrchr(resolved, '/');
  if (!slash)
    return;
  if (slash == resolved) {
    snprintf(out, size, "/");
    return;
  }
  *slash = '\0';
  snprintf(out, size, "%s", resolved);
}
