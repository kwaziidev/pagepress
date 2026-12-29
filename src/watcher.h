#ifndef WATCHER_H
#define WATCHER_H

// Called when the watched file changes. Return 0 on success; non-zero retries.
typedef int (*watcher_callback_fn)(const char *path, void *ctx);

// Start polling path in a detached thread. Returns 0 on success, -1 on failure.
int watcher_start(const char *path, watcher_callback_fn on_change, void *ctx);

#endif
