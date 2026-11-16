/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* shtest: /bin/sh from a C program, as POSIX's C library reaches it:
 * system(), popen() both ways, posix_spawn() and execve() of /bin/sh with
 * arguments a RISC OS command line cannot carry, a "#!" script, a file
 * that is not a program (ENOEXEC), and execvp() finding sh on PATH.
 * Usage: shtest <directory to work in, a POSIX name>.  Writes one line a
 * check, "PASS n what" or "FAIL n what: why", then a total; exit status
 * is the number that failed. */

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int checks, failed;

static void check(int ok, const char *what, const char *why)
{
  checks++;
  if (ok) {
    printf("PASS %d %s\n", checks, what);
  } else {
    failed++;
    printf("FAIL %d %s: %s\n", checks, what, why);
  }
  fflush(stdout);
}

static char *slurp(const char *name, char *buffer, size_t size)
{
  int fd = open(name, O_RDONLY);
  ssize_t n = 0, got;

  buffer[0] = 0;
  if (fd < 0)
    return buffer;
  while (n < (ssize_t)size - 1 && (got = read(fd, buffer + n, size - 1 - (size_t)n)) > 0)
    n += got;
  buffer[n] = 0;
  close(fd);
  return buffer;
}

static void write_file(const char *name, const char *text)
{
  int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0755);
  if (fd >= 0) {
    if (write(fd, text, strlen(text)) < 0)
      perror(name);
    close(fd);
  }
}

static int status_of(pid_t pid)
{
  int status = -1;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
    ;
  return status;
}

int main(int argc, char **argv)
{
  char out[512], buffer[4096], why[600], line[256];
  const char *dir = argc > 1 ? argv[1] : "/tmp";
  int status;
  FILE *f;

  if (chdir(dir) != 0) {
    printf("FAIL 0 chdir %s: %s\n", dir, strerror(errno));
    return 1;
  }
  snprintf(out, sizeof out, "%s/shtest.out", dir);

  /* /bin/sh is there. */
  {
    struct stat st;
    int r = stat("/bin/sh", &st);
    snprintf(why, sizeof why, "stat: %s", r == 0 ? "not a file" : strerror(errno));
    check(r == 0 && S_ISREG(st.st_mode), "stat /bin/sh", why);
  }

  /* system() */
  status = system("exit 3");
  snprintf(why, sizeof why, "status %#x", status);
  check(WIFEXITED(status) && WEXITSTATUS(status) == 3, "system(\"exit 3\") status", why);
  status = system("echo \"sys tem\" | while read a b; do echo \"$b-$a\"; done > shtest.out");
  slurp(out, buffer, sizeof buffer);
  snprintf(why, sizeof why, "status %#x, file [%s]", status, buffer);
  check(status == 0 && strcmp(buffer, "tem-sys\n") == 0, "system() pipeline and redirection", why);
  status = system(NULL);
  snprintf(why, sizeof why, "system(NULL) %d", status);
  check(status != 0, "system(NULL): a shell is there", why);
  status = system("kill -TERM $$");
  snprintf(why, sizeof why, "status %#x", status);
  check(WIFSIGNALED(status) && WTERMSIG(status) == 15, "system() of a shell killed by SIGTERM", why);

  /* popen() for reading and for writing */
  f = popen("for i in 1 2 3; do echo line$i; done; exit 2", "r");
  buffer[0] = 0;
  if (f != NULL) {
    while (fgets(line, sizeof line, f) != NULL)
      strncat(buffer, line, sizeof buffer - strlen(buffer) - 1);
    status = pclose(f);
  } else
    status = -1;
  snprintf(why, sizeof why, "status %#x, read [%s]", status, buffer);
  check(strcmp(buffer, "line1\nline2\nline3\n") == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 2,
        "popen(..., \"r\")", why);
  f = popen("while read l; do echo \"<$l>\"; done > shtest.out", "w");
  if (f != NULL) {
    fputs("alpha\nbeta\n", f);
    status = pclose(f);
  } else
    status = -1;
  slurp(out, buffer, sizeof buffer);
  snprintf(why, sizeof why, "status %#x, file [%s]", status, buffer);
  check(status == 0 && strcmp(buffer, "<alpha>\n<beta>\n") == 0, "popen(..., \"w\")", why);

  /* posix_spawn of /bin/sh, its arguments holding what a RISC OS command
   * line cannot: double quotes, a newline, an empty one, and many. */
  {
    char *args[300];
    char numbers[256][8];
    pid_t pid;
    int n = 0, r;
    args[n++] = "sh";
    args[n++] = "-c";
    args[n++] = "printf '%s|' \"$0\" \"$1\" \"$2\" \"$3\" \"$#\" > shtest.out";
    args[n++] = "zero \"quoted\"";
    args[n++] = "two\nlines";
    args[n++] = "";
    args[n++] = "{ > not redirected }";
    for (int i = 0; i < 250; i++) {
      snprintf(numbers[i], sizeof numbers[i], "%d", i);
      args[n++] = numbers[i];
    }
    args[n] = NULL;
    r = posix_spawn(&pid, "/bin/sh", NULL, NULL, args, environ);
    status = r == 0 ? status_of(pid) : -1;
    slurp(out, buffer, sizeof buffer);
    snprintf(why, sizeof why, "spawn %d, status %#x, file [%s]", r, status, buffer);
    check(r == 0 && status == 0 &&
          strcmp(buffer, "zero \"quoted\"|two\nlines||{ > not redirected }|253|") == 0,
          "posix_spawn /bin/sh, 256 arguments as they are", why);
  }

  /* execve of a "#!" script, with an argument on the "#!" line */
  write_file("shtest-script", "#!/bin/sh -e\necho \"script $0 $1 $-\" > shtest.out\nfalse\necho not reached >> shtest.out\n");
  {
    pid_t pid = fork();
    if (pid == 0) {
      char *args[] = { "shtest-script", "arg1", NULL };
      execve("./shtest-script", args, environ);
      _exit(100 + errno);
    }
    status = status_of(pid);
    slurp(out, buffer, sizeof buffer);
    snprintf(why, sizeof why, "status %#x, file [%s]", status, buffer);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1 &&
          strncmp(buffer, "script ./shtest-script arg1 e", 29) == 0,
          "execve of a #! script (sh -e)", why);
  }

  /* a file of shell commands without "#!": execve says ENOEXEC, and sh
   * runs it itself (POSIX's sh, "Command Search and Execution"); musl's
   * execvp does not, by its own choice */
  write_file("shtest-plain", "echo plain \"$1\" > shtest.out\n");
  {
    pid_t pid = fork();
    if (pid == 0) {
      char *args[] = { "shtest-plain", NULL };
      execve("./shtest-plain", args, environ);
      _exit(errno == ENOEXEC ? 0 : 100);
    }
    status = status_of(pid);
    snprintf(why, sizeof why, "status %#x", status);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "execve of a plain text file: ENOEXEC", why);
    status = system("./shtest-plain viash");
    slurp(out, buffer, sizeof buffer);
    snprintf(why, sizeof why, "status %#x, file [%s]", status, buffer);
    check(status == 0 && strcmp(buffer, "plain viash\n") == 0,
          "sh runs a plain file as a script (ENOEXEC)", why);
  }

  /* execvp("sh") finds it on PATH */
  {
    pid_t pid = fork();
    if (pid == 0) {
      char *args[] = { "sh", "-c", "exit 42", NULL };
      setenv("PATH", "/usr/bin:/bin", 1);
      execvp("sh", args);
      _exit(100 + errno);
    }
    status = status_of(pid);
    snprintf(why, sizeof why, "status %#x", status);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 42, "execvp(\"sh\") on PATH", why);
  }

  /* the shell runs a program by its name on PATH: shtest itself */
  {
    char cmd[700];
    snprintf(cmd, sizeof cmd, "PATH=%s:/bin; shtest-child > shtest.out", dir);
    write_file("shtest-child", "#!/bin/sh\necho child of $PPID\n");
    status = system(cmd);
    slurp(out, buffer, sizeof buffer);
    snprintf(why, sizeof why, "status %#x, file [%s]", status, buffer);
    check(status == 0 && strncmp(buffer, "child of ", 9) == 0, "sh finds a #! script on PATH", why);
  }

  unlink("shtest-script");
  unlink("shtest-plain");
  unlink("shtest-child");
  unlink("shtest.out");
  printf("shtest: %d checks, %d failed\n", checks, failed);
  return failed;
}
