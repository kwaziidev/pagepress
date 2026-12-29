#ifndef FILE_UTIL_H
#define FILE_UTIL_H

#include <stddef.h>

// Read the whole file and append '\0'. Optionally returns the byte length.
char *file_read_all(const char *path, size_t *len_out);
char *file_read_text(const char *path);

// Read all of standard input and append '\0'.
char *file_read_stdin(void);

// Resolve the directory containing file into an absolute path.
void path_dir_of(const char *file, char *out, size_t size);

#endif
