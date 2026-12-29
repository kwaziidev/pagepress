#include "watcher.h"

#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __APPLE__
#define STAT_MTIME(st) ((st).st_mtimespec)
#elif __linux__
#define STAT_MTIME(st) ((st).st_mtim)
#else
#define STAT_MTIME(st) ((st).st_mtim)
#endif

#define WATCH_INTERVAL_US 250000 // 250ms

typedef struct {
  char path[PATH_MAX];
  watcher_callback_fn on_change;
  void *ctx;
} watcher_args;

static int file_changed(const struct stat *a, const struct stat *b) {
  return a->st_size != b->st_size ||
         STAT_MTIME(*a).tv_sec != STAT_MTIME(*b).tv_sec ||
         STAT_MTIME(*a).tv_nsec != STAT_MTIME(*b).tv_nsec;
}

static void *watch_thread(void *arg) {
  watcher_args *args = arg;
  char path[PATH_MAX];
  snprintf(path, sizeof(path), "%s", args->path);
  watcher_callback_fn on_change = args->on_change;
  void *ctx = args->ctx;
  free(args);

  struct stat last;
  int have_last = (stat(path, &last) == 0);

  while (1) {
    usleep(WATCH_INTERVAL_US);
    struct stat st;
    if (stat(path, &st) != 0)
      continue;
    if (have_last && !file_changed(&st, &last))
      continue;
    if (on_change(path, ctx) != 0)
      continue;
    last = st;
    have_last = 1;
  }
  return NULL;
}

int watcher_start(const char *path, watcher_callback_fn on_change, void *ctx) {
  watcher_args *args = malloc(sizeof(*args));
  if (!args)
    return -1;
  snprintf(args->path, sizeof(args->path), "%s", path);
  args->on_change = on_change;
  args->ctx = ctx;

  pthread_t tid;
  if (pthread_create(&tid, NULL, watch_thread, args) != 0) {
    free(args);
    return -1;
  }
  pthread_detach(tid);
  return 0;
}
