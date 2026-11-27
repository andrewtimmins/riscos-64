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

/* cornertest.c: RiscOS-64's adjust-size icon without scroll bars
 * (WF2_ADJUSTCORNER, bit 7 of the secondary flags byte at block offset
 * 39; Doc.Interface.Desktop, "The adjust-size icon without scroll bars"),
 * on this computer, against the Wimp's own c.window.
 *
 * Checks: a window asking for it (new format, adjust-size bit, the flag,
 * no bars) has it, in the outline's bottom right corner, the tool
 * sprite's size; Wimp_GetPointerInfo's icon there is windowicon_resize
 * (-9) and the work area beside it is still -1; Wimp_Extend 11 counts
 * it; the window cannot be made smaller than it; and no window that
 * does not ask for all of it gets it, as 5.30 has it: without the flag,
 * without the adjust-size bit, old format, or with a scroll bar (when the
 * icon is at the foot of the bar, as before, and wimp_has_adjust says
 * so).
 *
 *   gmake          build and run (with the drag test)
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

/* A window as the WaylandServer makes a toplevel's (make_window,
 * furnish): moveable, back, close, title, toggle and adjust-size bits,
 * new format; flags2 the secondary flags. */
#define TOPLEVEL ((1u << 1) | (1u << 4) | (1u << 8) | (1u << 24) | (1u << 25) | (1u << 26) | \
                  (1u << 27) | (1u << 29) | (1u << 31))

static wimp_win_t *make(uint32_t flags, uint8_t flags2)
{
  wimp_window_t d;
  wimp_win_t   *w;

  memset(&d, 0, sizeof d);
  d.visible_x0 = 400;
  d.visible_y0 = 300;
  d.visible_x1 = 1360;
  d.visible_y1 = 924;
  d.behind = -1;
  d.flags = flags;
  d.title_fg = 7;
  d.title_bg = 2;
  d.work_fg = 7;
  d.work_bg = 1;
  d.spare = flags2;
  d.extent_y0 = -2160;
  d.extent_x1 = 3840;
  d.title_flags = IF_TEXT;
  strncpy((char *)d.title_data, "Corner", sizeof d.title_data);
  d.min_width = 64;
  d.min_height = 64;
  if (wimp_win_new(NULL, &d, NULL, &w) != NULL) {
    puts("FAILED: Wimp_CreateWindow");
    exit(1);
  }
  (void)wimp_win_open(w, (int32_t[8]){ w->handle, 400, 300, 1360, 924, 0, 0, -1 });
  return w;
}

int main(void)
{
  const wimp_tools_t *t = wimp_tools();
  char                what[200];
  wimp_win_t         *w = make(TOPLEVEL, WF2_ADJUSTCORNER);
  wimp_box_t          o = wimp_win_outline(w), c;
  int32_t             icon = 0;

  /* It has it, and no bar: the outline is the work area and its border. */
  check(wimp_has_corner_adjust(&w->def) && !wimp_has_adjust(&w->def) &&
            !wimp_has_vscroll(&w->def) && !wimp_has_hscroll(&w->def),
        "WF2_ADJUSTCORNER with the adjust-size bit and no bars: the corner icon, no bar");
  snprintf(what, sizeof what, "outline %d,%d %d,%d: the work area and a pixel's border",
           (int)o.x0, (int)o.y0, (int)o.x1, (int)o.y1);
  check(o.x0 == 400 - t->dx && o.y0 == 300 - t->dy && o.x1 == 1360 + t->dx &&
            o.y1 == 924 + t->title_height, what);

  /* Where it is: the sprite's size, the outline's bottom right. */
  wimp_corner_box(w, &c);
  snprintf(what, sizeof what, "the corner icon at %d,%d %d,%d (sicon %d by %d)", (int)c.x0,
           (int)c.y0, (int)c.x1, (int)c.y1, (int)t->vscroll_width, (int)t->hscroll_height);
  check(c.x1 == o.x1 && c.y0 == o.y0 && c.x1 - c.x0 == t->vscroll_width &&
            c.y1 - c.y0 == t->hscroll_height, what);

  /* What the pointer is over. */
  (void)wimp_win_at(c.x1 - 2, c.y0 + 2, &icon);
  snprintf(what, sizeof what, "Wimp_GetPointerInfo at its bottom right pixel: icon %d",
           (int)icon);
  check(icon == WINDOWICON_RESIZE, what);
  (void)wimp_win_at(c.x0, c.y1 - 2, &icon);
  snprintf(what, sizeof what, "at its top left pixel: icon %d", (int)icon);
  check(icon == WINDOWICON_RESIZE, what);
  (void)wimp_win_at(c.x0 - 2, c.y0 + 4, &icon);
  snprintf(what, sizeof what, "a pixel left of it: icon %d (the work area)", (int)icon);
  check(icon == -1, what);
  (void)wimp_win_at(c.x1 - 4, c.y1, &icon);
  snprintf(what, sizeof what, "a pixel above it: icon %d (the work area)", (int)icon);
  check(icon == -1, what);
  check(wimp_in_corner(w, c.x0, c.y0) && !wimp_in_corner(w, c.x1, c.y0) &&
            !wimp_in_corner(w, c.x0, c.y1),
        "wimp_in_corner: the box's own edges, end exclusive");

  /* Wimp_Extend 11: words 18 and 19, and no scroll bar pieces. */
  {
    int32_t b[25] = { w->handle };

    check(wimp_border_info(b) && b[18] == t->hscroll_height && b[19] == t->vscroll_width &&
              b[14] == 0 && b[15] == 0 && b[16] == 0 && b[21] == 0 && b[22] == 0 &&
              b[23] == 0 && b[3] == t->dx && b[2] == t->dy,
          "Wimp_Extend 11 gives the adjust-size icon's size, no bars, 1-pixel borders");
  }

  /* Never smaller than it: opened at 4 by 4 OS units. */
  (void)wimp_win_open(w, (int32_t[8]){ w->handle, 400, 300, 404, 304, 0, 0, -1 });
  snprintf(what, sizeof what, "opened 4 by 4: %d by %d (at least the icon and a pixel)",
           (int)(w->def.visible_x1 - w->def.visible_x0),
           (int)(w->def.visible_y1 - w->def.visible_y0));
  check(w->def.visible_x1 - w->def.visible_x0 >= t->vscroll_width - t->dx &&
            w->def.visible_y1 - w->def.visible_y0 >= t->hscroll_height - t->dy, what);

  /* No window that does not ask for all of it. */
  check(!wimp_has_corner_adjust(&make(TOPLEVEL, 0)->def),
        "without WF2_ADJUSTCORNER: none, as 5.30");
  check(!wimp_has_corner_adjust(&make(TOPLEVEL & ~(1u << 29), WF2_ADJUSTCORNER)->def),
        "without the adjust-size bit: none");
  check(!wimp_has_corner_adjust(&make((1u << 0) | (1u << 1), WF2_ADJUSTCORNER)->def),
        "an old-format window: none");
  check(!wimp_has_corner_adjust(&make(TOPLEVEL, WF2_TRUECOLOUR | WF2_NO3DBORDER |
                                                    WF2_FORCE3DBORDER | 0x10u)->def),
        "every 5.30 secondary flag but not bit 7: none");
  {
    wimp_win_t *v = make(TOPLEVEL | (1u << 28), WF2_ADJUSTCORNER);
    wimp_win_t *h = make(TOPLEVEL | (1u << 30), WF2_ADJUSTCORNER);
    wimp_box_t  vo = wimp_win_outline(v);

    check(!wimp_has_corner_adjust(&v->def) && wimp_has_adjust(&v->def) &&
              vo.x1 == 1360 + t->vscroll_width,
          "with a vertical bar: the icon at the bar's foot, as before");
    check(!wimp_has_corner_adjust(&h->def) && wimp_has_adjust(&h->def),
          "with a horizontal bar: at the bar's end, as before");
    (void)wimp_win_at(vo.x1 - 2, vo.y0 + 2, &icon);
    snprintf(what, sizeof what, "with a vertical bar, the pointer at its foot: icon %d (as before)",
             (int)icon);
    check(icon != WINDOWICON_RESIZE, what);
  }

  /* WF2_NOBORDER (bit 6): with no furniture the outline is the work area
   * exactly, and Wimp_Extend 11 says no border; with any furniture bit it
   * is ignored (Doc.Plans.WindowsSubsystem 7.3). */
  {
    wimp_win_t *n = make((1u << 1) | (1u << 4) | (1u << 31), WF2_NOBORDER | WF2_NO3DBORDER);
    wimp_win_t *nt = make(TOPLEVEL, WF2_NOBORDER);
    wimp_win_t *nold = make((1u << 1) | (1u << 4), WF2_NOBORDER);
    wimp_box_t  no = wimp_win_outline(n), nto = wimp_win_outline(nt), oo = wimp_win_outline(nold);
    int32_t     b[25] = { n->handle };

    snprintf(what, sizeof what, "WF2_NOBORDER, no furniture: outline %d,%d %d,%d is the work area",
             (int)no.x0, (int)no.y0, (int)no.x1, (int)no.y1);
    check(wimp_has_noborder(&n->def) && no.x0 == 400 && no.y0 == 300 && no.x1 == 1360 &&
              no.y1 == 924, what);
    check(wimp_border_info(b) && b[1] == 0 && b[2] == 0 && b[3] == 0 && b[4] == 0,
          "WF2_NOBORDER: Wimp_Extend 11 gives no border");
    check(!wimp_has_noborder(&nt->def) && nto.x0 == 400 - t->dx &&
              nto.y1 == 924 + t->title_height,
          "WF2_NOBORDER with a title bar: ignored, the border as before");
    check(!wimp_has_noborder(&nold->def) && oo.x0 == 400 - t->dx,
          "WF2_NOBORDER on an old-format window: ignored");
  }

  /* A WaylandServer toplevel (Doc.Plans.WindowFrames 2): made with all
   * three secondary flags, so that only its main flags change when the
   * program changes its frame.  With the Wimp's furniture it has the
   * corner adjust-size icon and the border; its flags changed to none
   * (Wimp_OpenWindow's ALF_SETFLAGS) it has neither, the outline the work
   * area; and back. */
  {
    const uint32_t own = (1u << 1) | (1u << 4) | (1u << 31);
    wimp_win_t    *w = make(TOPLEVEL, WF2_ADJUSTCORNER | WF2_NOBORDER | WF2_NO3DBORDER);
    uint32_t       framed = w->def.flags;
    wimp_box_t     o = wimp_win_outline(w);

    check(wimp_has_corner_adjust(&w->def) && !wimp_has_noborder(&w->def) && o.x0 == 400 - t->dx &&
              o.y1 == 924 + t->title_height,
          "a Wayland toplevel with the Wimp's frame: corner icon, border, title bar");
    w->def.flags = own | (framed & 0x007F0000u);
    o = wimp_win_outline(w);
    check(!wimp_has_corner_adjust(&w->def) && wimp_has_noborder(&w->def) && o.x0 == 400 &&
              o.y0 == 300 && o.x1 == 1360 && o.y1 == 924,
          "its frame changed to the program's own: no icon, no border, the work area");
    w->def.flags = framed;
    o = wimp_win_outline(w);
    check(wimp_has_corner_adjust(&w->def) && o.x0 == 400 - t->dx && o.y1 == 924 + t->title_height,
          "and back to the Wimp's frame");
  }

  /* A size drag by each edge and corner (wimp_size_drag; c.input's
   * DRAG_SIZE, Wimp_DragBox type 2 with the extended call's edge bits). */
  {
    static const struct { unsigned edges; int32_t x0, y0, x1, y1; const char *what; } cases[] = {
      { DRAG_EDGE_RIGHT | DRAG_EDGE_BOTTOM, 400, 200, 1500, 924, "bottom right (the corner icon's)" },
      { DRAG_EDGE_LEFT, 300, 300, 1360, 924, "left edge" },
      { DRAG_EDGE_RIGHT, 400, 300, 1500, 924, "right edge" },
      { DRAG_EDGE_TOP, 400, 300, 1360, 1000, "top edge" },
      { DRAG_EDGE_BOTTOM, 400, 200, 1360, 924, "bottom edge" },
      { DRAG_EDGE_LEFT | DRAG_EDGE_TOP, 300, 300, 1360, 1000, "top left corner" },
      { DRAG_EDGE_RIGHT | DRAG_EDGE_TOP, 400, 300, 1500, 1000, "top right corner" },
      { DRAG_EDGE_LEFT | DRAG_EDGE_BOTTOM, 300, 200, 1360, 924, "bottom left corner" },
    };

    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
      wimp_box_t b = { 400, 300, 1360, 924 };
      int32_t    px = (cases[i].edges & DRAG_EDGE_LEFT) != 0 ? 300 : 1500;
      int32_t    py = (cases[i].edges & DRAG_EDGE_TOP) != 0 ? 1000 : 200;

      wimp_size_drag(&b, cases[i].edges, px, py, 160, 80);
      snprintf(what, sizeof what, "size drag by the %s: %d,%d %d,%d", cases[i].what, (int)b.x0,
               (int)b.y0, (int)b.x1, (int)b.y1);
      check(b.x0 == cases[i].x0 && b.y0 == cases[i].y0 && b.x1 == cases[i].x1 &&
                b.y1 == cases[i].y1, what);
    }
    {
      wimp_box_t b = { 400, 300, 1360, 924 };

      wimp_size_drag(&b, DRAG_EDGE_LEFT | DRAG_EDGE_TOP, 2000, 0, 160, 80);
      check(b.x0 == 1360 - 160 && b.y1 == 300 + 80 && b.x1 == 1360 && b.y0 == 300,
            "dragged past the opposite edges: the smallest size, the far edges kept");
    }
  }

  printf("%s\n", failures == 0 ? "all passed" : "FAILURES");
  return failures != 0;
}
