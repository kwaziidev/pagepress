#ifndef PREVIEW_STATE_H
#define PREVIEW_STATE_H

// Set the initial document and theme. Takes ownership of all strings.
void preview_state_set_initial(char *title, char *body, char *theme_css);

// Replace the document content and allow the caller to pass ownership.
void preview_state_update_document(char *title, char *body);

// Copy the latest rendered HTML body. Caller owns the result.
char *preview_state_copy_body(void);

// Copy the latest title and rendered body. Caller owns both.
// Returns 0 on success, -1 if the state is not ready or allocation fails.
int preview_state_copy_document(char **title_out, char **body_out);

// Copy the theme CSS. Caller owns the result.
char *preview_state_copy_theme(void);

// SSE integration: get current version and wait for the next change.
unsigned long preview_state_version(void);
// Returns 1 if the version changed, 0 on timeout. Updates *seen.
int preview_state_wait_change(unsigned long *seen, int timeout_seconds);

void preview_state_free(void);

#endif
