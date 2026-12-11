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

/* leaktest.c: the leak test of Doc.Plans.FastUserSwitching 4.5, with two
 * login sessions, A (1) and B (2), and the machine (0), against the
 * Wimp's own c.session, c.window and c.desks.  Every item of the walkers
 * audit (14.3) that phase 2 makes per session or active-only is a case,
 * each checked both ways: what A has never reaches B, and B's never A.
 * A list added to the Wimp later adds its case here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wimp.h"

#define Message_DataSave 0x01u
#define Message_DataLoad 0x03u
#define Message_DataOpen 0x05u

extern wimp_task_t *stub_calling, *stub_tasks;
extern uint32_t     wimp_session_test_caller;
extern int          stub_drag_cancels, stub_everything_again;
extern bool         stub_menu_up;
extern uint32_t     stub_errorbox_session;

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

static wimp_task_t *task(const char *name, int32_t handle, uint32_t session, bool cooperative)
{
  wimp_task_t *t = calloc(1, sizeof *t), **at = &stub_tasks;

  strcpy(t->name, name);
  t->handle = handle;
  t->session = session;
  t->cooperative = cooperative;
  while (*at != NULL)
    at = &(*at)->next;
  *at = t;
  wimp_session_task_new(t);
  return t;
}

static void as(wimp_task_t *t)            /* the calling task from here */
{
  stub_calling = t;
  wimp_session_test_caller = t != NULL ? t->session : 0;
}

static wimp_win_t *make(wimp_task_t *t, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
  wimp_window_t d;
  wimp_win_t   *w;

  memset(&d, 0, sizeof d);
  d.visible_x0 = x0;
  d.visible_y0 = y0;
  d.visible_x1 = x1;
  d.visible_y1 = y1;
  d.behind = -1;
  d.flags = 0xFF000002u;
  d.title_fg = 7;
  d.title_bg = 2;
  d.work_fg = 7;
  d.work_bg = 1;
  d.extent_y0 = -4000;
  d.extent_x1 = 8000;
  d.title_flags = IF_TEXT;
  as(t);
  if (wimp_win_new(t, &d, NULL, &w) != NULL) {
    puts("FAILED: Wimp_CreateWindow");
    exit(1);
  }
  return w;
}

static void open_front(wimp_win_t *w)
{
  int32_t s[8] = { w->handle, w->def.visible_x0, w->def.visible_y0, w->def.visible_x1,
                   w->def.visible_y1, 0, 0, -1 };

  as(w->owner);
  (void)wimp_win_open(w, s);
}

static int32_t bar_icon(wimp_task_t *t)
{
  wimp_icon_t i;
  int32_t     h = -1;

  memset(&i, 0, sizeof i);
  i.x1 = 68;
  i.y1 = 68;
  i.flags = 0x1700310Au;                   /* sprite, centred, click */
  strcpy((char *)i.data, "!edit");
  as(t);
  if (wimp_iconbar_icon(&i, true, &h) != NULL)
    return -1;
  return h;
}

/* The icon bar's icons the calling task is told of (Wimp_Extend 69). */
static bool bar_lists(int32_t icon)
{
  static uint8_t   buf[112 * 16];
  _kernel_swi_regs r;

  memset(&r, 0, sizeof r);
  r.r[1] = (uint64_t)(uintptr_t)buf;
  r.r[2] = sizeof buf;
  (void)wimp_iconbar_list(&r);
  for (unsigned k = 0; k < r.r[0] && k < 16; k++)
    if (*(int32_t *)(buf + 112 * k) == icon)
      return true;
  return false;
}

static bool on_bar(int32_t icon)            /* laid out on the bar, not off it */
{
  wimp_win_t *bar = wimp_iconbar();

  return bar->icons[icon].x1 > bar->icons[icon].x0 && bar->icons[icon].x0 > -0x8000;
}

/* A broadcast's reach, as wimp_task_broadcast asks for each task. */
static bool reaches(wimp_task_t *from, uint32_t action, wimp_task_t *to)
{
  uint32_t scope = from != NULL ? from->session : wimp_session_test_caller;
  bool     machine = from == NULL || from->session == 0;

  return wimp_session_delivers(scope, machine, true, action, to);
}

int main(void)
{
  wimp_task_t *mach = task("TaskManager-system", 0x0400, 0, false);
  wimp_task_t *a = task("Edit A", 0x0800, 1, false);
  wimp_task_t *a2 = task("Translated A", 0x0C00, 1, true);
  wimp_task_t *b = task("Edit B", 0x1000, 2, false);
  wimp_task_t *b2 = task("Translated B", 0x1400, 2, true);
  wimp_win_t  *wa, *wb, *wm, *wa_back;
  int32_t      ia, ib, im, out;
  char         line[160];

  /* 3.2, 4.4: tasks map to their sessions; the first session's first
   * task puts it on the screen. */
  check(wimp_session_active() == 1, "the first login session's first task shows session 1");
  check(wimp_session_count(1) == 2 && wimp_session_count(2) == 2 && wimp_session_count(0) == 1,
        "tasks are counted per session (Wimp_ReadSysInfo 0, desktopoffer, Users' log-off)");

  /* 14.9: the task list (Wimp_ReadSysInfo 20, TaskManager_EnumerateTasks)
   * as c.wimp walks it: B's task manager lists B's and the machine's, A's
   * A's and the machine's, the machine's every one. */
  {
    unsigned seen_a = 0, seen_b = 0, seen_m = 0;

    as(b);
    for (wimp_task_t *t = stub_tasks; t != NULL; t = t->next)
      if (wimp_session_may_task(t)) {
        seen_a += t->session == 1;
        seen_b += t->session == 2;
        seen_m += t->session == 0;
      }
    check(seen_a == 0 && seen_b == 2 && seen_m == 1,
          "B's task list (Wimp_ReadSysInfo 20) has B's two and the machine's, none of A's");
    as(a);
    seen_a = seen_b = seen_m = 0;
    for (wimp_task_t *t = stub_tasks; t != NULL; t = t->next)
      if (wimp_session_may_task(t)) {
        seen_a += t->session == 1;
        seen_b += t->session == 2;
        seen_m += t->session == 0;
      }
    check(seen_a == 2 && seen_b == 0 && seen_m == 1,
          "A's task list has A's two and the machine's, none of B's");
    as(mach);
    seen_a = seen_b = seen_m = 0;
    for (wimp_task_t *t = stub_tasks; t != NULL; t = t->next)
      if (wimp_session_may_task(t))
        seen_a++;
    check(seen_a == 5, "the machine's task list has every task");
    as(NULL);
  }

  /* Windows: A's and B's in the one stack, one over the other. */
  wa_back = make(a, 100, 100, 3000, 2000);
  wa = make(a, 400, 400, 1400, 1400);
  wb = make(b, 400, 400, 1400, 1400);
  wm = make(NULL, 2000, 1500, 2400, 1900);
  wimp_desk_set_now(2);                   /* A is on its second desktop */
  open_front(wa_back);
  open_front(wa);
  open_front(wb);
  open_front(wm);

  /* Visibility: only the shown session's windows are shown and hit. */
  check(wimp_win_shown(wa) && !wimp_win_shown(wb) && wimp_win_shown(wm),
        "A shown: A's and the machine's windows shown, B's not (wimp_win_shown)");
  check(wa->desk == 2 && wb->desk == 1,
        "A's windows open on A's desktop 2, B's (opened in the background) on B's own 1");
  {
    int32_t icon;

    check(wimp_win_at(800, 800, &icon) == wa,
          "A shown: the pointer over A's window under B's finds A's (input)");
  }
  check(wimp_session_allows(wa) && !wimp_session_allows(wb), "the compositor passes over B's window");

  /* Handles (4.4): BadHandle for another session's window. */
  as(a);
  check(!wimp_session_may_use(wb, -1) && wimp_session_may_use(wa, -1) && wimp_session_may_use(wm, -1),
        "A may name its own and the machine's windows, not B's");
  as(b);
  check(!wimp_session_may_use(wa, -1) && wimp_session_may_use(wb, -1),
        "B may name its own windows, not A's (while in the background too)");
  as(mach);
  check(wimp_session_may_use(wa, -1) && wimp_session_may_use(wb, -1),
        "the machine's tasks name every session's windows");
  as(a);
  check(!wimp_session_may_task(b) && !wimp_session_may_task(b2) && wimp_session_may_task(mach) &&
        wimp_session_may_task(a2), "A may name its own and the machine's tasks, not B's (BadTaskHandle)");
  as(b);
  check(!wimp_session_may_task(a) && wimp_session_may_task(b2),
        "B may name its own tasks, not A's");

  /* The stack's walks: Wimp_GetWindowState's behind and Wimp_Extend 6-10. */
  as(a);
  check(wimp_win_bhandle(wa) != wb->handle && wimp_win_bhandle(wa) == wm->handle,
        "A's window's behind handle skips B's window in front of it (GetWindowState +28)");
  as(b);
  check(wimp_win_bhandle(wb) == wm->handle, "B's window's behind handle is the machine's");
  as(a);
  out = 0;
  (void)wimp_win_extend_tree(7, -1, &out);
  check(out != wb->handle, "Wimp_Extend 7 (front top-level) never gives A B's window");
  out = 0;
  (void)wimp_win_extend_tree(10, wa->handle, &out);
  check(out != wb->handle, "Wimp_Extend 10 (sibling in front) never gives A B's window");
  out = 0;
  check(wimp_win_extend_tree(9, wb->handle, &out) != NULL,
        "Wimp_Extend 9 on B's window from A is BadHandle");
  as(b);
  out = 0;
  (void)wimp_win_extend_tree(9, wb->handle, &out);
  check(out != wa->handle && out != wa_back->handle,
        "Wimp_Extend 9 (sibling behind) never gives B A's windows");

  /* The icon bar: one window, each session's icons. */
  (void)wimp_iconbar_start();
  ia = bar_icon(a);
  ib = bar_icon(b);
  im = bar_icon(mach);
  wimp_iconbar_sessions_changed();
  check(ia >= 0 && ib >= 0 && im >= 0, "A, B and the machine each put an icon on the bar");
  check(on_bar(ia) && !on_bar(ib) && on_bar(im), "A shown: A's and the machine's icons on the bar, B's off it");
  as(a);
  check(bar_lists(ia) && !bar_lists(ib) && bar_lists(im),
        "Wimp_Extend 69 from A lists A's and the machine's icons, not B's");
  check(!wimp_session_may_use(wimp_iconbar(), ib) && wimp_session_may_use(wimp_iconbar(), ia),
        "A may not name B's icon bar icon (SetIconState, DeleteIcon, SendMessage -2)");
  as(b);
  check(bar_lists(ib) && !bar_lists(ia), "Wimp_Extend 69 from B lists B's icon, not A's");
  check(!wimp_session_may_use(wimp_iconbar(), ia), "B may not name A's icon bar icon");

  /* Messages (5.1): broadcasts within the sender's session. */
  check(reaches(a, Message_DataSave, a2) && !reaches(a, Message_DataSave, b) &&
        reaches(a, Message_DataSave, mach), "A's DataSave broadcast reaches A and the machine, not B");
  check(!reaches(b, Message_DataLoad, a) && reaches(b, Message_DataLoad, b2),
        "B's DataLoad broadcast never reaches A");
  check(!reaches(a, 0x0Fu, b) && !reaches(b, 0x0Fu, a2),
        "the clipboard (Message_ClaimEntity) is per session, both ways");
  check(!reaches(a, 0x11u, b) && !reaches(b, 0x11u, a),
        "drags between programs (Message_DragClaim) stay within a session");
  check(!reaches(a, Message_TaskInitialise, b) && !reaches(b, Message_TaskCloseDown, a),
        "a session's TaskInitialise and TaskCloseDown never reach the other's task manager");
  check(!reaches(a, Message_PreQuit, mach) && !reaches(a, Message_Quit, mach) &&
          reaches(a, Message_PreQuit, a2) && !reaches(a, Message_Quit, b),
        "one person's log-off (PreQuit, Quit) with another signed in leaves the machine's tasks");
  check(!reaches(a, Message_ModeChange, b),
        "a session task's ModeChange is not the machine's: it stays in A");
  as(mach);
  check(reaches(NULL, Message_ModeChange, a) && reaches(NULL, Message_ModeChange, b) &&
        reaches(NULL, Message_FontChanged, b) && reaches(NULL, Message_PaletteChange, b) &&
        reaches(NULL, Message_Shutdown, a), "the machine's ModeChange, FontChanged, "
        "PaletteChange and Shutdown reach every session");
  check(reaches(NULL, Message_DataOpen, a) && !reaches(NULL, Message_DataOpen, b),
        "a machine task's DataOpen goes to the session shown only");
  as(b);
  check(!reaches(NULL, Message_WindowClosed, a) && reaches(NULL, Message_WindowClosed, b2),
        "the Wimp's WindowClosed for B's window reaches B only (sent for the caller)");

  /* Cooperative turn (4.6): one holder per session. */
  wimp_session_ctx(1)->coop_holder = a2;
  check(wimp_session_ctx(2)->coop_holder == NULL,
        "A's translated task holding A's turn leaves B's turn free");
  wimp_session_ctx(2)->coop_holder = b2;
  check(wimp_session_ctx(1)->coop_holder == a2 && wimp_session_ctx(2) != wimp_session_ctx(1),
        "each session has its own cooperative turn");

  /* Caret, menus, drags and desktops at the switch. */
  wimp_caretdata[0] = wa->handle;
  wimp_caretdata[1] = -1;
  stub_menu_up = true;
  stub_drag_cancels = 0;
  as(b);
  {
    int32_t bcaret[6] = { wb->handle, -1, 10, 20, 40, -1 }, got[6];

    check(wimp_session_caret_set(bcaret), "B in the background: its SetCaretPosition is kept for it");
    check(wimp_caretdata[0] == wa->handle, "and the caret on the screen stays A's");
    check(wimp_session_caret_get(got) && got[0] == wb->handle,
          "B's GetCaretPosition reads its own kept caret, not A's");
  }
  as(a);
  {
    int32_t got[6];

    check(!wimp_session_caret_get(got), "A (shown) reads the caret on the screen");
  }
  as(mach);
  stub_everything_again = 0;
  (void)wimp_session_switch(2, "leaktest");
  check(wimp_session_active() == 2, "the switch flip shows session 2");
  check(!stub_menu_up && stub_drag_cancels == 1, "the switch closed A's menu and cancelled its drag");
  check(wimp_caretdata[0] == wb->handle, "B's kept caret is on the screen, A's not");
  check(wimp_session_ctx(1)->caret[0] == wa->handle, "A's caret is kept for it");
  check(wimp_desk_now() == 1 && wimp_session_ctx(1)->desk == 2,
        "B shows its own desktop 1; A's desktop 2 is kept");
  check(stub_everything_again == 1, "the whole screen is put together again");
  check(!wimp_win_shown(wa) && !wimp_win_shown(wa_back) && wimp_win_shown(wb) && wimp_win_shown(wm),
        "B shown: B's and the machine's windows shown, A's not");
  {
    int32_t icon;

    check(wimp_win_at(800, 800, &icon) == wb, "B shown: the pointer finds B's window");
    check(wimp_win_at(200, 200, &icon) != wa_back, "B shown: A's big window takes no click");
  }
  check(!on_bar(ia) && on_bar(ib) && on_bar(im), "B shown: B's and the machine's icons on the bar, A's off");
  as(mach);
  check(reaches(NULL, Message_DataOpen, b) && !reaches(NULL, Message_DataOpen, a),
        "a machine task's DataOpen now goes to B only");
  {
    wimp_win_t *late = make(a, 600, 600, 900, 900);

    open_front(late);
    check(!wimp_win_shown(late), "a window A opens in the background is not shown");
    check(late->desk == 2, "and opens on A's kept desktop 2");
  }

  /* Error boxes: held for a background session. */
  {
    wimp_win_t *box = make(NULL, 100, 100, 600, 300);

    box->own_data = true;
    stub_errorbox_session = 1;
    check(!wimp_session_allows(box), "A's error box is not shown while B is");
    stub_errorbox_session = 2;
    check(wimp_session_allows(box), "B's error box is");
  }

  /* And back. */
  as(mach);
  (void)wimp_session_switch(1, "leaktest back");
  check(wimp_session_active() == 1 && wimp_caretdata[0] == wa->handle && wimp_desk_now() == 2,
        "back to A: its caret and desktop as it left them");
  check(wimp_session_ctx(2)->caret[0] == wb->handle && wimp_session_ctx(2)->desk == 1,
        "B's caret and desktop kept");
  check(on_bar(ia) && !on_bar(ib), "A's icon bar again");

  /* A session's last task gone: the machine's windows only. */
  for (wimp_task_t **at = &stub_tasks; *at != NULL;)
    if ((*at)->session == 1) {
      wimp_task_t *gone = *at;

      wimp_session_task_gone(gone);
      *at = gone->next;
    } else
      at = &(*at)->next;
  check(wimp_session_active() == 0, "the shown session's last task gone: nobody's is shown");
  check(wimp_win_shown(wm), "the machine's windows stay");

  snprintf(line, sizeof line, "%s", failures == 0 ? "leaktest: all passed" : "leaktest: FAILURES");
  puts(line);
  return failures != 0;
}
