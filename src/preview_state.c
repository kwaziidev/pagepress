#include "preview_state.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static char *g_body = NULL;
static char *g_title = NULL;
static char *g_theme_css = NULL;
static unsigned long g_version = 0;

void preview_state_set_initial(char *title, char *body, char *theme_css) {
  pthread_mutex_lock(&g_lock);
  free(g_title);
  free(g_body);
  free(g_theme_css);
  g_title = title;
  g_body = body;
  g_theme_css = theme_css;
  g_version = 1;
  pthread_mutex_unlock(&g_lock);
}

void preview_state_update_document(char *title, char *body) {
  pthread_mutex_lock(&g_lock);
  free(g_title);
  free(g_body);
  g_title = title;
  g_body = body;
  g_version++;
  pthread_cond_broadcast(&g_cond);
  pthread_mutex_unlock(&g_lock);
}

static char *copy_locked(const char *src) {
  return src ? strdup(src) : NULL;
}

int preview_state_copy_document(char **title_out, char **body_out) {
  pthread_mutex_lock(&g_lock);
  *title_out = copy_locked(g_title);
  *body_out = copy_locked(g_body);
  int ok = (*title_out && *body_out);
  pthread_mutex_unlock(&g_lock);
  return ok ? 0 : -1;
}

char *preview_state_copy_body(void) {
  pthread_mutex_lock(&g_lock);
  char *body = copy_locked(g_body);
  pthread_mutex_unlock(&g_lock);
  return body;
}

char *preview_state_copy_theme(void) {
  pthread_mutex_lock(&g_lock);
  char *css = copy_locked(g_theme_css);
  pthread_mutex_unlock(&g_lock);
  return css;
}

unsigned long preview_state_version(void) {
  pthread_mutex_lock(&g_lock);
  unsigned long version = g_version;
  pthread_mutex_unlock(&g_lock);
  return version;
}

int preview_state_wait_change(unsigned long *seen, int timeout_seconds) {
  pthread_mutex_lock(&g_lock);
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  ts.tv_sec += timeout_seconds;
  while (g_version == *seen) {
    int rc = pthread_cond_timedwait(&g_cond, &g_lock, &ts);
    if (rc == ETIMEDOUT)
      break;
  }
  int changed = (g_version != *seen);
  *seen = g_version;
  pthread_mutex_unlock(&g_lock);
  return changed;
}

void preview_state_free(void) {
  pthread_mutex_lock(&g_lock);
  free(g_title);
  free(g_body);
  free(g_theme_css);
  g_title = NULL;
  g_body = NULL;
  g_theme_css = NULL;
  pthread_mutex_unlock(&g_lock);
}
