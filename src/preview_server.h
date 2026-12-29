#ifndef PREVIEW_SERVER_H
#define PREVIEW_SERVER_H

typedef struct {
  const char *md_dir;
  const char *theme_dir;
} preview_server_config;

// Start the preview HTTP server on an ephemeral loopback port.
// Returns 0 on success and stores the port in *port_out.
int preview_server_start(const preview_server_config *config, int *port_out);

#endif
