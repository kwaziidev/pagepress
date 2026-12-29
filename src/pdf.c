#include "pdf.h"

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static const char *temp_dir(void) {
  const char *tmp = getenv("TMPDIR");
  return (tmp && tmp[0]) ? tmp : "/tmp";
}

void pdf_output_path(char *out, size_t size) {
  const char *tmp = temp_dir();
  size_t len = strlen(tmp);
  if (len > 1 && tmp[len - 1] == '/') {
    snprintf(out, size, "%.*s/pagepress.pdf", (int)(len - 1), tmp);
  } else {
    snprintf(out, size, "%s/pagepress.pdf", tmp);
  }
}

static int command_exists(const char *cmd) {
  char buf[256];
  snprintf(buf, sizeof(buf), "command -v %s >/dev/null 2>&1", cmd);
  return system(buf) == 0;
}

static const char *find_browser(void) {
  static const char *const absolute_paths[] = {
      "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
      "/Applications/Chromium.app/Contents/MacOS/Chromium",
      "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge",
      "/Applications/Brave Browser.app/Contents/MacOS/Brave Browser",
      "/usr/bin/google-chrome",
      "/usr/bin/chromium",
      "/usr/bin/chromium-browser",
  };
  for (size_t i = 0; i < sizeof(absolute_paths) / sizeof(absolute_paths[0]);
       i++) {
    if (access(absolute_paths[i], X_OK) == 0)
      return absolute_paths[i];
  }

  static const char *const commands[] = {
      "google-chrome",
      "chromium",
      "chromium-browser",
      "microsoft-edge",
  };
  for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
    if (command_exists(commands[i]))
      return commands[i];
  }
  return NULL;
}

static void remove_tree(const char *path) {
  DIR *dir = opendir(path);
  if (!dir) {
    unlink(path);
    return;
  }
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
      continue;
    char child[PATH_MAX];
    if (snprintf(child, sizeof(child), "%s/%s", path, entry->d_name) >=
        (int)sizeof(child))
      continue;
    struct stat st;
    if (lstat(child, &st) == 0 && S_ISDIR(st.st_mode))
      remove_tree(child);
    else
      unlink(child);
  }
  closedir(dir);
  rmdir(path);
}

static int wait_for_child(pid_t pid, int timeout_ms) {
  int waited = 0;
  while (waited < timeout_ms) {
    int status = 0;
    pid_t rc = waitpid(pid, &status, WNOHANG);
    if (rc == pid)
      return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
    if (rc < 0)
      return -1;
    usleep(100000);
    waited += 100;
  }
  kill(pid, SIGKILL);
  waitpid(pid, NULL, 0);
  return -1;
}

int pdf_export_url(const char *url, const char *out_path) {
  const char *browser = find_browser();
  if (!browser) {
    fprintf(stderr, "PDF export: Chrome/Chromium not found\n");
    return -1;
  }

  char profile_template[PATH_MAX];
  if (snprintf(profile_template, sizeof(profile_template),
               "%s/pagepress-chrome-XXXXXX", temp_dir()) >=
      (int)sizeof(profile_template))
    return -1;
  if (!mkdtemp(profile_template))
    return -1;

  char profile_arg[PATH_MAX + 32];
  char output_arg[PATH_MAX + 32];
  snprintf(profile_arg, sizeof(profile_arg), "--user-data-dir=%s",
           profile_template);
  snprintf(output_arg, sizeof(output_arg), "--print-to-pdf=%s", out_path);

  unlink(out_path);

  char *const argv[] = {
      (char *)browser,
      "--headless=new",
      "--disable-gpu",
      "--no-sandbox",
      "--no-first-run",
      "--disable-background-networking",
      profile_arg,
      output_arg,
      "--no-pdf-header-footer",
      (char *)url,
      NULL,
  };

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null",
                                   O_WRONLY, 0);
  posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null",
                                   O_WRONLY, 0);

  pid_t pid = 0;
  int rc = posix_spawnp(&pid, browser, &actions, NULL, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  if (rc != 0) {
    remove_tree(profile_template);
    return -1;
  }

  int result = wait_for_child(pid, 15000);
  remove_tree(profile_template);

  if (result != 0) {
    unlink(out_path);
    return -1;
  }
  struct stat st;
  if (stat(out_path, &st) != 0 || st.st_size <= 0) {
    unlink(out_path);
    return -1;
  }
  return 0;
}
