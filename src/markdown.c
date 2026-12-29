#include "markdown.h"

#include <cmark.h>
#include <stdlib.h>
#include <string.h>

#include "file_util.h"

// Get file name without directory and extension.
static char *get_title(const char *path) {
  const char *basename = strrchr(path, '/');
  if (basename)
    basename++;
  else
    basename = path;

  char *title = strdup(basename);
  if (!title)
    return NULL;
  char *dot = strrchr(title, '.');
  if (dot)
    *dot = '\0';
  return title;
}

char *markdown_render_string(const char *content) {
  return cmark_markdown_to_html(content, strlen(content), CMARK_OPT_DEFAULT);
}

char *markdown_render(const char *path, char **title_out) {
  char *md_content = file_read_text(path);
  if (!md_content)
    return NULL;

  char *html_body = markdown_render_string(md_content);
  free(md_content);
  if (!html_body)
    return NULL;

  *title_out = get_title(path);
  return html_body;
}
