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
/* aidesk.c: Oak's desktop tools (Doc.Plans.AI 12), AITool desktop ...
 *
 *   AITool desktop windows                   the open windows: task, title,
 *                                            which has the caret
 *   AITool desktop find <window> <text>      the icons, buttons and menu
 *                                            items in it whose text says so
 *   AITool desktop click <window> <control>  opens the window's program if
 *                                            no window of it is open, then
 *                                            clicks the icon whose text is
 *                                            <control> (or "#<n>": icon n)
 *   AITool desktop menu <window> <path>      opens the window's menu (or the
 *                                            icon bar menu of the program
 *                                            called that) and chooses the
 *                                            items, "Display > Mode"
 *   AITool desktop type <text>               types it where the caret is
 *   AITool desktop key <key>                 presses Return, Ctrl+S ...
 *
 * At the Wimp's level, never blind coordinates: windows, icons and menu
 * items are found by what they say (Wimp_Extend 73, Desktop.Wimp
 * c.assist), and the pointer is moved to the one found and clicked, as a
 * person would (Programmer.RemoteDebug c.keypress, the same input the USB
 * keyboard and mouse give).
 *
 * The safety rules (Andy, 17/12/2026, not negotiable):
 *   - off unless the person has turned it on for themselves: their own
 *     Choices:AI.Desktop, "control on" (Configure, AI); checked here as
 *     well as by the AI module, which does not offer these tools to
 *     anyone else;
 *   - the AI module asks before every action ("Oak wants to ...");
 *   - while it acts a banner says "Oak is controlling the desktop: press
 *     Escape to stop", and Escape stops it at once, between and during
 *     every step;
 *   - never types into a password field (validation string D) or into a
 *     window it cannot see the caret of;
 *   - never touches a program on the person's exclude list ("exclude
 *     <name>" lines in the same file);
 *   - every step is logged: the kernel's log and the person's own
 *     Choices:AI.DesktopLog. */

#define _GNU_SOURCE
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "kernel.h"
#include "swis.h"
#include "keypress.h"

#define WIMP_EXTEND_ASSIST 73
#define REC_WIN   112
#define REC_ICON  160
#define REC_MENU  112
#define MAX_WINS  128
#define MAX_ICONS 400
#define MAX_MENU  256

#define IF_TEXT     0x01u
#define IF_SHADED   (1u << 22)
#define IF_DELETED  (1u << 23)

int aidesk_main(int argc, char **argv);
extern int filename_to_posix(const char *, char *, size_t);

/* --- the person's settings and the log ------------------------------------ */

static bool control_on;
static char excluded[1024] = " ";

static FILE *choices_open(const char *leaf, const char *mode)
{
  char dir[256], name[300], posix[400];
  FILE *f = NULL;
  if (_kernel_getenv("Choices$Write", dir, sizeof dir) != NULL || dir[0] == 0)
    return NULL;
  snprintf(name, sizeof name, "%s.AI.%s", dir, leaf);
  if (filename_to_posix(name, posix, sizeof posix) >= 0)
    f = fopen(posix, mode);
  return f ? f : fopen(name, mode);
}

static void read_settings(void)
{
  char line[256];
  FILE *f = choices_open("Desktop", "r");
  if (f == NULL)
    return;
  while (fgets(line, sizeof line, f)) {
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
    if (strcmp(line, "control on") == 0) control_on = true;
    else if (strncmp(line, "exclude ", 8) == 0) {
      const char *a = line + 8;
      size_t l = strlen(excluded);
      while (*a == '!') a++;
      snprintf(excluded + l, sizeof excluded - l, "%s ", a);
    }
  }
  fclose(f);
}

static void logf_(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logf_(const char *fmt, ...)
{
  char line[400], klog[440];
  va_list ap;
  long s = 1;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  snprintf(klog, sizeof klog, "AIDesk: %s", line);
  (void)_swix(OS_ReadSysInfo, _INR(0, 1) | _OUT(0), 87L, klog, &s);
  FILE *f = choices_open("DesktopLog", "a");
  if (f) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char when[32] = "";
    if (tm) strftime(when, sizeof when, "%d/%m/%Y %H:%M:%S", tm);
    fprintf(f, "%s %s\n", when, line);
    fclose(f);
  }
}

/* What the tool says, kept and written out at the end (aidesk_main):
 * while this program is a Wimp task its standard output was found empty
 * by AIRun (Pinebook, 17/12/2026), so the words go to the file AIRun
 * names in AIRun$Out, or to standard output when there is none. */
static char   said[4096];
static size_t said_len;

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
  va_list ap;
  int n;
  va_start(ap, fmt);
  n = vsnprintf(said + said_len, sizeof said - said_len, fmt, ap);
  va_end(ap);
  if (n > 0) said_len = said_len + (size_t)n < sizeof said ? said_len + (size_t)n : sizeof said - 1;
}

static void said_out(void)
{
  char out[256], posix[400];
  FILE *f = NULL;
  if ((_kernel_getenv("AIRun$Out", out, sizeof out) == NULL && out[0]) ||
      (_kernel_getenv("AIDesk$Out", out, sizeof out) == NULL && out[0])) {
    if (filename_to_posix(out, posix, sizeof posix) >= 0) f = fopen(posix, "w");
    if (f == NULL) f = fopen(out, "w");
  }
  if (f) { fwrite(said, 1, said_len, f); fclose(f); }
  else { fwrite(said, 1, said_len, stdout); fflush(stdout); }
}

/* --- what the Wimp says ------------------------------------------------------ */

typedef struct {
  int32_t handle, task, flags, parent, x0, y0, x1, y1;
  char    title[80];
  char    taskname[40];
} win_t;

typedef struct {
  int32_t  icon;
  uint32_t flags;
  int32_t  x0, y0, x1, y1, task, inside;
  char     text[88];
  char     valid[40];
} icon_t;

typedef struct {
  int32_t level, item;
  uint32_t mflags, iflags;
  int32_t x0, y0, x1, y1;
  char    text[64];
  uint8_t extra;
} item_t;

static long  btask;                      /* this program as a Wimp task (the banner's) */
static void  task_start(void);
static bool  wait_watching(unsigned cs);

static win_t  wins[MAX_WINS];
static int    nwins;
static icon_t icons[MAX_ICONS];
static int    nicons;
static item_t items[MAX_MENU];
static int    nitems;

/* A task's name: this TaskManager copies it into R1, R2 (Desktop.Switcher
 * c.module), not 5.30's pointer. */
static void task_name(int32_t task, char *out, size_t size)
{
  out[0] = 0;
  if (task == 0 || _swix(TaskManager_TaskNameFromHandle, _INR(0, 2), (long)task, out, (long)size) != NULL)
    out[0] = 0;
}

/* Without Wimp_Extend 73 (a ROM from before it): the window switcher's
 * list (Wimp_Extend 68: titled top-level windows, front first, and their
 * titles) and each one's state. */
static bool read_windows_68(void)
{
  static int32_t list[MAX_WINS * 3];
  int32_t caret[6];
  long n = 0;
  if (_swix(Wimp_Extend, _INR(0, 3) | _OUT(0), 68L, 1L, list, (long)MAX_WINS, &n) != NULL)
    return false;
  (void)_swix(Wimp_GetCaretPosition, _IN(1), caret);
  nwins = 0;
  for (long i = 0; i < n && i < MAX_WINS; i++) {
    win_t *w = &wins[nwins];
    int32_t st[9];
    memset(w, 0, sizeof *w);
    w->handle = list[i * 3];
    w->task = list[i * 3 + 1];
    st[0] = w->handle;
    if (_swix(Wimp_GetWindowState, _IN(1), st) != NULL) continue;
    w->x0 = st[1]; w->y0 = st[2]; w->x1 = st[3]; w->y1 = st[4];
    w->flags = 2 | (caret[0] == w->handle ? 1 : 0);
    w->parent = -1;
    (void)_swix(Wimp_Extend, _INR(0, 4), 68L, 2L, (long)w->handle, w->title, (long)sizeof w->title);
    task_name(w->task, w->taskname, sizeof w->taskname);
    nwins++;
  }
  return true;
}

static bool read_windows(void)
{
  static uint8_t buf[MAX_WINS * REC_WIN];
  long n = 0;
  if (_swix(Wimp_Extend, _INR(0, 3) | _OUT(0), (long)WIMP_EXTEND_ASSIST, 0L, buf, (long)sizeof buf, &n) != NULL)
    return read_windows_68();
  nwins = n > MAX_WINS ? MAX_WINS : (int)n;
  for (int i = 0; i < nwins; i++) {
    memcpy(&wins[i], buf + i * REC_WIN, 32);
    memcpy(wins[i].title, buf + i * REC_WIN + 32, 80);
    wins[i].title[79] = 0;
    task_name(wins[i].task, wins[i].taskname, sizeof wins[i].taskname);
  }
  return true;
}

/* Without Wimp_Extend 73: Wimp_GetWindowInfo's icons, an indirected
 * icon's text and validation fetched from its task with
 * Wimp_TransferBlock (this program a task for the time it runs). */
static void fetch(int32_t from_task, uint32_t at, uint32_t room, char *to, size_t size)
{
  to[0] = 0;
  if (at == 0 || at == 0xFFFFFFFFu || from_task == 0 || btask == 0) return;
  if (room == 0 || room > size - 1) room = (uint32_t)size - 1;
  if (_swix(Wimp_TransferBlock, _INR(0, 4), (long)from_task, (long)at, btask, to, (long)room) != NULL) {
    /* a buffer near the end of its page: what is left of the page */
    uint32_t left = 4096 - (at & 4095);
    if (left >= room || _swix(Wimp_TransferBlock, _INR(0, 4), (long)from_task, (long)at, btask, to, (long)left) != NULL) {
      to[0] = 0;
      return;
    }
    room = left;
  }
  to[room] = 0;
  for (uint32_t i = 0; i < room; i++) if ((unsigned char)to[i] < ' ') { to[i] = 0; break; }
}

static bool read_icons_info(int32_t window)
{
  static int32_t blk[(92 + MAX_ICONS * 32) / 4 + 8];
  int32_t st[9], owner = 0;
  if (window == -2) return false;                /* the icon bar's need Wimp_Extend 73 */
  task_start();
  st[0] = window;
  if (_swix(Wimp_GetWindowState, _IN(1), st) != NULL) return false;
  blk[0] = window;
  if (_swix(Wimp_GetWindowInfo, _IN(1), blk) != NULL) return false;
  for (int i = 0; i < nwins; i++) if (wins[i].handle == window) owner = wins[i].task;
  if (owner == 0) {
    long task = 0;
    int32_t ptr[5];
    (void)ptr;
    (void)_swix(Wimp_Extend, _INR(0, 4), 68L, 2L, (long)window, NULL, 0L);
    (void)task;
  }
  uint32_t count = (uint32_t)blk[1 + 84 / 4];
  int ox = st[1] - st[5], oy = st[4] - st[6];
  nicons = 0;
  for (uint32_t i = 0; i < count && nicons < MAX_ICONS; i++) {
    const int32_t *ic = blk + 92 / 4 + i * 8;
    icon_t *o = &icons[nicons];
    uint32_t fl = (uint32_t)ic[4];
    if (fl & IF_DELETED) continue;
    memset(o, 0, sizeof *o);
    o->icon = (int32_t)i;
    o->flags = fl;
    o->x0 = ox + ic[0]; o->y0 = oy + ic[1]; o->x1 = ox + ic[2]; o->y1 = oy + ic[3];
    o->task = owner;
    o->inside = o->x0 >= st[1] && o->x1 <= st[3] && o->y0 >= st[2] && o->y1 <= st[4];
    if (fl & IF_TEXT) {
      if (fl & 0x100u) {
        fetch(owner, (uint32_t)ic[5], (uint32_t)ic[7], o->text, sizeof o->text);
        fetch(owner, (uint32_t)ic[6], 39, o->valid, sizeof o->valid);
      } else {
        memcpy(o->text, &ic[5], 12);
        o->text[12] = 0;
        for (int k = 0; k < 12; k++) if ((unsigned char)o->text[k] < ' ') { o->text[k] = 0; break; }
      }
    }
    nicons++;
  }
  return true;
}

static bool read_icons(int32_t window)
{
  static uint8_t buf[MAX_ICONS * REC_ICON];
  long n = 0;
  nicons = 0;
  if (_swix(Wimp_Extend, _INR(0, 4) | _OUT(0), (long)WIMP_EXTEND_ASSIST, 1L, (long)window, buf, (long)sizeof buf, &n) != NULL)
    return read_icons_info(window);
  nicons = n > MAX_ICONS ? MAX_ICONS : (int)n;
  for (int i = 0; i < nicons; i++) {
    memcpy(&icons[i], buf + i * REC_ICON, 32);
    memcpy(icons[i].text, buf + i * REC_ICON + 32, 88);
    memcpy(icons[i].valid, buf + i * REC_ICON + 120, 40);
    icons[i].text[87] = 0;
    icons[i].valid[39] = 0;
  }
  return true;
}

static int read_menu(void)
{
  static uint8_t buf[MAX_MENU * REC_MENU];
  long n = 0, owner = 0;
  nitems = 0;
  if (_swix(Wimp_Extend, _INR(0, 3) | _OUTR(0, 1), (long)WIMP_EXTEND_ASSIST, 2L, buf, (long)sizeof buf, &n, &owner) != NULL)
    return -1;
  nitems = n > MAX_MENU ? MAX_MENU : (int)n;
  for (int i = 0; i < nitems; i++) {
    memcpy(&items[i], buf + i * REC_MENU, 32);
    memcpy(items[i].text, buf + i * REC_MENU + 32, 64);
    items[i].text[63] = 0;
    items[i].extra = buf[i * REC_MENU + 96];
  }
  return (int)owner;
}

/* --- matching words ---------------------------------------------------------- */

/* How well text matches want: 3 the same (case and spaces aside), 2 it
 * starts with it, 1 contains it, 0 not at all. */
static int match(const char *text, const char *want)
{
  char a[128], b[128];
  size_t i, j;
  for (i = j = 0; text[i] && j < sizeof a - 1; i++)
    if (!isspace((unsigned char)text[i]) && text[i] != '.' && text[i] != ':') a[j++] = (char)tolower((unsigned char)text[i]);
  a[j] = 0;
  for (i = j = 0; want[i] && j < sizeof b - 1; i++)
    if (!isspace((unsigned char)want[i]) && want[i] != '.' && want[i] != ':') b[j++] = (char)tolower((unsigned char)want[i]);
  b[j] = 0;
  while (b[0] == '!') memmove(b, b + 1, strlen(b));
  while (a[0] == '!') memmove(a, a + 1, strlen(a));
  if (b[0] == 0 || a[0] == 0) return 0;
  if (strcmp(a, b) == 0) return 3;
  if (strncmp(a, b, strlen(b)) == 0) return 2;
  if (strstr(a, b) != NULL) return 1;
  return 0;
}

static bool is_excluded(const char *taskname, const char *title)
{
  char word[80];
  const char *p = excluded;
  while (*p) {
    size_t n = 0;
    while (*p == ' ') p++;
    while (p[n] && p[n] != ' ' && n < sizeof word - 1) { word[n] = p[n]; n++; }
    word[n] = 0;
    p += n;
    if (word[0] && ((taskname && match(taskname, word) == 3) || (title && match(title, word) >= 2)))
      return true;
  }
  return false;
}

/* The window best matching want, by title or its program's name; the
 * frontmost of equals.  -1 none. */
static int find_window(const char *want)
{
  int best = -1, score = 0;
  for (int i = 0; i < nwins; i++) {
    /* a window with no title bar and no caret is furniture (a program's
     * hot key window, off the screen), never what a person means */
    if ((wins[i].flags & 3) == 0) continue;
    int s = match(wins[i].title, want) * 2, t = match(wins[i].taskname, want) * 2 - 1;
    if (t > s) s = t;
    if ((wins[i].flags & 4) != 0) s -= 1;          /* a pane: its parent first */
    if (s > score) { score = s; best = i; }
  }
  return best;
}

/* The validation string asks for a password field (D: "display this
 * character instead"), PRM 3-102. */
static bool password_field(const char *valid)
{
  const char *p = valid;
  while (*p) {
    if (*p == 'D' || *p == 'd') return true;
    while (*p && *p != ';') { if (*p == '\\' && p[1]) p++; p++; }
    if (*p == ';') p++;
  }
  return false;
}

/* --- the banner and Escape ------------------------------------------------------ */

static long  bwin = -1;
static int   bx0, by0, bx1, by1;
static bool  stopped;
static char  banner_text[] = "Oak is controlling the desktop: press Escape to stop";

static void screen_size(int *w, int *h)
{
  long xe = 0, ye = 0, xs = 1, ys = 1;
  (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 11L, &xe);
  (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 12L, &ye);
  (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 4L, &xs);
  (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 5L, &ys);
  *w = (int)((xe + 1) << xs);
  *h = (int)((ye + 1) << ys);
}

static void banner_open(bool bottom)
{
  int w, h;
  if (bwin < 0) return;
  screen_size(&w, &h);
  bx0 = w / 2 - 560; bx1 = w / 2 + 560;
  if (bottom) { by0 = 140; by1 = 220; } else { by1 = h - 16; by0 = by1 - 80; }
  int32_t b[8] = { (int32_t)bwin, bx0, by0, bx1, by1, 0, 0, -1 };
  (void)_swix(Wimp_OpenWindow, _IN(1), b);
}

static void task_start(void)
{
  static const int32_t none[] = { 0 };
  long ver = 0;
  if (btask) return;
  if (_swix(Wimp_Initialise, _INR(0, 3) | _OUTR(0, 1), 380L, 0x4B534154L, "Oak", none, &ver, &btask) != NULL) {
    btask = 0;
    logf_("not a task: Wimp_Initialise refused");
  }
}

static void banner_start(void)
{
  struct {
    int32_t  vx0, vy0, vx1, vy1, sx, sy, behind;
    uint32_t flags;
    uint8_t  tfg, tbg, wfg, wbg, so, si, tf, ex;
    int32_t  wx0, wy0, wx1, wy1;
    uint32_t tflags, btype, area;
    uint16_t minw, minh;
    uint32_t tdata[3];
    uint32_t nicons;
    int32_t  ix0, iy0, ix1, iy1;
    uint32_t iflags;
    uint32_t idata[3];
  } d;
  long h = 0;
  task_start();
  if (btask == 0 || bwin >= 0) return;
  memset(&d, 0, sizeof d);
  d.vx0 = 0; d.vy0 = 0; d.vx1 = 1120; d.vy1 = 80;
  d.behind = -1;
  d.flags = (1u << 4) | (1u << 31) | (1u << 13);  /* auto-redraw, new format, kept on the screen */
  d.tfg = 0xFF; d.tbg = 2; d.wfg = 7; d.wbg = 11;   /* Wimp colour 11: red, as a warning */
  d.so = 3; d.si = 1; d.tf = 12;
  d.wx0 = 0; d.wy0 = -80; d.wx1 = 1120; d.wy1 = 0;
  d.area = 1;
  d.nicons = 1;
  d.ix0 = 0; d.iy0 = -80; d.ix1 = 1120; d.iy1 = 0;
  /* text, centred both ways, filled, indirected; white on red */
  d.iflags = 0x01u | 0x08u | 0x10u | 0x20u | 0x100u | (0u << 12) | (0u << 24) | (11u << 28);
  d.idata[0] = (uint32_t)(uintptr_t)banner_text;
  d.idata[1] = 0xFFFFFFFFu;
  d.idata[2] = sizeof banner_text;
  if (_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), &d, &h) != NULL) {
    logf_("no banner: Wimp_CreateWindow refused");
    return;
  }
  bwin = h;
  logf_("banner up");
  banner_open(false);
  (void)wait_watching(4);
}

static void banner_end(void)
{
  if (bwin >= 0) {
    int32_t b = (int32_t)bwin;
    (void)_swix(Wimp_DeleteWindow, _IN(1), &b);
    bwin = -1;
  }
  if (btask) (void)_swix(Wimp_CloseDown, _INR(0, 1), btask, 0x4B534154L);
  btask = 0;
}

/* Waits cs centiseconds, the banner kept in front and polled, Escape
 * watched the whole time.  False if the person pressed Escape. */
static bool wait_watching(unsigned cs)
{
  long start = 0, now = 0;
  (void)_swix(OS_ReadMonotonicTime, _OUT(0), &start);
  do {
    if (keypress_escape_down()) {
      if (!stopped) logf_("Escape pressed: stopped");
      stopped = true;
      return false;
    }
    if (btask) {
      int32_t b[64];
      long reason = 0;
      (void)_swix(OS_ReadMonotonicTime, _OUT(0), &now);
      if (_swix(Wimp_PollIdle, _INR(0, 2) | _OUT(0), 0x30L, b, now + 2, &reason) == NULL) {
        if (reason == 1) {
          long more = 0;
          (void)_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more);
          while (more) (void)_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more);
        }
        if (reason == 2 && b[0] == bwin) (void)_swix(Wimp_OpenWindow, _IN(1), b);
        if ((reason == 17 || reason == 18) && b[4] == 0) { stopped = true; return false; }
        if (reason == 8) (void)_swix(Wimp_ProcessKey, _IN(0), (long)b[6]);
      }
    } else {
      (void)_swix(OS_Clock, _INR(0, 3), 3L, 1L, 0L, 2L * 10000000L);
    }
    (void)_swix(OS_ReadMonotonicTime, _OUT(0), &now);
  } while (now - start < (long)cs);
  return true;
}

/* The banner to the front again, out of the way of a point about to be
 * clicked. */
static void banner_clear_of(int x, int y)
{
  if (bwin < 0) return;
  bool over = x >= bx0 - 16 && x <= bx1 + 16 && y >= by0 - 16 && y <= by1 + 16;
  banner_open(over ? by0 > 400 : by0 < 400);
}

/* --- acting ------------------------------------------------------------------------ */

static bool point_and_click(int x, int y, int button, const char *what)
{
  banner_clear_of(x, y);
  logf_("pointer to %d,%d and %s: %s", x, y, button == 1 ? "Menu" : "Select", what);
  if (keypress_pointer_to(x, y) != NULL) return false;
  if (!wait_watching(15)) return false;
  if (keypress_click(button, 1) != NULL) return false;
  return wait_watching(25);
}

static bool refuse_window(const win_t *w)
{
  if (is_excluded(w->taskname, w->title)) {
    say("%s is on your list of programs Oak may not control (Configure, AI).\n", w->taskname[0] ? w->taskname : w->title);
    logf_("refused: %s (%s) is excluded", w->title, w->taskname);
    return true;
  }
  return false;
}

/* Opens the program called want if no window matches it: Configure, or an
 * application in Apps; waits for its window. */
static int window_or_start(const char *want)
{
  int i;
  read_windows();
  if ((i = find_window(want)) >= 0) return i;
  if (is_excluded(want, want)) { say("%s is on your list of programs Oak may not control.\n", want); return -2; }
  {
    char name[256] = "";
    long type = 0;
    const char *a = want;
    while (*a == '!') a++;
    if (strcasecmp(a, "Configure") == 0) {
      /* Configure$Dir is set by its !Boot; the Resources copy otherwise */
      char dir[200];
      if (_kernel_getenv("Configure$Dir", dir, sizeof dir) == NULL && dir[0])
        snprintf(name, sizeof name, "%s", dir);
      else
        snprintf(name, sizeof name, "%s", "BootResources:!Configure");
    } else {
      static const char *const where[] = { "ADFS::HardDisc.$.Apps.!%s", "Resources:$.Apps.!%s", "ADFS::HardDisc.$.!%s" };
      for (size_t k = 0; k < sizeof where / sizeof where[0] && !name[0]; k++) {
        char t[256];
        snprintf(t, sizeof t, where[k], a);
        if (_swix(OS_File, _INR(0, 1) | _OUT(0), 17L, t, &type) == NULL && type != 0) snprintf(name, sizeof name, "%s", t);
      }
    }
    if (!name[0]) { say("No window called %s is open, and no program of that name was found.\n", want); return -1; }
    {
      char cmd[300];
      snprintf(cmd, sizeof cmd, "Filer_Run %s", name);
      logf_("starting %s", name);
      if (_kernel_oscli(cmd) < 0) { say("%s could not be started.\n", a); return -1; }
    }
  }
  for (int t = 0; t < 40; t++) {                 /* up to 12 seconds */
    if (!wait_watching(30)) return -1;
    read_windows();
    if ((i = find_window(want)) >= 0) {
      if (!wait_watching(50)) return -1;          /* its icons filled in */
      read_windows();
      return find_window(want);
    }
  }
  say("%s was started but no window of it appeared.\n", want);
  return -1;
}

/* The icon best matching want in window w: clickable, unshaded, visible
 * ones first. */
static int find_icon(const char *want)
{
  int best = -1, score = 0;
  if (want[0] == '#') {
    int n = atoi(want + 1);
    for (int i = 0; i < nicons; i++) if (icons[i].icon == n) return i;
    return -1;
  }
  for (int i = 0; i < nicons; i++) {
    int s = match(icons[i].text, want) * 4;
    if (s == 0) continue;
    if (((icons[i].flags >> 12) & 15) != 0) s += 2;    /* reacts to the mouse */
    if (icons[i].flags & IF_SHADED) s -= 3;
    if (icons[i].inside) s += 1;
    if (s > score) { score = s; best = i; }
  }
  return best;
}

static int do_windows(void)
{
  if (!read_windows()) { say("This desktop cannot list its windows (Wimp_Extend 73).\n"); return 1; }
  int shown = 0;
  for (int i = 0; i < nwins; i++) {
    if ((wins[i].flags & 2) == 0 && (wins[i].flags & 1) == 0) continue;    /* no title bar, no caret: furniture */
    if (is_excluded(wins[i].taskname, wins[i].title)) continue;
    say("%s%s%s%s%s\n", wins[i].title[0] ? wins[i].title : "(no title)",
           wins[i].taskname[0] ? " (" : "", wins[i].taskname, wins[i].taskname[0] ? ")" : "",
           (wins[i].flags & 1) ? ", has the caret" : shown == 0 ? ", at the front" : "");
    shown++;
  }
  if (shown == 0) say("No windows are open.\n");
  logf_("listed %d windows", shown);
  return 0;
}

static int do_find(const char *window, const char *text)
{
  int w;
  read_windows();
  if ((w = find_window(window)) < 0) { say("No window called %s is open.\n", window); return 1; }
  if (refuse_window(&wins[w])) return 1;
  read_icons(wins[w].handle);
  int found = 0;
  for (int i = 0; i < nicons; i++)
    if (icons[i].text[0] && (text[0] == 0 || match(icons[i].text, text))) {
      say("\"%s\"%s%s\n", icons[i].text, (icons[i].flags & IF_SHADED) ? " (greyed out)" : "",
             password_field(icons[i].valid) ? " (a password field)" : "");
      if (++found >= 40) break;
    }
  if (found == 0) say("Nothing in %s says %s.\n", wins[w].title, text);
  logf_("looked in %s for \"%s\": %d found", wins[w].title, text, found);
  return 0;
}

static int do_click(const char *window, const char *control)
{
  int w, i;
  banner_start();
  if ((w = window_or_start(window)) < 0) return 1;
  if (refuse_window(&wins[w])) return 1;
  read_icons(wins[w].handle);
  if ((i = find_icon(control)) < 0) {
    /* a pane of it, a toolbar or a page, may have it */
    for (int k = 0; k < nwins && i < 0; k++)
      if (wins[k].parent == wins[w].handle) { read_icons(wins[k].handle); if ((i = find_icon(control)) >= 0) w = k; }
  }
  if (i < 0) { say("There is nothing called %s in %s.\n", control, wins[w].title); return 1; }
  if (icons[i].flags & IF_SHADED) { say("%s is greyed out in %s, so it cannot be clicked.\n", icons[i].text, wins[w].title); return 1; }
  if (!icons[i].inside) { say("%s is in %s but scrolled out of view.\n", icons[i].text, wins[w].title); return 1; }
  if (!point_and_click((icons[i].x0 + icons[i].x1) / 2, (icons[i].y0 + icons[i].y1) / 2, 0, icons[i].text)) {
    say("%s\n", stopped ? "Stopped: you pressed Escape." : "The click could not be made.");
    return 1;
  }
  say("Clicked %s in %s.\n", icons[i].text[0] ? icons[i].text : control, wins[w].title);
  return 0;
}

/* The menu's deepest level, and the item in it matching want. */
static int menu_item(int level, const char *want)
{
  int best = -1, score = 0;
  for (int i = 0; i < nitems; i++) {
    if (items[i].level != level || items[i].item < 0) continue;
    int s = match(items[i].text, want);
    if (s > score) { score = s; best = i; }
  }
  return best;
}

static int do_menu(const char *window, const char *path)
{
  int w, owner;
  char part[8][64];
  int parts = 0;
  for (const char *p = path; *p && parts < 8; ) {
    size_t n = 0;
    while (*p == ' ' || *p == '>' || *p == '/' || *p == ',') p++;
    while (*p && *p != '>' && *p != '/' && *p != ',' && n < 63) part[parts][n++] = *p++;
    while (n && part[parts][n - 1] == ' ') n--;
    part[parts][n] = 0;
    if (n) parts++;
  }
  if (parts == 0) { say("No menu items given.\n"); return 1; }
  banner_start();
  read_windows();
  w = find_window(window);
  if (w >= 0) {
    if (refuse_window(&wins[w])) return 1;
    if (!point_and_click((wins[w].x0 + wins[w].x1) / 2, (wins[w].y0 + wins[w].y1) / 2, 1, "the window's menu")) goto stop;
  } else {
    /* an icon on the icon bar: by its program's name or its text */
    int best = -1, score = 0;
    char tn[40];
    if (is_excluded(window, window)) { say("%s is on your list of programs Oak may not control.\n", window); return 1; }
    read_icons(-2);
    for (int i = 0; i < nicons; i++) {
      task_name(icons[i].task, tn, sizeof tn);
      int s = match(tn, window) * 2;
      if (match(icons[i].text, window) * 2 > s) s = match(icons[i].text, window) * 2;
      if (s > score) { score = s; best = i; }
    }
    if (best < 0) { say("No window or icon bar icon called %s.\n", window); return 1; }
    if (!point_and_click((icons[best].x0 + icons[best].x1) / 2, (icons[best].y0 + icons[best].y1) / 2, 1, "the icon bar menu"))
      goto stop;
  }
  owner = read_menu();
  if (owner <= 0 || nitems == 0) { say("No menu opened.\n"); return 1; }
  for (int k = 0; k < parts; k++) {
    int i = menu_item(k, part[k]);
    if (i < 0) {
      say("The menu has no item %s.  It has:", part[k]);
      for (int j = 0; j < nitems; j++) if (items[j].level == k && items[j].item >= 0) say(" %s;", items[j].text);
      say("\n");
      (void)keypress_combo("Escape");
      return 1;
    }
    if (items[i].extra & 2) { say("%s is greyed out.\n", items[i].text); (void)keypress_combo("Escape"); return 1; }
    if (k == parts - 1) {
      if (!point_and_click((items[i].x0 + items[i].x1) / 2, (items[i].y0 + items[i].y1) / 2, 0, items[i].text)) goto stop;
      say("Chose %s.\n", path);
      return 0;
    }
    /* onto the item's arrow: the Wimp opens its submenu */
    {
      int x = items[i].x1 - 16, y = (items[i].y0 + items[i].y1) / 2;
      banner_clear_of(x, y);
      logf_("pointer to %d,%d: %s", x, y, items[i].text);
      (void)keypress_pointer_to(x - 40, y);
      if (!wait_watching(10)) goto stop;
      (void)keypress_pointer_to(x, y);
      for (int t = 0; t < 10; t++) {
        if (!wait_watching(20)) goto stop;
        read_menu();
        bool deeper = false;
        for (int j = 0; j < nitems; j++) if (items[j].level == k + 1) deeper = true;
        if (deeper) break;
      }
    }
  }
  return 0;
stop:
  say("%s\n", stopped ? "Stopped: you pressed Escape." : "The menu could not be worked.");
  return 1;
}

/* The caret's window and icon, checked: not excluded, not a password. */
static bool caret_ok(char *where, size_t size)
{
  int32_t c[6];
  (void)_swix(Wimp_GetCaretPosition, _IN(1), c);
  if (c[0] < 0) { say("Nothing has the caret, so there is nowhere to type.\n"); return false; }
  read_windows();
  for (int i = 0; i < nwins; i++)
    if (wins[i].handle == c[0]) {
      if (refuse_window(&wins[i])) return false;
      snprintf(where, size, "%s", wins[i].title);
    }
  if (c[1] >= 0 && read_icons(c[0]))
    for (int i = 0; i < nicons; i++)
      if (icons[i].icon == c[1] && password_field(icons[i].valid)) {
        say("The caret is in a password field: Oak never types there.\n");
        logf_("refused: the caret is in a password field of %s", where);
        return false;
      }
  return true;
}

static int do_type(const char *text)
{
  char where[80] = "the window with the caret";
  if (!caret_ok(where, sizeof where)) return 1;
  banner_start();
  if (!wait_watching(10)) goto stop;
  {
    /* a few characters at a time, Escape watched between */
    const char *p = text;
    size_t total = 0;
    logf_("typing %zu bytes into %s", strlen(text), where);
    while (*p) {
      char chunk[17];
      size_t n = 0;
      while (p[n] && n < 16) n++;
      while (n < 16 && p[n] && ((unsigned char)p[n] & 0xC0) == 0x80) n++;  /* not mid character */
      memcpy(chunk, p, n);
      chunk[n] = 0;
      total += keypress_type(chunk);
      p += n;
      if (!wait_watching(3)) goto stop;
    }
    say("Typed %zu characters into %s.\n", total, where);
  }
  return 0;
stop:
  say("Stopped: you pressed Escape.\n");
  return 1;
}

static int do_key(const char *key)
{
  char where[80] = "the desktop";
  if (!keypress_valid(key)) { say("%s is not a key Oak knows: say Return, Escape, Tab, Ctrl+S, Shift+F12 ...\n", key); return 1; }
  {
    int32_t c[6];
    (void)_swix(Wimp_GetCaretPosition, _IN(1), c);
    if (c[0] >= 0 && !caret_ok(where, sizeof where)) return 1;
  }
  banner_start();
  if (!wait_watching(10)) { say("Stopped: you pressed Escape.\n"); return 1; }
  logf_("pressing %s in %s", key, where);
  if (keypress_combo(key) != NULL) { say("%s could not be pressed.\n", key); return 1; }
  (void)wait_watching(20);
  say("Pressed %s.\n", key);
  return 0;
}

int aidesk_main(int argc, char **argv)
{
  int rc;
  const char *what = argc > 2 ? argv[2] : "";
  {
    /* AIDesk$Out: for trying the tools by hand (AITool run from a
     * command line), what they say goes to that file */
    char out[256], posix[400];
    if (_kernel_getenv("AIDesk$Out", out, sizeof out) == NULL && out[0]) {
      if (filename_to_posix(out, posix, sizeof posix) < 0) snprintf(posix, sizeof posix, "%s", out);
      (void)freopen(posix, "w", stdout);
    }
  }
  read_settings();
  if (!control_on) {
    say("Desktop control is off: you can turn it on for yourself in Configure, AI.\n");
    logf_("refused %s: desktop control is off for this person", what);
    said_out();
    return 1;
  }
  if (!strcmp(what, "windows")) rc = do_windows();
  else if (!strcmp(what, "find") && argc > 3) rc = do_find(argv[3], argc > 4 ? argv[4] : "");
  else if (!strcmp(what, "click") && argc > 4) rc = do_click(argv[3], argv[4]);
  else if (!strcmp(what, "menu") && argc > 4) rc = do_menu(argv[3], argv[4]);
  else if (!strcmp(what, "type") && argc > 3) rc = do_type(argv[3]);
  else if (!strcmp(what, "key") && argc > 3) rc = do_key(argv[3]);
  else { say("Syntax: AITool desktop windows | find <window> <text> | click <window> <control> | menu <window> <path> | type <text> | key <key>\n"); rc = 1; }
  {
    /* AIDesk$Hold: centiseconds the banner stays after the step, for
     * screenshots of it when trying the tools by hand */
    char hold[16];
    if (bwin >= 0 && _kernel_getenv("AIDesk$Hold", hold, sizeof hold) == NULL && atoi(hold) > 0)
      (void)wait_watching((unsigned)atoi(hold));
  }
  banner_end();
  said_out();
  logf_("%s finished: %s", what, rc == 0 ? "done" : stopped ? "stopped by Escape" : "not done");
  return rc;
}
