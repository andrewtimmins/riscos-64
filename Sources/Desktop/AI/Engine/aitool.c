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
/* AITool: the first tools' actions that are more than one * command
 * (Doc.Plans.AI 4.2).  Each tool's manifest names it:
 *
 *   AITool find <name> [<path>]    files whose names match (the file
 *                                  index, *Find -names), at most 20
 *   AITool read <file>             the first 8 KB of a text file
 *   AITool info [<item>]           version, processor, temperature,
 *                                  memory, discs, uptime
 *   AITool volume <0-100>          the system sound level (SoundCtrl
 *                                  category 0, as the volume keys)
 *   AITool theme <Classic|Light|Dark>
 *   AITool network                 interfaces and Wi-Fi
 *   AITool help <words>            *Help, then the PRM's index
 *   AITool start <app>             an application by name, from Apps
 *
 * Its output is the tool's result: AIRun runs it with the output going to
 * a file, as the person who asked. */

#define _GNU_SOURCE
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <strings.h>

#include "kernel.h"
#include "swis.h"

#define SoundCtrl_ExamineMixer 0x50000
#define SoundCtrl_SetMix       0x50001
#define SoundCtrl_GetMix       0x50002

static size_t capture(const char *command, char *buf, size_t size, bool *failed);
extern int filename_to_posix(const char *, char *, size_t);

/* fopen with a RISC OS name. */
static FILE *ropen(const char *name, const char *mode)
{
  char posix[600];
  FILE *f = NULL;
  if (filename_to_posix(name, posix, sizeof posix) >= 0) f = fopen(posix, mode);
  return f ? f : fopen(name, mode);
}

/* A * command, its output printed (through a file: a program run from
 * here would take this one's place, so tools are module commands). */
static int cli(const char *fmt, const char *a, const char *b)
{
  static char out[16384];
  char c[1024];
  bool failed = false;
  snprintf(c, sizeof c, fmt, a ? a : "", b ? b : "");
  size_t n = capture(c, out, sizeof out, &failed);
  fwrite(out, 1, n, stdout);
  if (n && out[n - 1] != '\n') putchar('\n');
  return failed ? 1 : 0;
}

static int do_find(int argc, char **argv)
{
  if (argc < 3) { printf("No name given\n"); return 1; }
  /* * and # are wildcards to a person; the index matches words */
  char name[200];
  size_t j = 0;
  for (const char *p = argv[2]; *p && j < sizeof name - 1; p++)
    if (*p != '*' && *p != '#') name[j++] = *p == '/' ? ' ' : *p;
  name[j] = 0;
  if (argc > 3 && argv[3][0]) {
    char words[400];
    snprintf(words, sizeof words, "%s in:%s", name, argv[3]);
    return cli("Find -names -max 20 %s", words, NULL);
  }
  return cli("Find -names -max 20 %s", name, NULL);
}

static int do_read(int argc, char **argv)
{
  static char buf[8193];
  long type = 0, len = 0, ftype = 0;
  if (argc < 3) { printf("No file given\n"); return 1; }
  if (_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUT(4) | _OUT(6), 23L, argv[2], &type, &len, &ftype) != NULL || type == 0) {
    printf("%s was not found\n", argv[2]);
    return 1;
  }
  if (type != 1) { printf("%s is a directory, not a file\n", argv[2]); return 1; }
  FILE *f = ropen(argv[2], "rb");
  if (f == NULL) {
    printf("%s could not be opened\n", argv[2]);
    return 1;
  }
  size_t n = fread(buf, 1, sizeof buf - 1, f);
  fclose(f);
  buf[n] = 0;
  size_t bad = 0;
  for (size_t i = 0; i < n; i++)
    if ((unsigned char)buf[i] < 9 || ((unsigned char)buf[i] > 13 && (unsigned char)buf[i] < 32)) bad++;
  if (n > 0 && bad * 20 > n) {
    printf("%s is not a text file (type &%03lX, %ld bytes)\n", argv[2], ftype & 0xFFF, len);
    return 0;
  }
  printf("%s (%ld bytes%s):\n%s\n", argv[2], len, len > (long)n ? ", the first 8 KB" : "", buf);
  return 0;
}

static int do_info(int argc, char **argv)
{
  const char *item = argc > 2 ? argv[2] : "all";
  bool all = strcasecmp(item, "all") == 0;
  if (all || !strcasecmp(item, "version")) {
    char v[128] = "";
    _kernel_getenv("RISCOS$Version", v, sizeof v);
    printf("RISC OS 8%s%s\n", v[0] ? " " : "", v);
    fflush(stdout);
    cli("Help OS", NULL, NULL);
  }
  if (all || !strcasecmp(item, "processor") || !strcasecmp(item, "temperature"))
    cli("CPUSpeed", NULL, NULL);
  if (all || !strcasecmp(item, "memory")) {
    long page = 0, pages = 0;
    (void)_swix(OS_ReadMemMapInfo, _OUTR(0, 1), &page, &pages);
    printf("Memory: %ld MB of RAM\n", (long)(((long long)page * pages) >> 20));
  }
  if (all || !strcasecmp(item, "discs"))
    cli("Free ADFS::HardDisc", NULL, NULL);
  if (all || !strcasecmp(item, "uptime")) {
    long cs = 0;
    (void)_swix(OS_ReadMonotonicTime, _OUT(0), &cs);
    long s = cs / 100;
    printf("On for %ld days, %ld hours, %ld minutes\n", s / 86400, (s / 3600) % 24, (s / 60) % 60);
  }
  return 0;
}

static int do_volume(int argc, char **argv)
{
  long gmin = -40 * 16, gmax = 0;
  unsigned char buf[16 * 32];
  long size = 0, count = 0;
  if (argc < 3) { printf("No level given\n"); return 1; }
  int pct = atoi(argv[2]);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  if (_swix(SoundCtrl_ExamineMixer, _INR(0, 2) | _OUTR(3, 4), 0L, buf, (long)sizeof buf, &size, &count) == NULL)
    for (long c = 0; c < count && (c + 1) * size <= (long)sizeof buf; c++) {
      short cat;
      memcpy(&cat, buf + c * size + 2, sizeof cat);
      if (cat == 0 && size >= 16) {
        int lim[3];
        memcpy(lim, buf + c * size + 4, sizeof lim);
        if (lim[1] > lim[0]) { gmin = lim[0]; gmax = lim[1]; }
        break;
      }
    }
  long g = gmin + (gmax - gmin) * pct / 100;
  if (_swix(SoundCtrl_SetMix, _INR(0, 4), 0L, 0L, 0L, pct == 0 ? 1L : 0L, g) != NULL) {
    printf("The volume could not be set\n");
    return 1;
  }
  printf("The volume is now %d%%%s\n", pct, pct == 0 ? " (muted)" : "");
  return 0;
}

static int do_theme(int argc, char **argv)
{
  if (argc < 3) { printf("No theme given\n"); return 1; }
  if (!strcasecmp(argv[2], "Classic")) return cli("WimpTheme -Classic", NULL, NULL) || printf("The desktop now has the Classic look\n") < 0;
  if (!strcasecmp(argv[2], "Dark")) return cli("WimpTheme -Modern -Dark", NULL, NULL) || printf("The desktop now has the Modern look, dark\n") < 0;
  if (!strcasecmp(argv[2], "Light") || !strcasecmp(argv[2], "Modern") || !strcasecmp(argv[2], "Paper"))
    return cli("WimpTheme -Modern -Light", NULL, NULL) || printf("The desktop now has the Modern look, light\n") < 0;
  printf("There is no theme called %s: Classic, Light or Dark\n", argv[2]);
  return 1;
}

/* A command's output, through a file in the scrap directory; LF CR line
 * ends made LF; an error's text after it. */
static size_t capture(const char *command, char *buf, size_t size, bool *failed)
{
  char scrap[200] = "", name[260], c[1200];
  size_t n = 0, j = 0;
  FILE *f;
  static unsigned seq;
  if (failed) *failed = false;
  if (_kernel_getenv("Wimp$ScrapDir", scrap, sizeof scrap) != NULL || scrap[0] == 0)
    snprintf(scrap, sizeof scrap, "%s", "<Wimp$ScrapDir>");
  snprintf(name, sizeof name, "%s.AITool%u", scrap, ++seq + (unsigned)(clock() & 0xFFF) * 16);
  snprintf(c, sizeof c, "%s { > %s }", command, name);
  int rc = _kernel_oscli(c);
  if ((f = ropen(name, "r")) != NULL) {
    n = fread(buf, 1, size - 1, f);
    fclose(f);
  }
  for (size_t i = 0; i < n; i++) if (buf[i] != '\r') buf[j++] = buf[i];
  n = j;
  buf[n] = 0;
  if (rc < 0) {
    _kernel_oserror *e = _kernel_last_oserror();
    n += (size_t)snprintf(buf + n, size - n, "%s%s\n", n ? "\n" : "", e ? e->errmess : "failed");
    if (failed) *failed = true;
  }
  (void)_swix(OS_File, _INR(0, 1), 6L, name);
  return n;
}

static int do_network(void)
{
  static char b[16384];
  char iface[32] = "";
  bool any = false;
  capture("IfConfig -a", b, sizeof b, NULL);
  for (char *l = strtok(b, "\n\r"); l; l = strtok(NULL, "\n\r")) {
    if (l[0] != ' ' && l[0] != '\t') {
      sscanf(l, "%31[^:]", iface);
      if (strstr(l, "<UP") == NULL && strstr(l, ",UP") == NULL) iface[0] = 0;
      continue;
    }
    char addr[64];
    if (iface[0] && strcmp(iface, "lo0") != 0 && sscanf(l, " inet %63s", addr) == 1) {
      printf("Interface %s (%s): IP address %s\n", iface,
             iface[0] == 'w' ? "Wi-Fi" : "wired", addr);
      any = true;
    }
  }
  if (!any) printf("Not connected: no network interface has an IP address\n");
  capture("WiFiInfo", b, sizeof b, NULL);
  for (char *l = strtok(b, "\n\r"); l; l = strtok(NULL, "\n\r"))
    if (!strncmp(l, "Network", 7) || !strncmp(l, "SSID", 4) || !strncmp(l, "Joined", 6) || !strncmp(l, "Signal", 6))
      printf("Wi-Fi %s\n", l);
  return 0;
}


static void home_dir(char *buf, size_t size)
{
  char c[300] = "";
  if (_kernel_getenv("Choices$Write", c, sizeof c) == NULL && c[0]) {
    char *dot = strrchr(c, '.');
    if (dot) *dot = 0;
    snprintf(buf, size, "%s", c);
  } else {
    snprintf(buf, size, "%s", "<Wimp$ScrapDir>");
  }
}

/* The files opened lately (the search's list, Choices:Search.Recent). */
static int read_recent(char names[][260], int most)
{
  FILE *f = ropen("Choices:Search.Recent", "r");
  int n = 0;
  char line[300];
  if (f == NULL) return 0;
  while (n < most && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (line[0]) snprintf(names[n++], 260, "%s", line);
  }
  fclose(f);
  return n;
}

static int do_recent(int argc, char **argv)
{
  static char names[20][260];
  int n = read_recent(names, 20);
  const char *want = argc > 2 ? argv[2] : "";
  bool open = argc > 1 && !strcmp(argv[1], "openrecent");
  if (n == 0) { printf("No files have been opened lately\n"); return 0; }
  for (int i = 0; i < n; i++) {
    const char *leaf = strrchr(names[i], '.');
    leaf = leaf ? leaf + 1 : names[i];
    if (want[0] && strcasestr(names[i], want) == NULL) continue;
    if (open) {
      if (cli("Filer_Run %s", names[i], NULL) == 0) printf("Opened %s\n", names[i]);
      return 0;
    }
    printf("%s (%s)\n", leaf, names[i]);
  }
  if (open) { printf("No file opened lately matches %s\n", want); return 1; }
  return 0;
}

static int do_screenshot(void)
{
  char home[300], name[400];
  time_t t = time(NULL);
  struct tm *tm = localtime(&t);
  home_dir(home, sizeof home);
  snprintf(name, sizeof name, "%s.Screenshot-%02d%02d%02d", home, tm ? tm->tm_hour : 0, tm ? tm->tm_min : 0,
           tm ? tm->tm_sec : 0);
  if (cli("ScreenShot %s", name, NULL) != 0) return 1;
  printf("The screen is saved as %s (a sprite file)\n", name);
  return 0;
}

static int do_wallpaper(int argc, char **argv)
{
  if (argc < 3) { printf("No picture given\n"); return 1; }
  if (cli("BackDrop %s", argv[2], NULL) != 0) return 1;
  printf("The desktop's background is now %s\n", argv[2]);
  return 0;
}

static int do_wifi(int argc, char **argv)
{
  const char *what = argc > 2 ? argv[2] : "status";
  if (!strcasecmp(what, "on")) { if (cli("WiFiOn", NULL, NULL)) return 1; printf("Wi-Fi is on\n"); return 0; }
  if (!strcasecmp(what, "off")) { if (cli("WiFiLeave", NULL, NULL)) return 1; printf("Wi-Fi has left its network\n"); return 0; }
  return do_network();
}

static int do_power(int argc, char **argv)
{
  const char *what = argc > 2 ? argv[2] : "";
  long flags = (1L << 3) | (!strcasecmp(what, "restart") ? (1L << 5) : (1L << 6));
  if (strcasecmp(what, "restart") && strcasecmp(what, "shutdown")) { printf("restart or shutdown?\n"); return 1; }
  printf("The computer is %s\n", !strcasecmp(what, "restart") ? "restarting" : "shutting down");
  fflush(stdout);
  (void)_swix(0x42682 /* TaskManager_Shutdown */, _IN(0), flags);
  return 0;
}

static int do_configure(int argc, char **argv)
{
  static const char *const pages[][2] = {
    { "ai", "!AISetup" }, { "network", "!InetSetup" }, { "screen", "!ScrnSetup" }, { "theme", "!ThmeSetup" },
    { "sound", "!SoundSetup" }, { "bluetooth", "!BTSetup" }, { "users", "!LockSetup" }, { "discs", "!DiscSetup" },
    { "mouse", "!MousSetup" }, { "windows", "!WindSetup" }, { "printers", "!PrntSetup" }, { "bin", "!BinSetup" },
    { "pinboard", "!PinSetup" }, { "iconbar", "!IconBarSetup" }, { "security", "!SecSetup" },
    { "sharing", "!ShareSetup" }, { "memory", "!MemSetup" }, { "processor", "!CPUSetup" }, { "boot", "!BootLoader" },
  };
  const char *want = argc > 2 ? argv[2] : "";
  for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++)
    if (!strcasecmp(want, pages[i][0])) {
      if (cli("Filer_Run BootResources:Configure.%s", pages[i][1], NULL) != 0) return 1;
      printf("Configure's %s page is open\n", want);
      return 0;
    }
  if (cli("Filer_Run BootResources:^.!Configure", NULL, NULL) == 0) { printf("Configure is open\n"); return 0; }
  return 1;
}

static int do_help(int argc, char **argv)
{
  if (argc < 3) { printf("Nothing to look for\n"); return 1; }
  const char *w = argv[2];
  while (*w == '*') w++;
  if (cli("Help %s", w, NULL) != 0) printf("*Help knows nothing about %s\n", w);
  return 0;
}

static int do_start(int argc, char **argv)
{
  char name[200];
  long type = 0;
  if (argc < 3) { printf("No application given\n"); return 1; }
  const char *a = argv[2];
  while (*a == '!') a++;
  static const char *const where[] = { "ADFS::HardDisc.$.Apps.!%s", "ADFS::HardDisc.$.Apps.Linux.!%s",
                                       "ADFS::HardDisc.$.Apps.Internet.!%s", "Resources:$.Apps.!%s",
                                       "ADFS::HardDisc.$.!%s" };
  for (size_t i = 0; i < sizeof where / sizeof where[0]; i++) {
    snprintf(name, sizeof name, where[i], a);
    if (_swix(OS_File, _INR(0, 1) | _OUT(0), 17L, name, &type) == NULL && type != 0) {
      if (cli("Filer_Run %s", name, NULL) == 0) printf("%s started\n", a);
      return 0;
    }
  }
  printf("No application called %s was found in Apps\n", a);
  return 1;
}

#ifdef AITOOL_IN_AIRUN
int aitool_main(int argc, char **argv);
int aitool_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  if (argc < 2) { printf("Syntax: AITool find|read|info|volume|theme|network|help|start ...\n"); return 1; }
  const char *c = argv[1];
  if (!strcmp(c, "find")) return do_find(argc, argv);
  if (!strcmp(c, "read")) return do_read(argc, argv);
  if (!strcmp(c, "info")) return do_info(argc, argv);
  if (!strcmp(c, "volume")) return do_volume(argc, argv);
  if (!strcmp(c, "theme")) return do_theme(argc, argv);
  if (!strcmp(c, "network")) return do_network();
  if (!strcmp(c, "help")) return do_help(argc, argv);
  if (!strcmp(c, "start")) return do_start(argc, argv);
  if (!strcmp(c, "recent") || !strcmp(c, "openrecent")) return do_recent(argc, argv);
  if (!strcmp(c, "screenshot")) return do_screenshot();
  if (!strcmp(c, "wallpaper")) return do_wallpaper(argc, argv);
  if (!strcmp(c, "wifi")) return do_wifi(argc, argv);
  if (!strcmp(c, "bluetooth")) return cli("BTInfo", NULL, NULL);
  if (!strcmp(c, "battery")) return cli("BatteryInfo", NULL, NULL);
  if (!strcmp(c, "power")) return do_power(argc, argv);
  if (!strcmp(c, "configure")) return do_configure(argc, argv);
  if (!strcmp(c, "desktop")) { extern int aidesk_main(int, char **); return aidesk_main(argc, argv); }
  printf("AITool: no tool called %s\n", c);
  return 1;
}
