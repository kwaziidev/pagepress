#ifndef CLIPBOARD_H
#define CLIPBOARD_H

// Called when clipboard text changes to new non-empty content.
typedef void (*clipboard_callback_fn)(const char *text, void *ctx);

// Start a detached thread that polls the system clipboard.
// Returns 0 on success, -1 on failure.
int clipboard_start(clipboard_callback_fn on_change, void *ctx);

// Put a file reference (path) on the clipboard so it can be pasted as a file.
// Returns 0 on success, -1 on failure.
int clipboard_set_file(const char *path);

#endif
