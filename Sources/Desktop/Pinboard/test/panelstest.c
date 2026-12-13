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
/* panelstest.c: the panels' plain C on this computer (Doc.Plans.
 * PinboardPanels): the placement file with today's lines, a Panels file,
 * the declared lists' checker and layout (the Recent and Notes cards'
 * measures kept), and the registry's rules: ownership, sessions, limits,
 * a module's queue, a task gone. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pinpanels.h"
#include "fsx.h"
#include "panelfile.h"
#include "paneldecl.h"
#include "panelreg.h"

static int failed, checks;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

/* The registry's includer's. */
static int pokes;
void *pr_claim(size_t bytes) { return malloc(bytes); }
void  pr_free(void *block) { free(block); }
void  pr_yield(void) {}
void  pr_poke(void *block) { (void)block; pokes++; }

static void placement(void)
{
  static char out[4096];
  pf_place_t  p[32];
  int         n;

  /* Today's lines: Pinboard.<name>, instance 1, on the primary; x -1 not placed. */
  n = pf_places_read("| comment\n[Classic]\nNotes 1 5 6\n[Modern]\nClock 1 900 1000\nWeather 0 -1 -1\n", true, p, 32);
  CHECK(n == 2 && strcmp(p[0].type, "Pinboard.Clock") == 0 && p[0].number == 1 && p[0].on && p[0].x == 900 &&
        p[0].y == 1000 && strcmp(p[0].display, "primary") == 0 && p[0].w == PF_PREFERRED);
  CHECK(strcmp(p[1].type, "Pinboard.Weather") == 0 && !p[1].on && p[1].x == PF_NOT_PLACED);
  /* Status, before 07/12/2026. */
  n = pf_places_read("[Modern]\nStatus 1 300 400\n", true, p, 32);
  CHECK(n == 3 && strcmp(p[0].type, "Pinboard.Battery") == 0 && p[0].x == 300 && p[1].x == PF_NOT_PLACED);
  /* The panels' form, written and read back, the other style kept. */
  n = pf_places_read("[Modern]\nAcme.WorldClock 2 1 primary 10 20 400 300\nAcme.WorldClock 1 0 EDID:1234 - - - -\n",
                     true, p, 32);
  CHECK(n == 2 && p[0].number == 2 && p[0].w == 400 && p[0].h == 300 && strcmp(p[1].display, "EDID:1234") == 0 &&
        p[1].x == PF_NOT_PLACED && pf_place_find(p, n, "acme.worldclock", 1) == 1);
  (void)pf_places_write("[Classic]\nClock 1 5 6\n[Modern]\nold\n", true, p, n, out, sizeof out);
  CHECK(strstr(out, "[Classic]\nClock 1 5 6\n") != NULL && strstr(out, "old") == NULL &&
        strstr(out, "[Modern]\nAcme.WorldClock 2 1 primary 10 20 400 300\nAcme.WorldClock 1 0 EDID:1234 - - - -\n") != NULL);
  /* too small: says what it needs, and what it wrote is terminated */
  CHECK(pf_places_write(NULL, true, p, n, out, 20) > 20 && strlen(out) == 19);
}

static void panels_file(void)
{
  pf_decl_t d[4];
  char      provider[32] = "PanelDemo";
  int       n = pf_decls_read("| PanelDemo's panels\nProvider Demo\nPanel Status\nName Demo status\nKind declared\n"
                              "Tick 1s\nSize 660 200 660 120 660 600\n\nPanel Clock\nName Demo clock\nKind drawn\n"
                              "Multiple yes\nSize 320 320 160 160 660 660\nStart <PanelDemo$Dir>.!Run -panel\n"
                              "Settings no\nAccepts FFF, c85\nRate 120\n",
                              provider, sizeof provider, d, 4);

  CHECK(n == 2 && strcmp(provider, "Demo") == 0);
  CHECK(strcmp(d[0].name, "Status") == 0 && strcmp(d[0].title, "Demo status") == 0 && !d[0].drawn &&
        d[0].tick_cs == 100 && d[0].pref_h == 200 && d[0].min_h == 120 && d[0].settings && !d[0].multiple);
  CHECK(d[1].drawn && d[1].multiple && d[1].pref_w == 320 && d[1].max_w == 660 && !d[1].settings &&
        strcmp(d[1].start, "<PanelDemo$Dir>.!Run -panel") == 0 && d[1].naccepts == 2 && d[1].accepts[0] == 0xFFF &&
        d[1].accepts[1] == 0xC85 && d[1].rate == 60);
  CHECK(pf_decls_read("nothing here\n", provider, sizeof provider, d, 4) == -1);
  /* a bad size is ignored, the defaults kept */
  CHECK(pf_decls_read("Panel X\nSize 10 10 20 20 30 30\n", NULL, 0, d, 4) == 1 && d[0].pref_w == 660);
  CHECK(!pf_name_valid("a.b", 3) && !pf_name_valid("", 0) && pf_name_valid("World_Clock2", 12));
}

/* The Recent card as a declared list. */
static size_t recent(uint8_t *buf, size_t size, int rows)
{
  fsx_writer_t w;

  fsx_begin(&w, buf, size);
  fsx_put_text(&w, "title", 0, "Recent files");
  if (rows == 0) {
    fsx_open(&w, "status", 0);
    fsx_put_text(&w, "text", 0, "Nothing yet");
    fsx_close(&w);
  } else {
    fsx_open(&w, "list", 0);
    for (int i = 0; i < rows; i++) {
      char path[40];

      snprintf(path, sizeof path, "run $.Documents.File%d", i);
      fsx_open(&w, "item", 0);
      fsx_put_text(&w, "text", 0, "File");
      fsx_put_text(&w, "action", 0, path);
      fsx_close(&w);
    }
    fsx_close(&w);
  }
  return fsx_end(&w);
}

typedef struct {
  int     n;
  int32_t top[16];
  int     kind[16];
} seen_t;

static bool see(const pd_band_t *b, void *context)
{
  seen_t *s = context;

  if (s->n < 16) {
    s->top[s->n] = b->top;
    s->kind[s->n] = b->kind;
    s->n++;
  }
  return true;
}

static void declared(void)
{
  static uint8_t buf[PINPANEL_LIST_MAX + 64], pixels[2400];
  size_t         size = recent(buf, sizeof buf, 5);
  seen_t         s;
  pd_band_t      b;
  char           t[64];
  fsx_writer_t   w;

  CHECK(pd_check(buf, size) == 0);
  memset(&s, 0, sizeof s);
  /* Recent's rows: baselines 104, 144 ... down (band tops 80, 120 ...),
   * as c.widgets drew them, so the card is the same. */
  CHECK(pd_layout(buf, 596, see, &s) == 80 + 5 * 40 + PD_FOOT);
  CHECK(s.n == 5 && s.top[0] == 80 && s.top[4] == 240 && s.kind[0] == PD_ITEM);
  /* c.widgets' click: row (top - 80 - y) / 40, here 300 - 80 - 165 = 55 from the top band, row 1 */
  CHECK(pd_band_at(buf, 596, 135, &b) && b.kind == PD_ITEM && b.index == 1);
  pd_get(&b.entry, "action", t, sizeof t);
  CHECK(strcmp(t, "run $.Documents.File1") == 0);
  CHECK(!pd_band_at(buf, 596, 40, &b));
  pd_title(buf, t, sizeof t);
  CHECK(strcmp(t, "Recent files") == 0);
  size = recent(buf, sizeof buf, 0);
  memset(&s, 0, sizeof s);
  (void)pd_layout(buf, 596, see, &s);
  CHECK(s.n == 1 && s.kind[0] == PD_STATUS && s.top[0] == 80);

  /* Notes: a text of lines 36 apart, a top-level action. */
  fsx_begin(&w, buf, sizeof buf);
  fsx_put_text(&w, "title", 0, "Notes");
  fsx_put_text(&w, "action", 0, "event open");
  fsx_open(&w, "text", 0);
  fsx_put_text(&w, "text", 0, "one\ntwo\nthree");
  fsx_close(&w);
  size = fsx_end(&w);
  CHECK(pd_check(buf, size) == 0 && pd_action(buf, t, sizeof t) && strcmp(t, "event open") == 0);
  memset(&s, 0, sizeof s);
  (void)pd_layout(buf, 596, see, &s);
  CHECK(s.n == 3 && s.top[1] == 116 && s.top[2] == 152);
  {
    fsx_entry_t e;
    char        line[32];

    CHECK(fsx_find(buf, "text", &e) && pd_text_line(&e, 2, line, sizeof line) && strcmp(line, "three") == 0 &&
          !pd_text_line(&e, 3, line, sizeof line));
  }

  /* Refused: not a list, a bad id, an image too big or whose pixels do
   * not match, a gauge out of range, bad UTF-8, too many elements. */
  CHECK(pd_check("nonsense here!!!", 16) == PinPanel_ErrBadList);
  fsx_begin(&w, buf, sizeof buf);
  fsx_open(&w, "row", 0);
  fsx_put_text(&w, "id", 0, "an-id-that-is-much-longer-than-thirty-one");
  fsx_close(&w);
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrBadList);
  fsx_begin(&w, buf, sizeof buf);
  fsx_open(&w, "image", 0);
  fsx_put_int(&w, "width", 0, 300);
  fsx_put_int(&w, "height", 0, 2);
  fsx_put(&w, "pixels", FSX_BLOB, 0, pixels, 2400);
  fsx_close(&w);
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrTooBig);
  fsx_begin(&w, buf, sizeof buf);
  fsx_open(&w, "image", 0);
  fsx_put_int(&w, "width", 0, 2);
  fsx_put_int(&w, "height", 0, 2);
  fsx_put(&w, "pixels", FSX_BLOB, 0, pixels, 12);
  fsx_close(&w);
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrBadList);
  fsx_begin(&w, buf, sizeof buf);
  fsx_open(&w, "gauge", 0);
  fsx_put_int(&w, "level", 0, 1001);
  fsx_close(&w);
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrBadList);
  fsx_begin(&w, buf, sizeof buf);
  fsx_put_text(&w, "title", 0, "bad \xC0\x80 text");
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrBadList);
  fsx_begin(&w, buf, sizeof buf);
  for (int i = 0; i < PINPANEL_ELEMENTS_MAX + 1; i++) {
    fsx_open(&w, "separator", 0);
    fsx_close(&w);
  }
  CHECK(pd_check(buf, fsx_end(&w)) == PinPanel_ErrTooBig);
  /* ring gauges side by side, four to a line */
  fsx_begin(&w, buf, sizeof buf);
  for (int i = 0; i < 5; i++) {
    fsx_open(&w, "gauge", 0);
    fsx_put_text(&w, "style", 0, "ring");
    fsx_put_int(&w, "level", 0, 500);
    fsx_close(&w);
  }
  fsx_open(&w, "status", 0);
  fsx_put_text(&w, "text", 0, "Updated");
  fsx_close(&w);
  size = fsx_end(&w);
  CHECK(pd_check(buf, size) == 0);
  memset(&s, 0, sizeof s);
  CHECK(pd_layout(buf, 596, see, &s) == 80 + 280 + 40 + PD_FOOT);
  CHECK(s.n == 6 && s.top[3] == 80 && s.top[4] == 220 && s.top[5] == 360);
  /* an unknown element (a later version's) is skipped, not refused */
  fsx_begin(&w, buf, sizeof buf);
  fsx_open(&w, "hologram", 0);
  fsx_close(&w);
  CHECK(pd_check(buf, fsx_end(&w)) == 0);
}

static void registry(void)
{
  static pb_reg_t r;
  static uint8_t  buf[4096];
  int             s1, s2;
  pr_caller_t     pinboard = { &s1, 1, false, true }, task = { &s1, 77, false, false },
                  other = { &s1, 78, false, false }, there = { &s2, 77, false, false },
                  module = { NULL, 0, true, false };
  int32_t         clock, demo, demo2, mod, inst, inst2, minst, next;
  pinpanel_info_t info;
  uint32_t        serial;
  int             count;
  pf_decl_t       d;

  pr_init(&r);
  /* the Pinboard's own */
  CHECK(pr_register(&r, &pinboard, PINPANEL_REG_INPROC | PINPANEL_REG_DRAWN, "Clock", "Pinboard", NULL, NULL,
                    &clock) == 0);
  CHECK(pr_register(&r, &task, PINPANEL_REG_INPROC, "Fake", "Pinboard", NULL, NULL, &demo) ==
        PinPanel_ErrBadHandle);
  /* a second session's Pinboard registers its own too */
  {
    pr_caller_t pinboard2 = { &s2, 2, false, true };
    int32_t     again;

    CHECK(pr_register(&r, &pinboard2, PINPANEL_REG_INPROC | PINPANEL_REG_DRAWN, "Clock", "Pinboard", NULL, NULL,
                      &again) == 0 && again == clock);
  }
  /* a task's, in its session only */
  CHECK(pr_register(&r, &task, 0, "Status", "Demo", NULL, NULL, &demo) == 0);
  CHECK(pr_register(&r, &task, 0, "Bad.Name", "Demo", NULL, NULL, &demo2) == PinPanel_ErrBadName);
  CHECK(pr_register(&r, &other, 0, "Status", "Demo", NULL, NULL, &demo2) == PinPanel_ErrExists);
  CHECK(pr_type_find(&r, &s1, "demo.status") == pr_type_index(&r, demo) && pr_type_find(&r, &s2, "Demo.Status") < 0);
  /* a module's: declared only */
  CHECK(pr_register(&r, &module, PINPANEL_REG_DRAWN, "Disc", "DiscMon", NULL, NULL, &mod) ==
        PinPanel_ErrModuleDrawn);
  CHECK(pr_register(&r, &module, 0, "Disc", "DiscMon", NULL, NULL, &mod) == 0);
  CHECK(pr_type_find(&r, &s2, "DiscMon.Disc") >= 0);

  /* instances: one of a type without Multiple */
  CHECK(pr_open(&r, &s1, pr_type_index(&r, demo), 0, true, &inst) == 0);
  CHECK(pr_open(&r, &s1, pr_type_index(&r, demo), 0, true, &inst2) == PinPanel_ErrNotMultiple);
  CHECK(pr_open(&r, &s2, pr_type_index(&r, demo), 0, true, &inst2) == PinPanel_ErrBadHandle);
  /* updates: only by the owner, checked, four a second */
  size_t size = recent(buf, sizeof buf, 3);
  CHECK(pr_update(&r, &other, inst, buf, size, 1000) == PinPanel_ErrBadHandle);
  CHECK(pr_update(&r, &there, inst, buf, size, 1000) == PinPanel_ErrBadHandle);
  CHECK(pr_update(&r, &task, inst, "garbage", 7, 1000) == PinPanel_ErrBadList);
  for (int i = 0; i < 4; i++)
    CHECK(pr_update(&r, &task, inst, buf, size, 1000 + (uint32_t)i * 10) == 0);
  CHECK(pr_update(&r, &task, inst, buf, size, 1050) == PinPanel_ErrTooFast);
  CHECK(pr_update(&r, &task, inst, buf, size, 1101) == 0);
  {
    static uint8_t got[PINPANEL_LIST_MAX];

    CHECK(pr_content(&r, pr_inst_index(&r, inst), got, sizeof got, &serial) == size && serial == 5 &&
          memcmp(got, buf, size) == 0);
  }
  /* a drawn type's instance takes no list */
  CHECK(pr_open(&r, &s1, pr_type_index(&r, clock), 0, true, &inst2) == 0);
  CHECK(pr_update(&r, &pinboard, inst2, buf, size, 5000) == PinPanel_ErrNotDeclared);

  /* enumerating: types the session sees, then its instances */
  count = 0;
  for (int32_t c = 0; pr_enumerate(&r, &s1, 0, c, &info, &next) == 0 && next >= 0; c = next)
    count++;
  CHECK(count == 3);
  count = 0;
  for (int32_t c = 0; pr_enumerate(&r, &s2, 0, c, &info, &next) == 0 && next >= 0; c = next)
    count++;
  CHECK(count == 2);                       /* not session 1's task's */
  CHECK(pr_enumerate(&r, &s1, 1, 0, &info, &next) == 0 && next > 0 && info.handle == inst &&
        (info.flags & PINPANEL_INFO_ON) != 0 && strcmp(info.type_name, "Demo.Status") == 0 && info.number == 1);

  /* a module's instance and queue */
  CHECK(pr_open(&r, &s2, pr_type_index(&r, mod), 0, true, &minst) == 0);
  {
    uint8_t rec[PINPANEL_EV_SIZE];
    uint8_t out[PINPANEL_EV_SIZE * 20];

    for (int i = 0; i < 20; i++) {
      memset(rec, i, sizeof rec);
      pr_post(&r, pr_type_index(&r, mod), rec);
    }
    CHECK(pr_events(&r, &task, mod, out, sizeof out, &count) == PinPanel_ErrBadHandle);
    CHECK(pr_events(&r, &module, mod, out, PINPANEL_EV_SIZE * 3, &count) == 0 && count == 3 && out[0] == 4);
    CHECK(pr_events(&r, &module, mod, out, sizeof out, &count) == 0 && count == 13 &&
          out[12 * PINPANEL_EV_SIZE] == 19);
  }
  CHECK(pr_update(&r, &module, minst, buf, size, 9000) == 0);

  /* the task gone: its type not running, its card stopped; registered
   * again, running and the card back */
  pr_task_gone(&r, &s1, 77);
  CHECK((r.inst[pr_inst_index(&r, inst)].flags & PRI_STOPPED) != 0 &&
        (r.type[pr_type_index(&r, demo)].flags & PRT_RUNNING) == 0);
  CHECK(pr_update(&r, &task, inst, buf, size, 20000) == PinPanel_ErrBadHandle);
  CHECK(pr_register(&r, &task, 0, "Status", "Demo", NULL, NULL, &demo2) == 0 && demo2 == demo);
  CHECK((r.inst[pr_inst_index(&r, inst)].flags & PRI_STOPPED) == 0);
  /* deregistered with no instance and no file: gone */
  CHECK(pr_register(&r, &task, 0, "Spare", "Demo", NULL, NULL, &demo2) == 0);
  CHECK(pr_deregister(&r, &other, demo2) == PinPanel_ErrBadHandle && pr_deregister(&r, &task, demo2) == 0);
  CHECK(pr_type_index(&r, demo2) < 0);

  /* known from a Panels file before it runs: every session sees it, and
   * registering takes it over */
  memset(&d, 0, sizeof d);
  (void)pf_decls_read("Panel WorldClock\nName World clock\nKind drawn\nMultiple yes\n", NULL, 0, &d, 1);
  CHECK(pr_known(&r, "Acme", &d, "ADFS::HardDisc4.$.Apps.!WorldClock.Panels") == 0);
  CHECK(pr_type_find(&r, &s2, "Acme.WorldClock") >= 0);
  {
    int k = pr_type_find(&r, &s2, "Acme.WorldClock");

    CHECK(pr_open(&r, &s2, k, 0, true, &inst2) == 0 && (r.inst[pr_inst_index(&r, inst2)].flags & PRI_STOPPED) != 0);
    CHECK(pr_open(&r, &s2, k, 0, true, &inst2) == 0 && r.inst[pr_inst_index(&r, inst2)].number == 2);
    CHECK(pr_register(&r, &there, PINPANEL_REG_DRAWN, "WorldClock", "Acme", NULL, NULL, &demo2) == 0 &&
          pr_type_index(&r, demo2) == k && strcmp(r.type[k].decl.title, "World clock") == 0 &&
          (r.inst[pr_inst_index(&r, inst2)].flags & PRI_STOPPED) == 0 && r.type[k].block == NULL);
  }
  /* limits: 32 instances of one provider, 64 in a session */
  {
    int k = pr_type_find(&r, &s2, "Acme.WorldClock"), made = 2;
    uint32_t e = 0;

    while ((e = pr_open(&r, &s2, k, 0, true, &inst2)) == 0)
      made++;
    CHECK(e == PinPanel_ErrTooMany && made == PINPANEL_INSTANCES_PER);
  }
  /* closing: off, kept */
  CHECK(pr_close(&r, &s2, inst) == PinPanel_ErrBadHandle && pr_close(&r, &s1, inst) == 0 &&
        (r.inst[pr_inst_index(&r, inst)].flags & (PRI_USED | PRI_ON)) == PRI_USED);
  CHECK(pokes > 0);
}

int main(void)
{
  placement();
  panels_file();
  declared();
  registry();
  printf("panelstest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
