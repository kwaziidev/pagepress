#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include <stddef.h>

typedef struct http_response http_response;

typedef void (*http_handler_fn)(http_response *res, void *ctx);

typedef struct {
  const char *path;
  http_handler_fn handler;
  void *ctx;
} http_route;

typedef struct {
  const http_route *routes;
  size_t route_count;
  const char *const *static_dirs;
  size_t static_dir_count;
} http_server_config;

// Starts a local HTTP server on 127.0.0.1 with an ephemeral port.
// Exact routes are matched first (query string ignored); unmatched paths are
// served from static_dirs. Returns 0 on success and stores the port in
// *port_out, or -1 on failure.
int http_server_start(const http_server_config *config, int *port_out);

// Send a complete HTTP response. The response owns no copies of the buffers.
void http_respond(http_response *res, int status, const char *content_type,
                  const void *body, size_t body_len);
void http_respond_text(http_response *res, int status, const char *content_type,
                       const char *text);
void http_respond_error(http_response *res, int status, const char *message);

// Server-Sent Events helpers. All return 0 on success and -1 on write failure.
int http_sse_open(http_response *res);
int http_sse_comment(http_response *res, const char *text);
int http_sse_event(http_response *res, const char *data);

#endif
