#include "preview_server.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "embedded_assets.h"
#include "http_server.h"
#include "preview_state.h"

#define SSE_PING_SECONDS 15

static char g_md_dir[PATH_MAX];
static char g_theme_dir[PATH_MAX];
static const char *const g_static_dirs[] = {g_theme_dir, g_md_dir};

static void write_html_template(FILE *out, const char *title,
                                const char *body) {
  const struct {
    const char *token;
    const char *value;
  } replacements[] = {
      {"{{PAGE_TITLE}}", title},
      {"{{APP_CSS}}", ASSET_APP_CSS},
      {"{{DOC_TITLE}}", title},
      {"{{BODY}}", body},
      {"{{APP_JS}}", ASSET_APP_JS},
  };

  const char *p = ASSET_INDEX_HTML;
  while (*p) {
    int replaced = 0;
    if (p[0] == '{' && p[1] == '{') {
      for (size_t i = 0; i < sizeof(replacements) / sizeof(replacements[0]);
           i++) {
        size_t len = strlen(replacements[i].token);
        if (strncmp(p, replacements[i].token, len) == 0) {
          fputs(replacements[i].value, out);
          p += len;
          replaced = 1;
          break;
        }
      }
    }
    if (!replaced)
      fputc(*p++, out);
  }
}

static void handle_theme(http_response *res, void *ctx) {
  (void)ctx;
  char *css = preview_state_copy_theme();
  if (!css)
    css = strdup("");
  if (!css) {
    http_respond_error(res, 500, "Out of memory");
    return;
  }
  http_respond_text(res, 200, "text/css; charset=utf-8", css);
  free(css);
}

static void handle_sse(http_response *res, void *ctx) {
  (void)ctx;
  if (http_sse_open(res) != 0 || http_sse_comment(res, "connected") != 0)
    return;

  unsigned long seen = preview_state_version();
  while (1) {
    int changed = preview_state_wait_change(&seen, SSE_PING_SECONDS);
    if (changed) {
      char msg[32];
      snprintf(msg, sizeof(msg), "%lu", seen);
      if (http_sse_event(res, msg) != 0)
        break;
    } else {
      if (http_sse_comment(res, "ping") != 0)
        break;
    }
  }
}

static void handle_root(http_response *res, void *ctx) {
  (void)ctx;
  char *title = NULL;
  char *body = NULL;
  if (preview_state_copy_document(&title, &body) != 0) {
    free(title);
    free(body);
    http_respond_error(res, 500, "Not ready");
    return;
  }

  char *page = NULL;
  size_t page_len = 0;
  FILE *mem = open_memstream(&page, &page_len);
  if (!mem) {
    free(title);
    free(body);
    http_respond_error(res, 500, "Out of memory");
    return;
  }
  write_html_template(mem, title, body);
  fclose(mem);
  free(title);
  free(body);

  if (page) {
    http_respond(res, 200, "text/html; charset=utf-8", page, page_len);
    free(page);
  }
}

static void handle_content(http_response *res, void *ctx) {
  (void)ctx;
  char *body = preview_state_copy_body();
  if (!body) {
    http_respond_error(res, 500, "Not ready");
    return;
  }
  http_respond_text(res, 200, "text/html; charset=utf-8", body);
  free(body);
}

int preview_server_start(const preview_server_config *config, int *port_out) {
  if (!config || !port_out)
    return -1;
  snprintf(g_md_dir, sizeof(g_md_dir), "%s",
           config->md_dir ? config->md_dir : "");
  snprintf(g_theme_dir, sizeof(g_theme_dir), "%s",
           config->theme_dir ? config->theme_dir : "");

  static const http_route routes[] = {
      {"/", handle_root, NULL},
      {"/content", handle_content, NULL},
      {"/events", handle_sse, NULL},
      {"/theme.css", handle_theme, NULL},
  };
  http_server_config http_config = {
      .routes = routes,
      .route_count = sizeof(routes) / sizeof(routes[0]),
      .static_dirs = g_static_dirs,
      .static_dir_count = sizeof(g_static_dirs) / sizeof(g_static_dirs[0]),
  };
  return http_server_start(&http_config, port_out);
}
