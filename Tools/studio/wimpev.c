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

/* wimpev: drive another task's windows on a board nobody may click on.
 *
 *   *WimpTask <dir>.wimpev <script> <report>
 *
 * A Wimp task that runs the script's lines, a tenth of a second apart,
 * writes what it is asked about to the report, and ends.  Events go to
 * the task through Wimp_SendMessage with an event's reason code, so the
 * program's own handlers run as they would for a person, but the pointer
 * is never moved (somebody may be using the machine).  The lines:
 *
 *   list                     every open top-level window and its children:
 *                            handle, owner, visible area, scroll, flags
 *   icons <window>           a window's icons: number, box, flags, text
 *   bar                      the icon bar's icons and who owns each
 *   click <window> <icon> <x> <y> <buttons>
 *                            Mouse_Click; x and y on the screen, or with
 *                            w before them in the window's work area
 *   menu <task> <a> [<b>...] Menu_Selection
 *   key <window> <icon> <code>
 *   open <window> <x0> <y0> <x1> <y1>   Open_Window_Request, at the top
 *   close <window>           Close_Window_Request
 *   menuclose                close whatever menu is open
 *   quit <task>              Message_Quit to a task
 *   wait <centiseconds>
 *
 * Numbers are decimal, or hexadecimal after &.
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "swis.h"

#define TASK_WORD 0x4B534154L

/* The report is kept in memory and the file written again after each
 * line (OS_File 10: the C library's files are not used, so that a RISC OS
 * name is taken as it is). */
static char        report_text[65536];
static size_t      report_used;
static const char *report_name;
#define report 0

static int say(int unused, const char *format, ...)
{
  va_list ap;
  int     n;

  (void)unused;
  va_start(ap, format);
  n = vsnprintf(report_text + report_used, sizeof report_text - report_used, format, ap);
  va_end(ap);
  if (n > 0 && report_used + (size_t)n < sizeof report_text)
    report_used += (size_t)n;
  return n;
}

static void report_write(void)
{
  (void)_swix(OS_File, _INR(0, 5), 10L, report_name, 0xFFFL, 0L, report_text, report_text + report_used);
}

static long number(const char *s)
{
  if (s == NULL)
    return 0;
  if (*s == '&')
    return (long)strtoul(s + 1, NULL, 16);
  return strtol(s, NULL, 0);
}

static long owner_of(long window, long icon)
{
  int32_t b[8] = { 20, 0, 0, 0, 0 };
  long    task = 0;

  if (_swix(Wimp_SendMessage, _INR(0, 3) | _OUT(2), 19L, b, window, icon, &task) != NULL)
    return 0;
  return task;
}

static const char *task_name(long task)
{
  static char name[40];

  name[0] = 0;
  if (_swix(0x42680, _INR(0, 2), task, name, (long)sizeof name) != NULL)
    snprintf(name, sizeof name, "?");
  return name;
}

static void describe(long window, int depth)
{
  int32_t s[16];
  long    child = window;

  memset(s, 0, sizeof s);
  s[0] = (int32_t)window;
  if (_swix(Wimp_GetWindowState, _IN(1), s) == NULL) {
    long task = owner_of(window, 0);

    say(report, "%*swindow &%lX task &%lX %s box %d %d %d %d scroll %d %d flags &%X\n", depth * 2, "",
            (unsigned long)(uint32_t)window, (unsigned long)(uint32_t)task, task_name(task), s[1], s[2], s[3], s[4],
            s[5], s[6], (unsigned)s[8]);
  }
  if (depth > 3)
    return;
  if (_swix(Wimp_Extend, _INR(0, 1) | _OUT(1), 7L, window, &child) != NULL || child == window || child == -1)
    return;
  for (int n = 0; n < 200 && child != -1; n++) {
    long next = child;

    describe(child, depth + 1);
    if (_swix(Wimp_Extend, _INR(0, 1) | _OUT(1), 9L, child, &next) != NULL || next == child)
      break;
    child = next;
  }
}

static void list(void)
{
  long w = -1;

  if (_swix(Wimp_Extend, _INR(0, 1) | _OUT(1), 7L, -1L, &w) != NULL || w == -1) {
    say(report, "list: no windows\n");
    return;
  }
  for (int n = 0; n < 400 && w != -1; n++) {
    long next = w;

    describe(w, 0);
    if (_swix(Wimp_Extend, _INR(0, 1) | _OUT(1), 9L, w, &next) != NULL || next == w)
      break;
    w = next;
  }
}

static void icons(long window)
{
  static int32_t b[22 + 8 * 400];
  int            n;

  b[0] = (int32_t)window;
  if (_swix(Wimp_GetWindowInfo, _IN(1), b) != NULL) {
    say(report, "icons &%lX: no such window\n", (unsigned long)window);
    return;
  }
  n = b[22];
  say(report, "icons &%lX: %d, extent %d %d %d %d\n", (unsigned long)window, n, b[11], b[12], b[13], b[14]);
  for (int i = 0; i < n && i < 400; i++) {
    const int32_t *ic = b + 23 + i * 8;
    char           text[13] = "";

    if ((ic[4] & 0x100) == 0 && (ic[4] & 3) != 0)
      snprintf(text, sizeof text, "%.12s", (const char *)(ic + 5));
    for (char *p = text; *p; p++)
      if (*p < 32)
        *p = 0;
    say(report, "  %d box %d %d %d %d flags &%X %s\n", i, ic[0], ic[1], ic[2], ic[3], (unsigned)ic[4], text);
  }
}

static void bar(void)
{
  for (long i = 0; i < 96; i++) {
    int32_t b[10] = { -2, (int32_t)i };
    long    task;

    if (_swix(Wimp_GetIconState, _IN(1), b) != NULL || (b[6] & (1 << 23)) != 0 || b[4] <= b[2])
      continue;
    task = owner_of(-2, i);
    say(report, "bar icon %ld task &%lX %s box %d %d %d %d\n", i, (unsigned long)(uint32_t)task, task_name(task),
            b[2], b[3], b[4], b[5]);
  }
}

static void run(char *line)
{
  char *w[12] = { 0 };
  int   n = 0;

  for (char *p = strtok(line, " \t\r\n"); p != NULL && n < 12; p = strtok(NULL, " \t\r\n"))
    w[n++] = p;
  if (n == 0 || w[0][0] == '#')
    return;
  if (strcmp(w[0], "list") == 0) {
    list();
  } else if (strcmp(w[0], "icons") == 0) {
    icons(number(w[1]));
  } else if (strcmp(w[0], "bar") == 0) {
    bar();
  } else if (strcmp(w[0], "click") == 0 && n >= 6) {
    long    window = number(w[1]);
    int     work = w[3][0] == 'w';
    int32_t b[8] = { 0 }, s[16] = { 0 };

    b[0] = (int32_t)number(w[3] + work);
    b[1] = (int32_t)number(w[4]);
    if (work) {
      s[0] = (int32_t)window;
      (void)_swix(Wimp_GetWindowState, _IN(1), s);
      b[0] += s[1] - s[5];
      b[1] += s[4] - s[6];
    }
    b[2] = (int32_t)number(w[5]);
    b[3] = (int32_t)window;
    b[4] = (int32_t)number(w[2]);
    b[5] = 0;
    (void)_swix(Wimp_SendMessage, _INR(0, 3), 6L, b, window, (long)b[4]);
    say(report, "click &%lX icon %d at %d,%d buttons &%X\n", (unsigned long)window, b[4], b[0], b[1], (unsigned)b[2]);
  } else if (strcmp(w[0], "menu") == 0 && n >= 3) {
    int32_t b[12];
    int     k;

    for (k = 0; k + 2 < n && k < 10; k++)
      b[k] = (int32_t)number(w[k + 2]);
    b[k] = -1;
    (void)_swix(Wimp_SendMessage, _INR(0, 2), 9L, b, number(w[1]));
    say(report, "menu to &%lX\n", (unsigned long)number(w[1]));
  } else if (strcmp(w[0], "key") == 0 && n >= 4) {
    int32_t b[8] = { (int32_t)number(w[1]), (int32_t)number(w[2]), 0, 0, 0, 0, (int32_t)number(w[3]) };

    (void)_swix(Wimp_SendMessage, _INR(0, 2), 8L, b, number(w[1]));
  } else if (strcmp(w[0], "open") == 0 && n >= 6) {
    int32_t b[8] = { (int32_t)number(w[1]), (int32_t)number(w[2]), (int32_t)number(w[3]), (int32_t)number(w[4]),
                     (int32_t)number(w[5]), 0, 0, -1 };

    (void)_swix(Wimp_SendMessage, _INR(0, 2), 2L, b, number(w[1]));
  } else if (strcmp(w[0], "close") == 0 && n >= 2) {
    int32_t b[8] = { (int32_t)number(w[1]) };

    (void)_swix(Wimp_SendMessage, _INR(0, 2), 3L, b, number(w[1]));
  } else if (strcmp(w[0], "menuclose") == 0) {
    (void)_swix(Wimp_CreateMenu, _IN(1), -1L);
  } else if (strcmp(w[0], "quit") == 0 && n >= 2) {
    int32_t b[8] = { 20, 0, 0, 0, 0 };              /* Message_Quit */

    (void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, number(w[1]));
  } else if (strcmp(w[0], "wait") == 0) {
    /* handled by the caller */
  } else {
    say(report, "not understood: %s\n", w[0]);
  }
}

int main(int argc, char *argv[])
{
  static int32_t block[64];
  static int32_t messages[] = { 0 };
  static char    script[16384];
  char          *next = script;
  long           handle = 0, now = 0, due = 0, kind = 0, length = 0;

  if (argc < 3)
    return 1;
  report_name = argv[2];
  if (_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUT(4), 17L, argv[1], &kind, &length) != NULL || kind != 1 ||
      length >= (long)sizeof script || _swix(OS_File, _INR(0, 3), 16L, argv[1], script, 0L) != NULL) {
    say(report, "the script %s could not be read\n", argv[1]);
    report_write();
    return 1;
  }
  script[length] = 0;
  if (_swix(Wimp_Initialise, _INR(0, 3) | _OUT(1), 380L, TASK_WORD, "WimpEv", messages, &handle) != NULL) {
    say(report, "Wimp_Initialise failed\n");
    report_write();
    return 1;
  }
  (void)_swix(OS_ReadMonotonicTime, _OUT(0), &due);
  for (;;) {
    long  reason = 0;
    char *line, *end;

    if (_swix(Wimp_PollIdle, _INR(0, 2) | _OUT(0), 0x3830L, block, due, &reason) != NULL)
      break;
    if ((reason == 17 || reason == 18) && block[4] == 0)
      break;
    if (reason != 0)
      continue;
    (void)_swix(OS_ReadMonotonicTime, _OUT(0), &now);
    if (now - due < 0)
      continue;
    if (*next == 0)
      break;
    line = next;
    end = line + strcspn(line, "\r\n");
    next = *end != 0 ? end + 1 : end;
    *end = 0;
    due = now + 10;
    if (strncmp(line, "wait", 4) == 0)
      due = now + number(line + 5);
    run(line);
    report_write();
  }
  say(report, "end\n");
  report_write();
  (void)_swix(Wimp_CloseDown, _INR(0, 1), handle, TASK_WORD);
  return 0;
}
