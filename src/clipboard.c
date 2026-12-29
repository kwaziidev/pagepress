#include "clipboard.h"

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __APPLE__
#include <spawn.h>
extern char **environ;
#endif

#ifdef __APPLE__
#define CLIPBOARD_CMD "pbpaste"
#elif __linux__
#define CLIPBOARD_CMD \
  "(xclip -selection clipboard -out 2>/dev/null || xsel --clipboard --output 2>/dev/null)"
#elif _WIN32
#define CLIPBOARD_CMD "powershell -NoProfile -Command Get-Clipboard"
#else
#define CLIPBOARD_CMD "pbpaste"
#endif

#define CLIPBOARD_INTERVAL_US 300000 // 300ms

typedef struct {
  clipboard_callback_fn on_change;
  void *ctx;
} clipboard_args;

static char *read_clipboard(void) {
  FILE *pipe = popen(CLIPBOARD_CMD, "r");
  if (!pipe)
    return NULL;

  size_t cap = 4096;
  size_t len = 0;
  char *buf = malloc(cap);
  if (!buf) {
    pclose(pipe);
    return NULL;
  }

  while (1) {
    if (len + 1 >= cap) {
      cap *= 2;
      char *next = realloc(buf, cap);
      if (!next) {
        free(buf);
        pclose(pipe);
        return NULL;
      }
      buf = next;
    }
    size_t n = fread(buf + len, 1, cap - len - 1, pipe);
    len += n;
    if (n == 0)
      break;
  }
  buf[len] = '\0';
  pclose(pipe);
  return buf;
}

static int has_text(const char *s) {
  for (; *s; s++) {
    if (*s != ' ' && *s != '\t' && *s != '\n' && *s != '\r' && *s != '\f' &&
        *s != '\v')
      return 1;
  }
  return 0;
}

static void *clipboard_thread(void *arg) {
  clipboard_args *args = arg;
  clipboard_callback_fn on_change = args->on_change;
  void *ctx = args->ctx;
  free(args);

  char *last = read_clipboard();
  if (!last)
    last = strdup("");

  while (1) {
    usleep(CLIPBOARD_INTERVAL_US);
    char *current = read_clipboard();
    if (!current)
      continue;
    if (last && strcmp(current, last) == 0) {
      free(current);
      continue;
    }
    free(last);
    last = current;
    if (has_text(last))
      on_change(last, ctx);
  }
  return NULL;
}

int clipboard_start(clipboard_callback_fn on_change, void *ctx) {
  clipboard_args *args = malloc(sizeof(*args));
  if (!args)
    return -1;
  args->on_change = on_change;
  args->ctx = ctx;

  pthread_t tid;
  if (pthread_create(&tid, NULL, clipboard_thread, args) != 0) {
    free(args);
    return -1;
  }
  pthread_detach(tid);
  return 0;
}

#ifdef __APPLE__
int clipboard_set_file(const char *path) {
  char *const argv[] = {
      "osascript",
      "-e",
      "on run argv",
      "-e",
      "set the clipboard to (POSIX file (item 1 of argv))",
      "-e",
      "end run",
      (char *)path,
      NULL,
  };
  pid_t pid = 0;
  if (posix_spawnp(&pid, "osascript", NULL, NULL, argv, environ) != 0)
    return -1;
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR)
      return -1;
  }
  return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}
#elif __linux__
int clipboard_set_file(const char *path) {
  char uri[PATH_MAX + 8];
  if (snprintf(uri, sizeof(uri), "file://%s\n", path) >= (int)sizeof(uri))
    return -1;

  int pipefd[2];
  if (pipe(pipefd) != 0)
    return -1;
  pid_t pid = fork();
  if (pid < 0) {
    close(pipefd[0]);
    close(pipefd[1]);
    return -1;
  }
  if (pid == 0) {
    close(pipefd[1]);
    dup2(pipefd[0], STDIN_FILENO);
    close(pipefd[0]);
    execlp("xclip", "xclip", "-selection", "clipboard", "-t", "text/uri-list",
           (char *)NULL);
    _exit(127);
  }
  close(pipefd[0]);
  size_t len = strlen(uri);
  ssize_t written = write(pipefd[1], uri, len);
  close(pipefd[1]);
  if (written != (ssize_t)len) {
    waitpid(pid, NULL, 0);
    return -1;
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR)
      return -1;
  }
  return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}
#elif _WIN32
int clipboard_set_file(const char *path) {
  char cmd[PATH_MAX * 2 + 64];
  if (snprintf(cmd, sizeof(cmd), "powershell -NoProfile -Command Set-Clipboard -Path '%s'", path) >= (int)sizeof(cmd))
    return -1;
  return system(cmd) == 0 ? 0 : -1;
}
#else
int clipboard_set_file(const char *path) {
  (void)path;
  return -1;
}
#endif
