/* Copyright 2026 RISC OS Developments Ltd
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

/* themewatch <runtime dir>: the person's Linux programs follow the
 * desktop's look while they run.
 *
 * A Wimp task of the person's own (one each, started by !UnixGUI's
 * launcher with their first Linux program), which hears Message_ThemeChanged
 * (&400E1, Doc.Plans.Accent 3: the Wimp's broadcast after any *WimpTheme,
 * the Theme page's Light, Dark and Auto among them) and then:
 *
 *   - runs "<runtime dir>/launch --look", which writes the person's look
 *     files for the look as it is now (the GSettings key file's gtk-theme,
 *     color-scheme and icon-theme, settings.ini, GTK 4's CSS and themes,
 *     kdeglobals).  GTK 3, GTK 4 and libadwaita programs read the key file
 *     through GLib's key-file back end, which sees it change and tells GDK
 *     and libadwaita, which change the theme in the running program;
 *   - tells each foot the person runs: SIGUSR2 for Paper light (foot's
 *     [colors-light], !Foot's etc/foot.ini), SIGUSR1 otherwise (foot's own
 *     dark colours, which is how it started in Classic and in Paper dark).
 *
 * Message_Quit (the desktop closing, the person logging off) ends it.
 * Nothing is drawn and no window is made: it is a task only to be told. */
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "riscos.h"

#define Wimp_Initialise      0x400C0
#define Wimp_Poll            0x400C7
#define Wimp_CloseDown       0x400DD
#define Wimp_ReadSysInfo     0x400F2
#define Message_Quit         0
#define Message_ThemeChanged 0x400E1
#define TASK_WORD            0x4B534154L

static const int messages[] = { Message_ThemeChanged, 0 };
static int       block[64];

/* The look now: 0 Classic, 1 Paper light, 2 Paper dark (Wimp_ReadSysInfo
 * 64, as bin/wimptheme reads it). */
static int look_now(void)
{
  long r[10];

  riscos_clear_regs(r);
  r[0] = 64;
  if ((riscos_swi(Wimp_ReadSysInfo | RISCOS_X_BIT, r) & RISCOS_FLAG_V) || r[0] == 64)
    return 0;
  if (!(r[0] & 1))
    return 0;
  return (r[0] & 2) ? 2 : 1;
}

/* Every foot of this person's: argv[0] is .../bin/foot. */
static void tell_foot(int signo)
{
  DIR           *d = opendir("/proc");
  struct dirent *e;
  uid_t          me = getuid();

  if (d == NULL)
    return;
  while ((e = readdir(d)) != NULL) {
    char        path[64], arg0[256];
    struct stat st;
    FILE       *f;
    size_t      n;
    char       *leaf;
    pid_t       pid = (pid_t)atoi(e->d_name);

    if (pid <= 0)
      continue;
    snprintf(path, sizeof path, "/proc/%d", (int)pid);
    if (stat(path, &st) == 0 && st.st_uid != me && me != 0)
      continue;
    snprintf(path, sizeof path, "/proc/%d/cmdline", (int)pid);
    if ((f = fopen(path, "r")) == NULL)
      continue;
    n = fread(arg0, 1, sizeof arg0 - 1, f);
    fclose(f);
    arg0[n] = 0;
    leaf = strrchr(arg0, '/');
    leaf = leaf != NULL ? leaf + 1 : arg0;
    if (strcmp(leaf, "foot") == 0)
      (void)kill(pid, signo);
  }
  closedir(d);
}

static void follow(const char *runtime, int tell)
{
  char  launch[512];
  pid_t pid;
  int   look = look_now();

  snprintf(launch, sizeof launch, "%s/launch", runtime);
  pid = fork();
  if (pid == 0) {
    execl("/bin/sh", "sh", launch, "--look", (char *)NULL);
    _exit(127);
  }
  if (pid > 0)
    (void)waitpid(pid, NULL, 0);
  if (tell)
    tell_foot(look == 1 ? SIGUSR2 : SIGUSR1);
}

int main(int argc, char **argv)
{
  const char *runtime = argc > 1 ? argv[1] : "/opt/unixgui";
  long        r[10];
  long        task;

  riscos_clear_regs(r);
  r[0] = 380;
  r[1] = TASK_WORD;
  r[2] = (long)"Linux look";
  r[3] = (long)messages;
  if (riscos_swi(Wimp_Initialise | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    fprintf(stderr, "themewatch: %s\n", (const char *)(r[0] + 4));
    return 1;
  }
  task = r[1];
  /* The look may have changed between the launcher's start and this:
   * the files made again, but foot not signalled, as the one that started
   * this may not have its handlers yet (a SIGUSR1 then ends it: 07/12/2026)
   * and it was started with the look of now (-o initial-color-theme). */
  follow(runtime, 0);
  for (;;) {
    riscos_clear_regs(r);
    r[0] = 1 | (1 << 4) | (1 << 5) | (1 << 8) | (1 << 9);   /* no null, pointer or key events */
    r[1] = (long)block;
    if (riscos_swi(Wimp_Poll | RISCOS_X_BIT, r) & RISCOS_FLAG_V)
      break;
    if (r[0] != 17 && r[0] != 18)
      continue;
    if (block[4] == Message_Quit)
      break;
    if (block[4] == Message_ThemeChanged)
      follow(runtime, 1);
  }
  riscos_clear_regs(r);
  r[0] = task;
  r[1] = TASK_WORD;
  (void)riscos_swi(Wimp_CloseDown | RISCOS_X_BIT, r);
  return 0;
}
