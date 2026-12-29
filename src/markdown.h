#ifndef MARKDOWN_H
#define MARKDOWN_H

// Render a Markdown file to HTML. Title is allocated and returned via title_out.
char *markdown_render(const char *path, char **title_out);

// Render an in-memory Markdown string to HTML. Caller owns the result.
char *markdown_render_string(const char *content);

#endif
