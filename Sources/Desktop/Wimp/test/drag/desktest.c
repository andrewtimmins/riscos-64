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

/* desktest.c: several desktops and snapping (c.desks, Doc.Plans.
 * VirtualDesktops) against the Wimp's own c.window, on this computer.
 *
 * Checks: a window opens on the desktop showing and is not shown on
 * another, while still open to its task; the icon bar's kind (a back
 * window) and a window of no task are on all of them; a window closed and
 * opened again opens where the person now is; a front open just after a
 * click brings a window here, one without a click does not; a window put
 * on all desktops stays there when opened again; a child goes with its
 * parent; the snapped boxes for a 3840 by 2160 screen, the icon bar 132
 * high, keep the furniture inside the box; Win+Ctrl+Right and Win+Left
 * from key numbers, and the key they leave in the buffer dropped. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wimp.h"

extern uint32_t desk_test_ms, desk_test_cs;
extern int32_t  stub_posted[8];
extern int      stub_posts;

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

static wimp_win_t *make(wimp_task_t *t, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                        uint32_t flags)
{
  wimp_window_t d;
  wimp_win_t   *w;

  memset(&d, 0, sizeof d);
  d.visible_x0 = x0;
  d.visible_y0 = y0;
  d.visible_x1 = x1;
  d.visible_y1 = y1;
  d.behind = -1;
  d.flags = flags;
  d.title_fg = 7;
  d.title_bg = 2;
  d.work_fg = 7;
  d.work_bg = 1;
  d.extent_y0 = -4000;
  d.extent_x1 = 8000;
  d.title_flags = IF_TEXT;
  if (wimp_win_new(t, &d, NULL, &w) != NULL) {
    puts("FAILED: Wimp_CreateWindow");
    exit(1);
  }
  return w;
}

static void open_at(wimp_win_t *w, int32_t behind)
{
  int32_t s[8] = { w->handle, w->def.visible_x0, w->def.visible_y0, w->def.visible_x1,
                   w->def.visible_y1, 0, 0, behind };

  (void)wimp_win_open(w, s);
}

static unsigned desk_of(wimp_win_t *w)
{
  _kernel_swi_regs r;

  memset(&r, 0, sizeof r);
  r.r[0] = 66;
  r.r[1] = 3;
  r.r[2] = (uint64_t)(int64_t)w->handle;
  (void)wimp_desk_swi(&r);
  return (unsigned)r.r[0];
}

/* Title, back, close, toggle, both scroll bars and the adjust icon. */
#define FURNISHED 0xFF000002u

int main(void)
{
  wimp_task_t *edit = calloc(1, sizeof *edit), *filer = calloc(1, sizeof *filer);
  wimp_win_t  *a, *b, *back, *sys, *child;
  char         what[200];

  strcpy(edit->name, "Edit");
  strcpy(filer->name, "Filer");
  edit->handle = 0x100;
  filer->handle = 0x200;
  desk_test_cs = 1000;
  desk_test_ms = 10000;

  a = make(edit, 200, 400, 1200, 1400, FURNISHED);
  b = make(filer, 1400, 400, 2400, 1400, FURNISHED);
  back = make(filer, 0, 0, 3840, 2160, (1u << 11) | (1u << 5));   /* WF_BACKWINDOW */
  sys = make(NULL, 100, 100, 600, 600, FURNISHED);
  open_at(back, -2);
  open_at(a, -1);
  open_at(sys, -1);
  check(wimp_desk_now() == 1 && desk_of(a) == 1 && wimp_win_shown(a), "Edit's window opens on desktop 1, shown");

  wimp_desk_show(2);
  open_at(b, -1);
  check(!wimp_win_shown(a) && a->open && (a->def.flags & WS_OPEN) != 0,
        "on desktop 2 Edit's window is not shown and is still open to its task");
  check(wimp_win_shown(back) && wimp_win_shown(sys) && desk_of(back) == 0,
        "the back window and the Wimp's own window are shown on desktop 2");
  check(desk_of(b) == 2 && wimp_win_shown(b), "the Filer's window opens on desktop 2");

  /* Opened at the front with no click: stays where it is. */
  open_at(a, -1);
  check(desk_of(a) == 1 && !wimp_win_shown(a), "Edit reopening its window unasked leaves it on desktop 1");
  /* Just after a click on the task's icon: brought here. */
  wimp_desk_clicked(edit);
  desk_test_cs += 20;
  open_at(a, -1);
  check(desk_of(a) == 2 && wimp_win_shown(a), "Edit opening its window at the front 0.2 s after a click brings it to desktop 2");

  /* Closed and opened again: where the person now is. */
  wimp_desk_show(3);
  wimp_win_close(b);
  open_at(b, -1);
  check(desk_of(b) == 3 && wimp_win_shown(b), "the Filer's window closed and opened again on desktop 3 is on desktop 3");

  /* Put on all of them, then closed and opened again: still all. */
  {
    _kernel_swi_regs r;

    memset(&r, 0, sizeof r);
    r.r[0] = 66;
    r.r[1] = 4;
    r.r[2] = (uint64_t)(int64_t)b->handle;
    r.r[3] = 0;
    check(wimp_desk_swi(&r) == NULL, "Wimp_Extend 66,4 puts a window on all desktops");
  }
  wimp_desk_show(1);
  check(wimp_win_shown(b), "a window on all desktops is shown on desktop 1");
  wimp_win_close(b);
  open_at(b, -1);
  wimp_desk_show(4);
  check(desk_of(b) == 0 && wimp_win_shown(b), "and stays on all of them when opened again");

  /* A child goes with its parent. */
  wimp_desk_show(1);
  child = make(edit, 300, 500, 600, 800, 0);
  {
    int32_t s[8] = { child->handle, 300, 500, 600, 800, 0, 0, -1 };

    (void)wimp_win_open_nested(child, s, a->handle, 0);
  }
  check(!wimp_win_shown(child), "a child of a window on desktop 2 is not shown on desktop 1");
  wimp_desk_show(2);
  check(wimp_win_shown(child), "and is shown on desktop 2");

  /* Snapping: the outline is the box, the icon bar kept clear. */
  {
    wimp_box_t v, o;
    int32_t    lm, rm, bm, tm;

    o = wimp_win_outline(a);
    lm = a->def.visible_x0 - o.x0;
    rm = o.x1 - a->def.visible_x1;
    bm = a->def.visible_y0 - o.y0;
    tm = o.y1 - a->def.visible_y1;
    wimp_desk_snap_box(a, WIMP_SNAP_LEFT, wimp_display_at(0, 1000), &v);
    snprintf(what, sizeof what, "left half: visible %d,%d to %d,%d (furniture %d %d %d %d): outline 0,132 to 1920,2160",
             v.x0, v.y0, v.x1, v.y1, lm, bm, rm, tm);
    check(v.x0 - lm == 0 && v.y0 - bm == 132 && v.x1 + rm == 1920 && v.y1 + tm == 2160, what);
    wimp_desk_snap_box(a, WIMP_SNAP_RIGHT, wimp_display_at(3839, 1000), &v);
    snprintf(what, sizeof what, "right half: visible %d,%d to %d,%d: outline 1920,132 to 3840,2160",
             v.x0, v.y0, v.x1, v.y1);
    check(v.x0 - lm == 1920 && v.y0 - bm == 132 && v.x1 + rm == 3840 && v.y1 + tm == 2160, what);
    wimp_desk_snap_box(a, WIMP_SNAP_MAX, wimp_display_at(1000, 2159), &v);
    snprintf(what, sizeof what, "whole screen: visible %d,%d to %d,%d", v.x0, v.y0, v.x1, v.y1);
    check(v.x0 - lm == 0 && v.y0 - bm == 132 && v.x1 + rm == 3840 && v.y1 + tm == 2160, what);
    check(wimp_desk_snap_zone(0, 1000) == WIMP_SNAP_LEFT && wimp_desk_snap_zone(3838, 1000) == WIMP_SNAP_RIGHT &&
          wimp_desk_snap_zone(1000, 2158) == WIMP_SNAP_MAX && wimp_desk_snap_zone(1000, 1000) == WIMP_SNAP_NONE,
          "the pointer's zones: the left, right and top edges");
  }

  /* The keys, as EventV gives them: Win (&68) and Ctrl (&3B) down, then
   * Right (&64). */
  {
    bool taken;

    (void)wimp_desk_key_event(0x68, true);
    (void)wimp_desk_key_event(0x3B, true);
    taken = wimp_desk_key_event(0x64, true);
    wimp_desk_pump();
    snprintf(what, sizeof what, "Win+Ctrl+Right taken (%d), desktop now %u", taken, wimp_desk_now());
    check(taken && wimp_desk_now() == 3, what);
    check(wimp_desk_key_taken(0x1AD) && !wimp_desk_key_taken(0x1AD),
          "the Ctrl-Right it left in the keyboard buffer dropped, once");
    check(wimp_desk_key_event(0x64, false), "and its going up not given to a surface");
    (void)wimp_desk_key_event(0x3B, false);
    /* Win+Left on Edit's window, brought to desktop 3 first. */
    wimp_desk_clicked(edit);
    open_at(a, -1);
    stub_posts = 0;
    taken = wimp_desk_key_event(0x62, true);
    wimp_desk_pump();
    {
      wimp_box_t v;

      wimp_desk_snap_box(a, WIMP_SNAP_LEFT, wimp_display_at(0, 0), &v);
      snprintf(what, sizeof what, "Win+Left sends Edit Open_Window_Request %d,%d to %d,%d",
               stub_posted[1], stub_posted[2], stub_posted[3], stub_posted[4]);
      check(taken && stub_posts == 1 && stub_posted[0] == a->handle && stub_posted[1] == v.x0 &&
            stub_posted[2] == v.y0 && stub_posted[3] == v.x1 && stub_posted[4] == v.y1, what);
    }
    (void)wimp_desk_key_event(0x62, false);
    desk_test_ms += 1000;
    check(!wimp_desk_key_taken(0x18C), "a cursor key a second later is not dropped");
    (void)wimp_desk_key_event(0x68, false);
    check(!wimp_desk_key_event(0x64, true), "Right without Win is not taken");
  }

  /* Window handles as Wimp_OpenWindow and Wimp_GetWindowState take
   * them (checkhandle_iconbar): -2 the icon bar, the other icon bar
   * positions not windows, so a program's "no window yet" -1 is refused
   * instead of moving the icon bar (05/12/2026: Mirror's Connect window). */
  {
    _kernel_oserror *started = wimp_iconbar_start();
    wimp_win_t      *bar = wimp_iconbar();

    check(started == NULL && bar != NULL && wimp_win_find(-1) == bar,
          "the icon bar is made; -1 still finds it for Wimp_CreateIcon");
    check(wimp_win_find_window(-2) == bar, "-2 is the icon bar to Wimp_OpenWindow and GetWindowState");
    check(wimp_win_find_window(-1) == NULL && wimp_win_find_window(-3) == NULL &&
          wimp_win_find_window(-8) == NULL, "-1 and -3 to -8 are no window to them");
    check(wimp_win_find_window(a->handle) == a && wimp_win_find_window(-9) == wimp_win_find(-9),
          "a window's own handle as before");
  }

  printf("%s\n", failures == 0 ? "desktest: all passed" : "desktest: FAILURES");
  return failures != 0;
}
