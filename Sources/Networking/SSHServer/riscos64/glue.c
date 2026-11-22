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

/* glue.c: the RISC OS side of the SSH session task (Doc.Plans.SSH 2).
 *
 * The SSHServer module takes a connection and starts this program as
 *
 *     Resources:$.Resources.SSHServer.dropbear <socket handle> -i -w ...
 *
 * session.c's main attaches the Internet module's socket as descriptors 0 and 1
 * (OS_Descriptor 25, source &41200, as CLib's socket() does), puts
 * standard error out of the way, and runs dropbear's own main in inetd
 * mode with the rest of the arguments.  The rest of this file is what
 * the riscos64 patch to dropbear calls instead of the Unix calls it made:
 * log lines and authentication outcomes to the module (SSHServer_Event),
 * passwords to the Users module (Users_Authenticate), pseudo-terminals
 * from the kernel (OS_Descriptor 18), the controlling terminal as
 * TaskWindow makes it (OS_Process 9 and 10), and the person's shell
 * (Choices:TaskWindow's Shell, Doc.Plans.TaskWindow 3), with the RISC OS
 * * prompt as one of the choices. */

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "filenames.h"
#include "kernel.h"
#include "swis.h"

#include "riscos64.h"

#define SSHServer_Event     0x81E40          /* Doc.Plans.Allocations */
#define Users_Authenticate  0x81E00
#define INET_SOURCE         0x41200          /* the Internet module's descriptors */

#define EVENT_LOG       0
#define EVENT_FAILED    1
#define EVENT_SUCCEEDED 2

#define D_ATTACH     25L                     /* OS_Descriptor reasons */
#define D_PTY_CREATE 18L
#define P_SETSID      9L                     /* OS_Process reasons */
#define P_TCSETPGRP  10L

/* --- to the module --------------------------------------------------------- */

static void event(long kind, const char *text, long priority)
{
  if (_swix(SSHServer_Event, _INR(0, 2), kind, text != NULL ? text : "", priority) != NULL &&
      kind == EVENT_LOG)
    fprintf(stderr, "sshd: %s\n", text);
}

void riscos64_log(int priority, const char *text)
{
  event(EVENT_LOG, text, priority);
}

void riscos64_auth_failed(const char *name)
{
  event(EVENT_FAILED, name, 0);
}

void riscos64_auth_succeeded(const char *name)
{
  event(EVENT_SUCCEEDED, name, 0);
}

/* The Users module's check (Doc.Plans.Users2 3.6); it waits 2 seconds
 * before saying a password is wrong. */
int riscos64_authenticate(const char *name, const char *password)
{
  return _swix(Users_Authenticate, _INR(0, 1), name, password) == NULL;
}

int riscos64_shell_allowed(const char *shell)
{
  const char *base = strrchr(shell, '/');

  base = base != NULL ? base + 1 : shell;
  return strcmp(base, "nologin") != 0 && strcmp(base, "false") != 0;
}

/* --- terminals --------------------------------------------------------------- */

int riscos64_pty_allocate(int *ptyfd, int *ttyfd, char *namebuf, int namebuflen)
{
  unsigned int pair[2] = { 0, 0 };
  long         which = 0;

  if (_swix(OS_Descriptor, _INR(0, 2) | _OUT(0), D_PTY_CREATE, pair, 0L, &which) != NULL)
    return 0;
  *ptyfd = (int)pair[0];
  *ttyfd = (int)pair[1];
  /* /dev/pts/<n> is the kernel's terminal n (Kernel c.osdescriptor,
   * OS_Descriptor 30, PtyNumber): SSH_TTY and tty(1) agree. */
  snprintf(namebuf, (size_t)namebuflen, "/dev/pts/%ld", which);
  return 1;
}

void riscos64_pty_release(const char *tty_name)
{
  (void)tty_name;                        /* the kernel's goes with its last descriptor */
}

/* A session and group of its own, the foreground of its terminal: what
 * makes Ctrl-C reach the shell's group and nothing else, as TaskWindow's
 * start_command does it (Desktop.TaskWindow c.taskwin). */
void riscos64_pty_make_controlling_tty(int *ttyfd, const char *tty_name)
{
  long group = 0, was = 0;

  (void)tty_name;
  (void)_swix(OS_Process, _IN(0) | _OUT(0), P_SETSID, &group);
  /* OS_Process 10 sets the foreground of the terminal the caller is on,
   * which the kernel finds from its standard descriptors (Kernel
   * c.terminal, terminal_of): so the terminal goes on them first, as
   * ptycommand does straight after this anyway.  R1 1 is "set". */
  (void)dup2(*ttyfd, STDIN_FILENO);
  (void)dup2(*ttyfd, STDOUT_FILENO);
  (void)_swix(OS_Process, _INR(0, 2) | _OUT(0), P_TCSETPGRP, 1L, group, &was);
}

/* --- the shell (Doc.Plans.SSH 7) ---------------------------------------- */

enum { SHELL_NONE, SHELL_RISCOS, SHELL_SH, SHELL_BASH, SHELL_OTHER };

/* The Shell and Command lines of a Choices:TaskWindow file
 * (Doc.Plans.TaskWindow 3); false if the file is not there. */
static int read_choice(const char *posix, int *shell, char *command, size_t size)
{
  FILE *f = fopen(posix, "r");
  char  line[512];

  if (f == NULL)
    return 0;
  while (fgets(line, sizeof line, f) != NULL) {
    char *v = strchr(line, ':'), *e;

    if (v == NULL)
      continue;
    *v++ = 0;
    while (*v == ' ' || *v == '\t')
      v++;
    for (e = v + strlen(v); e > v && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' '); )
      *--e = 0;
    if (strcasecmp(line, "Shell") == 0) {
      *shell = strcasecmp(v, "riscos") == 0 ? SHELL_RISCOS
             : strcasecmp(v, "sh") == 0     ? SHELL_SH
             : strcasecmp(v, "bash") == 0   ? SHELL_BASH
             : strcasecmp(v, "other") == 0  ? SHELL_OTHER : *shell;
    } else if (strcasecmp(line, "Command") == 0) {
      snprintf(command, size, "%s", v);
    }
  }
  fclose(f);
  return 1;
}

/* The person's own Choices first (<home>.Choices, Doc.Plans.Users2 5.2),
 * then the machine's (<Boot$ChoicesRW>), as Choices: would find it for
 * them at the console. */
static int chosen_shell(char *command, size_t size)
{
  int         shell = SHELL_NONE;
  const char *home = getenv("HOME");
  char        name[1024], riscos[1024];
  long        len = 0;

  command[0] = 0;
  if (home != NULL) {
    snprintf(name, sizeof name, "%s/Choices/TaskWindow", home);
    if (read_choice(name, &shell, command, size))
      return shell;
  }
  if (_swix(OS_ReadVarVal, _INR(0, 4) | _OUT(2), "Boot$ChoicesRW", riscos,
            (long)sizeof riscos - 16, 0L, 3L, &len) == NULL && len > 0) {
    riscos[len] = 0;
    strcat(riscos, ".TaskWindow");
    if (filename_to_posix(riscos, name, sizeof name) == 0)
      (void)read_choice(name, &shell, command, size);
  }
  return shell;
}

static void close_from(unsigned int first, unsigned int maxfd)
{
  for (unsigned int i = first; i <= maxfd; i++)
    (void)close((int)i);
}

static void ignore(int sig)
{
  (void)sig;
}

/* One command through OS_CLI, as the * prompt runs it. */
static int star(const char *line)
{
  _kernel_oserror *e = _swix(OS_CLI, _IN(0), line);

  if (e != NULL) {
    fflush(stdout);
    fprintf(stderr, "%s\n", e->errmess);
    return 1;
  }
  return 0;
}

/* The RISC OS * prompt, on the session's terminal: each line through
 * OS_CLI, as TaskWindow's riscos shell and the kernel's prompt do.  The
 * terminal's own line editing (the Terminal module) gives the line; end
 * of file (Ctrl-D) or *Logoff ends it.  The current directory is
 * FileSwitch's, the machine's (one CSD, as 5.30 has it): the session
 * does not move it. */
static void star_prompt(void)
{
  char line[1024];

  /* Escape (Ctrl-C) ends the command, not the prompt. */
  (void)signal(SIGINT, ignore);
  for (;;) {
    char *nl;

    fputs("*", stdout);
    fflush(stdout);
    if (fgets(line, sizeof line, stdin) == NULL) {
      if (ferror(stdin) && errno == EINTR) {
        clearerr(stdin);
        fputs("\n", stdout);
        continue;
      }
      break;
    }
    if ((nl = strchr(line, '\n')) != NULL)
      *nl = 0;
    /* *Logoff ends the innermost identity (the Users module's meaning,
     * Doc.Plans.Users2 3.5): here that is this session, never the
     * console's person. */
    {
      const char *w = line;

      while (*w == ' ' || *w == '*')
        w++;
      if (strncasecmp(w, "logoff", 6) == 0 && (w[6] == 0 || w[6] == ' '))
        break;
    }
    if (line[0] != 0)
      (void)star(line);
    fflush(stdout);
  }
  fputs("\n", stdout);
  fflush(stdout);
  _exit(0);
}

void riscos64_choose_shell(const char **cmd, char **usershell, unsigned int maxfd)
{
  static char command[512];
  int         shell;

  if (*cmd != NULL) {
    /* ssh host '*Cat': a RISC OS command, by OS_CLI. */
    if ((*cmd)[0] == '*') {
      close_from(3, maxfd);
      (void)signal(SIGPIPE, SIG_DFL);
      _exit(star(*cmd + 1));
    }
    /* Anything else by sh -c, whatever the interactive shell. */
    *usershell = "/bin/sh";
    return;
  }
  shell = chosen_shell(command, sizeof command);
  switch (shell) {
  case SHELL_RISCOS:
    close_from(3, maxfd);
    (void)signal(SIGPIPE, SIG_DFL);
    star_prompt();
    break;
  case SHELL_SH:
    *usershell = "/bin/sh";
    break;
  case SHELL_BASH:
    *usershell = access("/bin/bash", X_OK) == 0 ? "/bin/bash" : "/bin/sh";
    break;
  case SHELL_OTHER:
    if (command[0] == 0)
      break;
    if (command[0] != '/') {
      close_from(3, maxfd);
      (void)signal(SIGPIPE, SIG_DFL);
      _exit(star(command));
    }
    *cmd = command;
    *usershell = "/bin/sh";
    break;
  default:                               /* no choices: the account's own shell */
    break;
  }
}
