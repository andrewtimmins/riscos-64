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

/* dragtest.c: a solid title-bar drag of a task's window, on this
 * computer.  Every open is the Wimp's own c.window (open_window); the drag
 * and the Open_Window_Request queue are c.input's (DRAG_MOVE, reopen) and
 * c.task's (wimp_task_post_open) written out here; and the task answers
 * each request as the program does:
 *
 *   - the Users Configure plug-in (DesktopBoot.Configure c.plugin,
 *     open_with_panes): its list pane over the frame, then the window;
 *   - 5.30's !Configure (Config2Main c.Selector, selector_open, c.Calc
 *     FilerLike, through the Toolbox's show: Wimp_OpenWindow with "TASK",
 *     parent -1 and alf_setflags), its icon width the widest label's
 *     Wimp_TextOp 1 answer.
 *
 * Checks: no drag changes either window's size; !Configure, sized from
 * Wimp_TextOp 1 answered on a pixel boundary (c.textop), never lays itself
 * out again when its window is first dragged, and answered as before (any
 * number of OS units) does, for an odd label width; and a window opened
 * at another size during a drag is asked for at the size it had when the
 * drag began (c.input, drag_w and drag_h).
 *
 *   gmake          build and run
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wimp.h"

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

/* --- the queue (c.task, wimp_task_post_open) ------------------------------ */

static int32_t queue[64][8];
static int     queued;

static void post_open(const int32_t *b)
{
  for (int i = 0; i < queued; i++)
    if (queue[i][0] == b[0]) {
      memcpy(queue[i], b, 32);
      return;
    }
  memcpy(queue[queued++], b, 32);
}

static bool take(int32_t *b)
{
  if (queued == 0)
    return false;
  memcpy(b, queue[0], 32);
  memmove(queue[0], queue[1], (size_t)(queued - 1) * 32);
  queued--;
  return true;
}

/* --- the drag (c.input, furniture and DRAG_MOVE) -------------------------- */

static wimp_win_t *dragging;
static int32_t     drag_dx, drag_dy, drag_w, drag_h;

static void reopen(wimp_win_t *w, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                   int32_t sx, int32_t sy, int32_t behind)
{
  int32_t open[8] = { w->handle, x0, y0, x1, y1, sx, sy, behind };

  if (x0 == w->def.visible_x0 && y0 == w->def.visible_y0 && x1 == w->def.visible_x1 &&
      y1 == w->def.visible_y1 && sx == w->def.scroll_x && sy == w->def.scroll_y &&
      behind == wimp_win_bhandle(w))
    return;
  post_open(open);
}

static void drag_begin(wimp_win_t *w, int32_t px, int32_t py)
{
  reopen(w, w->def.visible_x0, w->def.visible_y0, w->def.visible_x1, w->def.visible_y1,
         w->def.scroll_x, w->def.scroll_y, -1);
  dragging = w;
  drag_dx = w->def.visible_x0 - px;
  drag_dy = w->def.visible_y0 - py;
  drag_w = w->def.visible_x1 - w->def.visible_x0;
  drag_h = w->def.visible_y1 - w->def.visible_y0;
}

static void drag_step(int32_t px, int32_t py)
{
  wimp_win_t *w = dragging;
  int32_t     x0 = px + drag_dx, y0 = py + drag_dy;

  if (x0 != w->def.visible_x0 || y0 != w->def.visible_y0)
    reopen(w, x0, y0, x0 + drag_w, y0 + drag_h, w->def.scroll_x, w->def.scroll_y, -1);
}

/* --- windows -------------------------------------------------------------- */

static wimp_win_t *make(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t ex1,
                        int32_t ey0, uint32_t flags, int16_t minh, const char *title)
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
  d.extent_y0 = ey0;
  d.extent_x1 = ex1;
  d.title_flags = IF_TEXT;
  strncpy((char *)d.title_data, title, sizeof d.title_data);
  d.min_height = minh;
  if (wimp_win_new(NULL, &d, NULL, &w) != NULL) {
    puts("FAILED: Wimp_CreateWindow");
    exit(1);
  }
  return w;
}

static void state(const wimp_win_t *w, int32_t *s)
{
  s[0] = w->handle;
  s[1] = w->def.visible_x0;
  s[2] = w->def.visible_y0;
  s[3] = w->def.visible_x1;
  s[4] = w->def.visible_y1;
  s[5] = w->def.scroll_x;
  s[6] = w->def.scroll_y;
  s[7] = wimp_win_bhandle(w);
  s[8] = (int32_t)(w->def.flags | (w->open ? WS_OPEN : 0u));
}

static int32_t width_of(const wimp_win_t *w)  { return w->def.visible_x1 - w->def.visible_x0; }
static int32_t height_of(const wimp_win_t *w) { return w->def.visible_y1 - w->def.visible_y0; }

/* --- the Users plug-in (c.plugin, open_with_panes; c.mkres) --------------- */

static wimp_win_t *users, *pane;

static void plugin_open(int32_t *s)
{
  static const int32_t frame[4] = { 250, -260, 946, -16 };   /* Users icon 1 */
  int32_t              p[9];

  state(pane, p);
  p[1] = s[1] - s[5] + frame[0] + 4;
  p[3] = s[1] - s[5] + frame[2] - 4 - 40;
  p[2] = s[4] - s[6] + frame[1] + 4;
  p[4] = s[4] - s[6] + frame[3] - 4;
  p[7] = s[7];
  (void)wimp_win_open(pane, p);
  s[7] = p[0];
  (void)wimp_win_open(users, s);
}

/* --- 5.30's !Configure (c.Selector, selector_open; c.Calc FilerLike) ------ */

static wimp_win_t *configure;
static int         icon_w, icon_h = 120, gap_w = 16, gap_h = 28, nicons = 22;
static int         visible_w, visible_h, max_w, max_h, columns, relayouts;
static bool        created;
static int16_t     gap_icon_gap;

static void configure_open(const int32_t *block)
{
  int32_t pos[9], st[9];
  int     xs = 3840 - 22, fit, across, down, old_w = max_w, old_h = max_h;

  if (created) {
    visible_w = block[3] - block[1];
    visible_h = block[4] - block[2];
  }
  fit = (xs - gap_w) / (icon_w + gap_w);
  max_w = (nicons < fit ? nicons : fit) * (icon_w + gap_w) + gap_w;
  if (visible_w == -1)
    visible_w = gap_w + (icon_w + gap_w) * 5;
  across = (visible_w - gap_w) / (icon_w + gap_w);
  down = (nicons - 1) / across + 1;
  max_h = gap_h + (icon_h + gap_h) * down;
  if (visible_h == -1)
    visible_h = (down < 4 ? down : 4) * (icon_h + gap_h) + gap_h;
  if (columns != 0 && across != columns)
    relayouts++;
  columns = across;
  if (max_w != old_w || max_h != old_h) {      /* Window_SetExtent: Wimp_SetExtent */
    int32_t b[4] = { 0, -max_h, max_w, 0 };

    wimp_check_extent(configure, b);
    configure->def.extent_x0 = b[0];
    configure->def.extent_y0 = b[1];
    configure->def.extent_x1 = b[2];
    configure->def.extent_y1 = b[3];
  }
  pos[0] = configure->handle;
  if (created) {
    pos[1] = block[1];
    pos[4] = block[4];
    pos[5] = block[5];
    pos[6] = block[6];
    pos[7] = block[7];
  } else {                                      /* centred */
    pos[1] = (3840 - visible_w) / 2;
    pos[4] = (2160 + visible_h) / 2;
    pos[5] = -0xFFFFFF;
    pos[6] = 0xFFFFFF;
    pos[7] = -1;
  }
  pos[3] = pos[1] + visible_w;
  pos[2] = pos[4] - visible_h;
  state(configure, st);
  pos[8] = (int32_t)(((uint32_t)st[8] & 0x00FFFFFFu) | 0x87000000u | 0x38000000u);
  /* Toolbox.Window c.show: the back icon as the template has it. */
  pos[8] = (int32_t)((uint32_t)pos[8] | WF_BACK_ICON);
  (void)wimp_win_open_nested(configure, pos, -1, ALF_SETFLAGS);
  created = true;
}

static unsigned seed = 1;

static int rnd(int n)
{
  seed = seed * 1103515245u + 12345u;
  return (int)((seed >> 16) % (unsigned)n);
}

/* A drag of n steps, the pointer wandering by a few pixels a step, the task
 * taking one request in `lag' steps; answer(s) is the task.  The number of
 * times the window's size changed. */
static int drag(wimp_win_t *w, int steps, int lag, void (*answer)(int32_t *))
{
  int32_t px = w->def.visible_x0 + 300, py = w->def.visible_y1 + 20, b[8];
  int32_t wide = width_of(w), tall = height_of(w);
  int     changes = 0;

  drag_begin(w, px, py);
  for (int i = 0; i < steps; i++) {
    px = (px + rnd(13) - 6) & ~1;               /* getmouseposn: whole pixels */
    py = (py + rnd(13) - 6) & ~1;
    drag_step(px, py);
    if (rnd(lag) == 0 && take(b))
      answer(b);
    if (width_of(w) != wide || height_of(w) != tall) {
      changes++;
      wide = width_of(w);
      tall = height_of(w);
    }
  }
  while (take(b))
    answer(b);
  return changes;
}

static void answer_plugin(int32_t *b)
{
  int32_t s[9];

  memcpy(s, b, 32);
  plugin_open(s);
}

static void answer_configure(int32_t *b)
{
  configure_open(b);
}

/* !Configure started, its window shown centred, and dragged; the label
 * width as Wimp_TextOp 1 answers it. */
static void configure_run(int textop, int *changes, int *relaid)
{
  configure = make(944, 968, 1680, 1496, 1280, -1024, 0xBF000002u, gap_icon_gap, "Configure");
  icon_w = textop;
  visible_w = visible_h = max_w = max_h = -1;
  columns = relayouts = 0;
  created = false;
  configure_open(NULL);
  *changes = drag(configure, 2000, 3, answer_configure);
  *relaid = relayouts;
}

/* An owner that opens its window a pixel narrower than asked, once, during
 * the drag: the next request is for the size the drag began with. */
static wimp_win_t *odd;
static int         odd_count;

static void answer_odd(int32_t *b)
{
  if (++odd_count == 5)
    b[3] -= 2;
  (void)wimp_win_open(odd, b);
}

int main(void)
{
  char what[160];

  gap_icon_gap = (int16_t)(gap_h + icon_h + gap_h);

  /* The Users plug-in: its window (c.mkres "Users", 960 by 624, extent the
   * same, title only, wf_nochecks) and its list pane. */
  users = make(400, 300, 1360, 924, 960, -624, 0x84000052u, 0, "Users");
  pane = make(0, 0, 688, 228, 2000, -228,
              (1u << 1) | (1u << 4) | (1u << 5) | (1u << 28) | (1u << 31), 0, "");
  {
    int32_t s[9];

    state(users, s);
    s[7] = -1;
    plugin_open(s);
  }
  for (int lag = 1; lag <= 10; lag += 3) {
    int32_t pw = width_of(pane), ph = height_of(pane);
    int     n = drag(users, 2000, lag, answer_plugin);

    snprintf(what, sizeof what,
             "Users plug-in dragged 2000 steps, the task a request in %d: window %d by %d, "
             "pane %d by %d, %d size changes", lag, (int)width_of(users), (int)height_of(users),
             (int)width_of(pane), (int)height_of(pane), n);
    check(n == 0 && width_of(users) == 960 && height_of(users) == 624 &&
          width_of(pane) == pw && height_of(pane) == ph, what);
  }

  /* !Configure: every label width from 189 to 195 OS units, as
   * Wimp_TextOp 1 answers it now (on a pixel boundary) and as it did
   * (millipoints over 400). */
  for (int raw = 189; raw <= 195; raw++) {
    int changes, relaid;

    configure_run(raw - raw % 2, &changes, &relaid);
    snprintf(what, sizeof what,
             "!Configure, label width %d (Wimp_TextOp 1: %d), dragged: %d columns, "
             "%d size changes, laid out again %d times", raw, raw - raw % 2, columns,
             changes, relaid);
    check(changes == 0 && relaid == 0 && columns == 5, what);
  }
  {
    int changes, relaid;

    configure_run(191, &changes, &relaid);
    snprintf(what, sizeof what,
             "!Configure as before, Wimp_TextOp 1 answering 191: window %d wide for 5 columns "
             "of 207, laid out again in %d columns when first dragged",
             (int)width_of(configure), columns);
    check(relaid == 1 && columns == 4, what);
  }

  /* The drag keeps the size it began with. */
  odd = make(400, 300, 1360, 924, 2000, -2000, 0x84000052u, 0, "Odd");
  (void)wimp_win_open(odd, (int32_t[8]){ odd->handle, 400, 300, 1360, 924, 0, 0, -1 });
  (void)drag(odd, 400, 2, answer_odd);
  snprintf(what, sizeof what,
           "a window its owner opened a pixel narrower once during the drag is %d wide at "
           "the end (960 when the drag began)", (int)width_of(odd));
  check(width_of(odd) == 960, what);

  printf("%s\n", failures == 0 ? "all passed" : "FAILURES");
  return failures != 0;
}
