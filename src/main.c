#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "clipboard.h"
#include "file_util.h"
#include "markdown.h"
#include "pdf.h"
#include "preview_server.h"
#include "preview_state.h"
#include "watcher.h"

#ifdef __APPLE__
#define BROWSER_CMD "open"
#elif __linux__
#define BROWSER_CMD "xdg-open"
#elif _WIN32
#define BROWSER_CMD "start"
#else
#define BROWSER_CMD "open"
#endif

static void on_signal(int sig) { _exit(128 + sig); }

static void usage(const char *prog) {
  fprintf(stderr, "Usage: %s [options] [<markdown_file.md>]\n", prog);
  fprintf(stderr, "Options:\n");
  fprintf(stderr, "  -s, --style <style.css>  Use theme CSS\n");
  fprintf(stderr,
          "  -c, --clipboard          Preview copied clipboard text in browser\n");
  fprintf(stderr,
          "  -p, --copy-pdf           With --clipboard: export copied text to PDF\n"
          "                           and put the PDF file on the clipboard\n");
  fprintf(stderr, "Examples:\n");
  fprintf(stderr, "  %s README.md\n", prog);
  fprintf(stderr, "  %s --style themes/default.css README.md\n", prog);
  fprintf(stderr, "  %s --clipboard\n", prog);
  fprintf(stderr, "  %s --clipboard --copy-pdf\n", prog);
  fprintf(stderr, "  cat README.md | %s\n", prog);
}

static int stdin_is_pipe(void) {
  struct stat st;
  if (isatty(STDIN_FILENO))
    return 0;
  if (fstat(STDIN_FILENO, &st) != 0)
    return 0;
  return S_ISFIFO(st.st_mode) || S_ISREG(st.st_mode);
}

static void open_browser(const char *url) {
  char cmd[256];
  snprintf(cmd, sizeof(cmd), "%s \"%s\"", BROWSER_CMD, url);
  int ret = system(cmd);
  if (ret != 0) {
    fprintf(stderr, "Failed to open browser. Please open %s manually.\n", url);
  }
}

typedef struct {
  const char *url;
  int copy_pdf;
} clipboard_context;

static void on_clipboard_text(const char *text, void *ctx) {
  clipboard_context *clip = ctx;
  char *body = markdown_render_string(text);
  char *title = strdup("Clipboard");
  if (!body || !title) {
    free(body);
    free(title);
    return;
  }
  preview_state_update_document(title, body);

  if (!clip || !clip->copy_pdf)
    return;

  char pdf_path[PATH_MAX];
  pdf_output_path(pdf_path, sizeof(pdf_path));
  if (pdf_export_url(clip->url, pdf_path) != 0) {
    fprintf(stderr, "Failed to export clipboard content to PDF\n");
    return;
  }
  if (clipboard_set_file(pdf_path) != 0) {
    fprintf(stderr, "Failed to put PDF on clipboard\n");
    return;
  }
  printf("Copied PDF to clipboard: %s\n", pdf_path);
  fflush(stdout);
}

static int reload_document(const char *path, void *ctx) {
  (void)ctx;
  char *title = NULL;
  char *body = markdown_render(path, &title);
  if (!body)
    return -1;
  preview_state_update_document(title, body);
  return 0;
}

int main(int argc, char *argv[]) {
  const char *md_path = NULL;
  const char *theme_path = NULL;
  int clipboard_mode = 0;
  int copy_pdf_mode = 0;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--clipboard") == 0 || strcmp(argv[i], "-c") == 0) {
      clipboard_mode = 1;
    } else if (strcmp(argv[i], "--copy-pdf") == 0 ||
               strcmp(argv[i], "-p") == 0) {
      copy_pdf_mode = 1;
    } else if ((strcmp(argv[i], "--style") == 0 ||
                strcmp(argv[i], "-s") == 0) &&
               i + 1 < argc) {
      theme_path = argv[++i];
    } else if (argv[i][0] == '-') {
      fprintf(stderr, "Unknown option: %s\n", argv[i]);
      usage(argv[0]);
      return 1;
    } else if (!md_path) {
      md_path = argv[i];
    }
  }
  if (copy_pdf_mode && !clipboard_mode) {
    fprintf(stderr, "Option --copy-pdf requires --clipboard\n");
    usage(argv[0]);
    return 1;
  }

  int stdin_mode = !md_path && !clipboard_mode && stdin_is_pipe();
  if (!md_path && !clipboard_mode && !stdin_mode) {
    usage(argv[0]);
    return 1;
  }

  if (md_path && access(md_path, R_OK) != 0) {
    perror("File not readable");
    return 1;
  }
  if (theme_path && access(theme_path, R_OK) != 0) {
    perror("Style file not readable");
    return 1;
  }

  char md_dir[PATH_MAX] = {0};
  char theme_dir[PATH_MAX] = {0};
  if (md_path)
    path_dir_of(md_path, md_dir, sizeof(md_dir));
  if (theme_path)
    path_dir_of(theme_path, theme_dir, sizeof(theme_dir));

  char *title = NULL;
  char *body = NULL;
  if (md_path) {
    body = markdown_render(md_path, &title);
    if (!body) {
      fprintf(stderr, "Failed to read or parse markdown\n");
      return 1;
    }
  } else if (stdin_mode) {
    char *input = file_read_stdin();
    if (!input) {
      fprintf(stderr, "Failed to read standard input\n");
      return 1;
    }
    body = markdown_render_string(input);
    free(input);
    title = strdup("stdin");
    if (!body || !title) {
      free(body);
      free(title);
      fprintf(stderr, "Out of memory\n");
      return 1;
    }
  } else {
    title = strdup("Clipboard");
    body = strdup("");
    if (!title || !body) {
      free(title);
      free(body);
      fprintf(stderr, "Out of memory\n");
      return 1;
    }
  }
  char *theme_css = theme_path ? file_read_text(theme_path) : strdup("");
  if (!theme_css) {
    fprintf(stderr, "Failed to read style file\n");
    free(title);
    free(body);
    return 1;
  }
  preview_state_set_initial(title, body, theme_css);

  signal(SIGPIPE, SIG_IGN);
  signal(SIGINT, on_signal);
  signal(SIGTERM, on_signal);

  int port = 0;
  preview_server_config server_config = {
      .md_dir = md_dir,
      .theme_dir = theme_dir,
  };
  if (preview_server_start(&server_config, &port) != 0)
    return 1;

  if (md_path && watcher_start(md_path, reload_document, NULL) != 0) {
    fprintf(stderr, "Failed to start watcher thread\n");
    return 1;
  }

  char url[64];
  snprintf(url, sizeof(url), "http://127.0.0.1:%d/", port);

  clipboard_context clip_ctx = {
      .url = url,
      .copy_pdf = copy_pdf_mode,
  };
  if (clipboard_mode &&
      clipboard_start(on_clipboard_text, &clip_ctx) != 0) {
    fprintf(stderr, "Failed to start clipboard watcher\n");
    return 1;
  }

  printf("Markdown Preview\n");
  if (md_path)
    printf("File: %s\n", md_path);
  if (stdin_mode)
    printf("Input: stdin\n");
  if (theme_path)
    printf("Style: %s\n", theme_path);
  printf("URL:  %s\n", url);
  if (clipboard_mode)
    printf("Clipboard: waiting for copied text%s...\n\n",
           copy_pdf_mode ? " (PDF to clipboard)" : "");
  else if (stdin_mode)
    printf("Reading Markdown from standard input...\n\n");
  else
    printf("Watching for changes...\n\n");
  fflush(stdout);

  open_browser(url);

  printf("Press Ctrl+C to exit...");
  fflush(stdout);
  for (;;)
    pause();
}
