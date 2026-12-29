#include "http_server.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "file_util.h"

struct http_response {
  int fd;
};

static http_server_config g_config;

static int write_all(int fd, const void *buf, size_t len) {
  const char *p = buf;
  size_t off = 0;
  while (off < len) {
    ssize_t n = send(fd, p + off, len - off, 0);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (n == 0)
      return -1;
    off += (size_t)n;
  }
  return 0;
}

static const char *status_text(int status) {
  switch (status) {
  case 200:
    return "OK";
  case 400:
    return "Bad Request";
  case 404:
    return "Not Found";
  case 405:
    return "Method Not Allowed";
  case 500:
    return "Internal Server Error";
  default:
    return "OK";
  }
}

void http_respond(http_response *res, int status, const char *content_type,
                  const void *body, size_t body_len) {
  char header[512];
  int hlen = snprintf(header, sizeof(header),
                      "HTTP/1.1 %d %s\r\n"
                      "Content-Type: %s\r\n"
                      "Content-Length: %zu\r\n"
                      "Cache-Control: no-store\r\n"
                      "Connection: close\r\n"
                      "\r\n",
                      status, status_text(status), content_type, body_len);
  if (hlen > 0 && write_all(res->fd, header, (size_t)hlen) == 0 && body_len > 0)
    write_all(res->fd, body, body_len);
}

void http_respond_text(http_response *res, int status, const char *content_type,
                       const char *text) {
  http_respond(res, status, content_type, text, strlen(text));
}

void http_respond_error(http_response *res, int status, const char *message) {
  http_respond_text(res, status, "text/plain; charset=utf-8", message);
}

int http_sse_open(http_response *res) {
  static const char headers[] = "HTTP/1.1 200 OK\r\n"
                                "Content-Type: text/event-stream\r\n"
                                "Cache-Control: no-cache\r\n"
                                "Connection: keep-alive\r\n"
                                "\r\n";
  return write_all(res->fd, headers, sizeof(headers) - 1);
}

static int sse_write(http_response *res, const char *prefix, const char *text,
                     const char *suffix) {
  if (write_all(res->fd, prefix, strlen(prefix)) != 0 ||
      write_all(res->fd, text, strlen(text)) != 0 ||
      write_all(res->fd, suffix, strlen(suffix)) != 0)
    return -1;
  return 0;
}

int http_sse_comment(http_response *res, const char *text) {
  return sse_write(res, ": ", text, "\n\n");
}

int http_sse_event(http_response *res, const char *data) {
  return sse_write(res, "data: ", data, "\n\n");
}

static const char *mime_type_for(const char *path) {
  static const struct {
    const char *ext;
    const char *type;
  } types[] = {
      {".png", "image/png"},
      {".jpg", "image/jpeg"},
      {".jpeg", "image/jpeg"},
      {".gif", "image/gif"},
      {".svg", "image/svg+xml"},
      {".webp", "image/webp"},
      {".ico", "image/x-icon"},
      {".css", "text/css; charset=utf-8"},
      {".js", "application/javascript; charset=utf-8"},
      {".woff2", "font/woff2"},
      {".woff", "font/woff"},
      {".ttf", "font/ttf"},
      {".otf", "font/otf"},
  };
  const char *ext = strrchr(path, '.');
  if (ext) {
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
      if (strcasecmp(ext, types[i].ext) == 0)
        return types[i].type;
    }
  }
  return "application/octet-stream";
}

static int hex_value(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

static void url_decode(const char *src, char *dst, size_t size) {
  size_t j = 0;
  for (size_t i = 0; src[i] && j + 1 < size; i++) {
    if (src[i] == '%' && isxdigit((unsigned char)src[i + 1]) &&
        isxdigit((unsigned char)src[i + 2])) {
      int hi = hex_value((unsigned char)src[i + 1]);
      int lo = hex_value((unsigned char)src[i + 2]);
      dst[j++] = (char)((hi << 4) | lo);
      i += 2;
    } else {
      dst[j++] = src[i];
    }
  }
  dst[j] = '\0';
}

static int send_file(http_response *res, const char *fullpath) {
  size_t size = 0;
  char *data = file_read_all(fullpath, &size);
  if (!data)
    return 0;
  http_respond(res, 200, mime_type_for(fullpath), data, size);
  free(data);
  return 1;
}

static void serve_static(http_response *res, const char *req_path) {
  char decoded[PATH_MAX];
  url_decode(req_path, decoded, sizeof(decoded));
  const char *rel = decoded;
  while (*rel == '/')
    rel++;
  if (rel[0] == '\0' || strstr(rel, "..") != NULL) {
    http_respond_error(res, 404, "Not Found");
    return;
  }

  for (size_t i = 0; i < g_config.static_dir_count; i++) {
    const char *dir = g_config.static_dirs[i];
    if (dir[0] == '\0')
      continue;
    char full[PATH_MAX];
    snprintf(full, sizeof(full), "%s/%s", dir, rel);
    struct stat st;
    if (stat(full, &st) == 0 && S_ISREG(st.st_mode) &&
        send_file(res, full))
      return;
  }
  http_respond_error(res, 404, "Not Found");
}

static void *handle_client(void *arg) {
  int fd = (int)(intptr_t)arg;
  http_response res = {.fd = fd};
  char req[2048];
  ssize_t n = recv(fd, req, sizeof(req) - 1, 0);
  if (n <= 0) {
    close(fd);
    return NULL;
  }
  req[n] = '\0';

  char method[16] = {0};
  char path[512] = {0};
  if (sscanf(req, "%15s %511s", method, path) != 2 ||
      strcmp(method, "GET") != 0) {
    http_respond_error(&res, 405, "Method Not Allowed");
    close(fd);
    return NULL;
  }

  // Strip query string (e.g. /theme.css?v=123)
  char *query = strchr(path, '?');
  if (query)
    *query = '\0';

  for (size_t i = 0; i < g_config.route_count; i++) {
    if (strcmp(path, g_config.routes[i].path) == 0) {
      g_config.routes[i].handler(&res, g_config.routes[i].ctx);
      close(fd);
      return NULL;
    }
  }

  serve_static(&res, path);
  close(fd);
  return NULL;
}

static void *server_thread(void *arg) {
  int listen_fd = (int)(intptr_t)arg;
  while (1) {
    int cfd = accept(listen_fd, NULL, NULL);
    if (cfd < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    pthread_t t;
    if (pthread_create(&t, NULL, handle_client, (void *)(intptr_t)cfd) == 0) {
      pthread_detach(t);
    } else {
      close(cfd);
    }
  }
  return NULL;
}

int http_server_start(const http_server_config *config, int *port_out) {
  if (!config || !port_out)
    return -1;
  g_config = *config;

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    perror("socket");
    return -1;
  }

  int opt = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;

  if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
    perror("bind");
    close(fd);
    return -1;
  }
  if (listen(fd, 16) != 0) {
    perror("listen");
    close(fd);
    return -1;
  }

  socklen_t addr_len = sizeof(addr);
  if (getsockname(fd, (struct sockaddr *)&addr, &addr_len) != 0) {
    perror("getsockname");
    close(fd);
    return -1;
  }

  pthread_t tid;
  if (pthread_create(&tid, NULL, server_thread, (void *)(intptr_t)fd) != 0) {
    fprintf(stderr, "Failed to start server thread\n");
    close(fd);
    return -1;
  }
  pthread_detach(tid);

  *port_out = ntohs(addr.sin_port);
  return 0;
}
