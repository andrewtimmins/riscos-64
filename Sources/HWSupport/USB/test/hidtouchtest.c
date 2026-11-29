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

/* hidtouchtest: c.hidtouch on the host.  A Precision Touchpad descriptor
 * of two fingers a report (hybrid), parsed; the Input Mode report made;
 * then gestures: taps of one, two and three fingers, a move with
 * acceleration, two-finger scrolling, a click of the pad with one and two
 * fingers, a palm left out, and the Pinebook Pro's own descriptor as the
 * board logged it (truncated lines: it must not be misread). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hidtouch.h"

/* The settings these checks were written against: speed 5 (12 counts a
 * mm), the jitter filter and smoothing off, the touch-down settle on.  The
 * shipped defaults (Andy's Pinebook Pro settings, 29/11/2026) are checked on
 * their own in main. */
static hidtouch_settings_t base(void)
{
  hidtouch_settings_t s = HIDTOUCH_SETTINGS_DEFAULT;

  s.speed = 5;
  s.jitter = false;
  s.smooth = false;
  s.settle = true;
  return s;
}

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  }
}

/* Report 3: per finger a byte (confidence bit 0, tip bit 1), the contact
 * identifier, X and Y (16 bits, 0 to 4095 over 100 by 60 mm); then scan
 * time (16 bits, 100 us), contact count (8 bits), the button (1 bit).
 * Report 4, a feature: Input Mode (8 bits). */
#define FINGER \
  0x05, 0x0D, 0x09, 0x22, 0xA1, 0x02, \
  0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x09, 0x47, 0x81, 0x02, \
  0x09, 0x42, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, \
  0x75, 0x08, 0x95, 0x01, 0x25, 0x0F, 0x09, 0x51, 0x81, 0x02, \
  0x05, 0x01, 0x15, 0x00, 0x26, 0xFF, 0x0F, 0x75, 0x10, 0x55, 0x0E, 0x65, 0x11, \
  0x35, 0x00, 0x46, 0xE8, 0x03, 0x09, 0x30, 0x81, 0x02, \
  0x46, 0x58, 0x02, 0x09, 0x31, 0x81, 0x02, \
  0xC0

static const uint8_t ptp[] = {
  0x05, 0x0D, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x03,
  FINGER, FINGER,
  0x05, 0x0D, 0x55, 0x0C, 0x66, 0x01, 0x10, 0x47, 0xFF, 0xFF, 0x00, 0x00,
  0x27, 0xFF, 0xFF, 0x00, 0x00, 0x75, 0x10, 0x95, 0x01, 0x09, 0x56, 0x81, 0x02,
  0x09, 0x54, 0x25, 0x7F, 0x75, 0x08, 0x81, 0x02,
  0x05, 0x09, 0x09, 0x01, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x81, 0x02,
  0x95, 0x07, 0x81, 0x03,
  0xC0,
  0x05, 0x0D, 0x09, 0x0E, 0xA1, 0x01, 0x85, 0x04, 0x09, 0x22, 0xA1, 0x02,
  0x09, 0x52, 0x15, 0x00, 0x25, 0x0A, 0x75, 0x08, 0x95, 0x01, 0xB1, 0x02, 0xC0, 0xC0
};

typedef struct {
  int  x, y;
  bool tip, conf;
  int  id;
} f_t;

static hidtouch_layout_t L;
static hidtouch_gather_t G;
static hidtouch_engine_t E;
static unsigned          scan;

/* One report of up to two fingers, count given (0 in a continuation). */
static size_t make(uint8_t *r, const f_t *f, unsigned nf, unsigned count, bool button,
                   unsigned ms)
{
  memset(r, 0, 17);
  r[0] = 3;
  for (unsigned i = 0; i < nf && i < 2; i++) {
    uint8_t *p = r + 1 + 6 * i;
    p[0] = (uint8_t)((f[i].conf ? 1 : 0) | (f[i].tip ? 2 : 0));
    p[1] = (uint8_t)f[i].id;
    p[2] = (uint8_t)f[i].x;
    p[3] = (uint8_t)(f[i].x >> 8);
    p[4] = (uint8_t)f[i].y;
    p[5] = (uint8_t)(f[i].y >> 8);
  }
  scan = ms * 10u;
  r[13] = (uint8_t)scan;
  r[14] = (uint8_t)(scan >> 8);
  r[15] = (uint8_t)count;
  r[16] = button ? 1 : 0;
  return 17;
}

/* Feeds a report; the engine's output summed into *o (events kept). */
static hidtouch_out_t last;
static int            sum_dx, sum_dy, sum_wheel;
static unsigned       presses[8], releases;

static void feed(const f_t *f, unsigned nf, unsigned count, bool button, unsigned ms)
{
  uint8_t          r[17];
  hidtouch_frame_t fr;
  size_t           n = make(r, f, nf, count, button, ms);
  static unsigned  prev;

  if (!hidtouch_gather(&G, &L, r, n, ms, &fr))
    return;
  hidtouch_engine(&E, &L, &fr, &last);
  for (unsigned i = 0; i < last.n; i++) {
    sum_dx += last.e[i].dx;
    sum_dy += last.e[i].dy;
    sum_wheel += last.e[i].wheel;
    if (last.e[i].buttons != prev) {
      if (last.e[i].buttons != 0)
        presses[last.e[i].buttons & 7]++;
      else
        releases++;
      prev = last.e[i].buttons;
    }
  }
}

/* The gesture tests' settings: the defaults without the sensitivity
 * filters, whose own tests are below (their short synthetic strokes would
 * otherwise all fall inside the touch-down settle). */
static void nofilt(hidtouch_settings_t *s)
{
  s->jitter = s->smooth = s->edge = s->settle = false;
}

static void reset(void)
{
  hidtouch_settings_t s = base();
  nofilt(&s);
  hidtouch_gather_init(&G);
  hidtouch_engine_init(&E, &s);
  sum_dx = sum_dy = sum_wheel = 0;
  memset(presses, 0, sizeof presses);
  memset(&last, 0, sizeof last);
  releases = 0;
}


/* --- the Pinebook Pro's shape: report &1E, one finger a report (hybrid),
 * the count and the button inside the finger's collection, scan time in a
 * collection of its own (the board's descriptor, 23/11/2026) --- */

static const uint8_t pbp[] = {
  0x05, 0x0D, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x1E, 0x09, 0x22, 0xA1, 0x02,
  0x15, 0x00, 0x25, 0x01, 0x09, 0x47, 0x09, 0x42, 0x95, 0x02, 0x75, 0x01, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x02, 0x25, 0x03, 0x09, 0x51, 0x81, 0x02,
  0x09, 0x54, 0x25, 0x07, 0x95, 0x01, 0x75, 0x03, 0x81, 0x02,
  0x05, 0x09, 0x09, 0x01, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x81, 0x02,
  0x05, 0x01, 0x15, 0x00, 0x26, 0x78, 0x05, 0x75, 0x10, 0x55, 0x0E, 0x65, 0x11, 0x09, 0x30,
  0x35, 0x00, 0x46, 0xE0, 0x01, 0x95, 0x01, 0x81, 0x02,
  0x26, 0x92, 0x03, 0x46, 0x40, 0x01, 0x09, 0x31, 0x81, 0x02, 0xC0,
  0xA1, 0x02, 0x55, 0x0C, 0x66, 0x01, 0x10, 0x47, 0xFF, 0xFF, 0x00, 0x00,
  0x27, 0xFF, 0xFF, 0x00, 0x00, 0x75, 0x10, 0x95, 0x01, 0x05, 0x0D, 0x09, 0x56, 0x81, 0x02,
  0xC0, 0xC0,
  0x05, 0x0D, 0x09, 0x0E, 0xA1, 0x01, 0x85, 0x22, 0x09, 0x22, 0xA1, 0x02,
  0x09, 0x52, 0x15, 0x00, 0x25, 0x0A, 0x75, 0x08, 0x95, 0x01, 0xB1, 0x02, 0xC0, 0xC0
};

static hidtouch_layout_t P;

/* One report of the Pinebook shape: one finger, count (0 in the
 * continuation), the button, X and Y, scan time. */
/* The real pad sends 0 as the scan time in every report (24/11/2026):
 * pfeed_scan_zero makes pfeed do the same. */
static bool pfeed_scan_zero;

static void pfeed(int x, int y, bool tip, int id, unsigned count, bool button, unsigned ms)
{
  uint8_t          r[8];
  hidtouch_frame_t fr;
  static unsigned  prev;
  unsigned         sc = pfeed_scan_zero ? 0u : ms * 10u;

  r[0] = 0x1E;
  r[1] = (uint8_t)(1u | (tip ? 2u : 0u) | ((unsigned)id & 3u) << 2 | (count & 7u) << 4 |
                   (button ? 0x80u : 0u));
  r[2] = (uint8_t)x;
  r[3] = (uint8_t)(x >> 8);
  r[4] = (uint8_t)y;
  r[5] = (uint8_t)(y >> 8);
  r[6] = (uint8_t)sc;
  r[7] = (uint8_t)(sc >> 8);
  if (!hidtouch_gather(&G, &P, r, 8, ms, &fr))
    return;
  hidtouch_engine(&E, &P, &fr, &last);
  for (unsigned i = 0; i < last.n; i++) {
    sum_dx += last.e[i].dx;
    sum_dy += last.e[i].dy;
    sum_wheel += last.e[i].wheel;
    if (last.e[i].buttons != prev) {
      if (last.e[i].buttons != 0)
        presses[last.e[i].buttons & 7]++;
      else
        releases++;
      prev = last.e[i].buttons;
    }
  }
}

static void reset_filtered(void);

static void pinebook(void)
{
  char what[120];
  bool held_while_moving = false;

  check(hidtouch_parse(pbp, sizeof pbp, &P), "the Pinebook shape is a touchpad");
  check(P.report_id == 0x1E && P.fingers == 1 && P.report_bytes == 8,
        "report &1E, one finger, 8 bytes");
  check(P.count.size == 3 && P.count.offset == 4,
        "the contact count, inside the finger's collection, is found (bits 4 to 6)");
  check(P.button.size == 1 && P.button.offset == 7,
        "the pad's button, inside the finger's collection, is found (bit 7)");
  check(P.scan_time.size == 16 && P.scan_time.offset == 40, "the scan time is bytes 5 and 6");

  /* Two fingers, hybrid: count 2 in the first report, 0 in the second. */
  reset();
  pfeed(500, 400, true, 0, 2, false, 1000);
  pfeed(800, 400, true, 1, 0, false, 1000);
  pfeed(500, 400, true, 0, 2, false, 1040);
  pfeed(800, 400, true, 1, 0, false, 1040);
  pfeed(500, 400, false, 0, 2, false, 1090);
  pfeed(800, 400, false, 1, 0, false, 1090);
  check(presses[HIDTOUCH_MENU] == 1 && presses[HIDTOUCH_SELECT] == 0,
        "two fingers in two reports a frame tap Menu");

  /* Two fingers scrolling, hybrid. */
  reset();
  pfeed(500, 200, true, 0, 2, false, 2000);
  pfeed(800, 200, true, 1, 0, false, 2000);
  for (unsigned i = 1; i <= 10; i++) {
    int y = 200 + (int)i * 30;
    pfeed(500, y, true, 0, 2, false, 2000 + i * 10);
    pfeed(800, y, true, 1, 0, false, 2000 + i * 10);
  }
  snprintf(what, sizeof what, "two fingers moving, hybrid, turn the wheel (%d notches)", sum_wheel);
  check(sum_wheel > 0 && sum_dx == 0, what);

  /* A continuation with another frame's scan time is not taken. */
  reset();
  pfeed(500, 400, true, 0, 2, false, 3000);
  pfeed(800, 400, true, 1, 0, false, 3010);
  check(G.building.n == 1, "a continuation from another scan is not joined to the frame");

  /* The pad's button with one finger at the bottom left: Select, held
   * while the finger drags. */
  reset();
  pfeed(200, 850, true, 0, 1, false, 4000);
  pfeed(200, 850, true, 0, 1, true, 4100);
  check(presses[HIDTOUCH_SELECT] == 1, "pressing the pad (bottom left) with one finger: Select");
  for (unsigned i = 1; i <= 5; i++) {
    pfeed(200 + (int)i * 30, 850, true, 0, 1, true, 4100 + i * 10);
    for (unsigned k = 0; k < last.n; k++)
      if (last.e[k].dx != 0 && last.e[k].buttons == HIDTOUCH_SELECT)
        held_while_moving = true;
  }
  check(held_while_moving && releases == 0, "dragging with it pressed moves with Select held");
  pfeed(350, 850, true, 0, 1, false, 4300);
  check(releases == 1, "letting the pad go releases Select");

  /* A tap and its bounce: no second click. */
  reset();
  pfeed(500, 400, true, 0, 1, false, 5000);
  pfeed(500, 400, false, 0, 1, false, 5080);
  pfeed(500, 400, true, 0, 1, false, 5110);      /* 30 ms after: a bounce */
  pfeed(500, 400, false, 0, 1, false, 5140);
  check(presses[HIDTOUCH_SELECT] == 1 && releases == 1, "a tap's bounce is not another click");

  /* A tap, then down again 150 ms later and moved: tap-and-drag. */
  reset();
  pfeed(500, 400, true, 0, 1, false, 6000);
  pfeed(500, 400, false, 0, 1, false, 6080);
  pfeed(500, 400, true, 0, 1, false, 6230);
  check(presses[HIDTOUCH_SELECT] == 1, "the re-touch alone presses nothing yet");
  pfeed(520, 400, true, 0, 1, false, 6240);       /* under 1.5 mm */
  check(presses[HIDTOUCH_SELECT] == 1, "nor a small movement");
  for (unsigned i = 1; i <= 5; i++)
    pfeed(520 + (int)i * 20, 400, true, 0, 1, false, 6240 + i * 10);
  check(presses[HIDTOUCH_SELECT] == 2, "moving it on presses Select for the drag");
  pfeed(620, 400, false, 0, 1, false, 6400);
  check(releases == 2, "and lifting ends the drag");

  /* A tap, then a second still tap 150 ms later: a double-click. */
  reset();
  pfeed(500, 400, true, 0, 1, false, 7000);
  pfeed(500, 400, false, 0, 1, false, 7080);
  pfeed(500, 400, true, 0, 1, false, 7230);
  pfeed(500, 400, false, 0, 1, false, 7300);
  check(presses[HIDTOUCH_SELECT] == 2 && releases == 2, "two still taps are a double-click");

  /* A brush: down for 15 ms. */
  reset();
  pfeed(500, 400, true, 0, 1, false, 8000);
  pfeed(500, 400, false, 0, 1, false, 8015);
  check(presses[HIDTOUCH_SELECT] == 0, "a brush of 15 ms is not a tap");

  /* As the real pad: no scan time.  Every frame's time was its first's,
   * so no rule by time ever fired, and a finger held still where it
   * landed moved the pointer (24/11/2026, replayed from the board). */
  pfeed_scan_zero = true;
  reset_filtered();
  E.set.settle = false;
  for (unsigned i = 0; i <= 10; i++)
    pfeed(300 + (int)i * 20, 400, true, 0, 1, false, 20000 + i * 10);
  pfeed(500, 400, false, 0, 1, false, 20110);
  sum_dx = sum_dy = 0;
  for (unsigned i = 0; i <= 10; i++)
    pfeed(1100, 700, true, 0, 1, false, 20400 + i * 10);
  snprintf(what, sizeof what, "with no scan time, a finger landing elsewhere does not move the "
           "pointer (moved %d, %d)", sum_dx, sum_dy);
  check(sum_dx == 0 && sum_dy == 0, what);
  reset_filtered();
  for (unsigned i = 0; i <= 10; i++)
    pfeed(300 + (int)i * 20, 400, true, 0, 1, false, 21000 + i * 10);
  sum_dx = 0;
  for (unsigned i = 1; i <= 10; i++)
    pfeed(500 + (int)i * 20, 400, true, 0, 1, false, 21100 + i * 10);
  check(sum_dx > 0, "with no scan time and the settle on, the pointer still moves");
  pfeed_scan_zero = false;

  /* With the default filters: a stroke, a lift (one empty report, then the
   * pad says nothing), and a finger landing elsewhere half a second later
   * and held still.  The pointer must not move at the landing (24/11/2026:
   * the lifted finger's slot, smoothing history and all, was taken over by
   * the new one, and the pointer jumped toward where the new one landed). */
  reset_filtered();
  for (unsigned i = 0; i <= 10; i++)
    pfeed(300 + (int)i * 20, 400, true, 0, 1, false, 9000 + i * 10);
  pfeed(500, 400, false, 0, 1, false, 9110);
  sum_dx = sum_dy = 0;
  for (unsigned i = 0; i <= 10; i++)
    pfeed(1100, 700, true, 0, 1, false, 9700 + i * 10);
  snprintf(what, sizeof what, "a finger landing elsewhere after a lift does not move the pointer "
           "(moved %d, %d)", sum_dx, sum_dy);
  check(sum_dx == 0 && sum_dy == 0, what);
  /* And where the pad says nothing at all at the lift, only falls quiet. */
  reset_filtered();
  for (unsigned i = 0; i <= 10; i++)
    pfeed(300 + (int)i * 20, 400, true, 0, 1, false, 10000 + i * 10);
  sum_dx = sum_dy = 0;
  for (unsigned i = 0; i <= 10; i++)
    pfeed(1100, 700, true, 0, 1, false, 10700 + i * 10);
  snprintf(what, sizeof what, "nor after the pad falls quiet without saying the finger lifted "
           "(moved %d, %d)", sum_dx, sum_dy);
  check(sum_dx == 0 && sum_dy == 0, what);
}

/* A frame straight to the engine (the filter tests: pressure and size,
 * which the test descriptor's report has no room for), with layout lay. */
static void feedc(const hidtouch_layout_t *lay, const hidtouch_contact_t *c, unsigned n, bool button,
                  unsigned ms)
{
  hidtouch_frame_t fr;
  static unsigned  prev;

  memset(&fr, 0, sizeof fr);
  for (unsigned i = 0; i < n; i++)
    fr.c[i] = c[i];
  fr.n = n;
  fr.button = button;
  fr.time_ms = ms;
  hidtouch_engine(&E, lay, &fr, &last);
  for (unsigned i = 0; i < last.n; i++) {
    sum_dx += last.e[i].dx;
    sum_dy += last.e[i].dy;
    sum_wheel += last.e[i].wheel;
    if (last.e[i].buttons != prev) {
      if (last.e[i].buttons != 0)
        presses[last.e[i].buttons & 7]++;
      else
        releases++;
      prev = last.e[i].buttons;
    }
  }
}

static hidtouch_contact_t con(int32_t x, int32_t y, uint8_t id)
{
  hidtouch_contact_t c = { id, true, true, x, y, -1, -1, -1 };
  return c;
}

static void reset_filtered(void)
{
  hidtouch_settings_t s = base();
  hidtouch_gather_init(&G);
  hidtouch_engine_init(&E, &s);
  sum_dx = sum_dy = sum_wheel = 0;
  memset(presses, 0, sizeof presses);
  releases = 0;
}

/* --- tracking (29/11/2026): the Pinebook Pro's pad as the board logged it,
 * a report every 7 or 8 ms, scan time 0, slow movement in steps --- */

/* One finger's stroke on the Pinebook shape: n frames of (dx, dy) units
 * each, every step_a/step_b ms by turns; the pointer's movement in each
 * frame into per[] (if given). */
static void stroke(int *x, int *y, unsigned *ms, unsigned n, int dx, int dy, unsigned step_a,
                   unsigned step_b, int *per)
{
  for (unsigned i = 0; i < n; i++) {
    int before = sum_dx;
    *x += dx;
    *y += dy;
    *ms += (i & 1u) ? step_b : step_a;
    pfeed(*x, *y, true, 0, 1, false, *ms);
    if (per != NULL)
      per[i] = sum_dx - before;
  }
}

static void tracking(void)
{
  char                what[160];
  hidtouch_settings_t s;
  int                 x, y, per[40];
  unsigned            ms;

  pfeed_scan_zero = true;
  check(hidtouch_parse(pbp, sizeof pbp, &P), "the Pinebook shape again");
  check(P.width_mm100 == 4800 && P.height_mm100 == 3200, "its descriptor says 48 by 32 mm");
  check(hidtouch_quirk(&P, 0x258A, 0x001E) && P.width_mm100 == 9333 && P.height_mm100 == 6093,
        "the Pinebook Pro's pad put right: 1400 by 914 at 15 units a mm, 93 by 61 mm");
  {
    hidtouch_layout_t q = P;
    check(!hidtouch_quirk(&q, 0x1234, 0x5678) && q.width_mm100 == 9333, "another pad is left alone");
  }

  /* A steady finger at 20 units a frame (about 170 mm/s), the frames 7 and
   * 8 ms apart by turns: each frame's movement much the same once the
   * speed is known, not swinging with the frame's length.  On the
   * centisecond clock the frames were 0 or 10 ms apart and the movement
   * swung between one and three times as far. */
  s = base();
  nofilt(&s);
  reset();
  hidtouch_engine_init(&E, &s);
  x = 200, y = 400, ms = 50000;
  pfeed(x, y, true, 0, 1, false, ms);
  stroke(&x, &y, &ms, 30, 20, 0, 7, 8, per);
  {
    int lo = per[10], hi = per[10];
    for (unsigned i = 10; i < 30; i++) {
      if (per[i] < lo) lo = per[i];
      if (per[i] > hi) hi = per[i];
    }
    snprintf(what, sizeof what, "a steady finger, frames 7 and 8 ms apart: each frame %d to %d counts", lo, hi);
    check(lo > 0 && hi - lo <= lo / 5 + 1, what);
  }
  pfeed(x, y, false, 0, 1, false, ms + 8);

  /* The same frames stamped as the old clock did (0, 10, 20 ms apart)
   * still move the pointer evenly: the speed is over 60 ms, not a frame. */
  reset();
  hidtouch_engine_init(&E, &s);
  x = 200, y = 400, ms = 60000;
  pfeed(x, y, true, 0, 1, false, ms);
  stroke(&x, &y, &ms, 30, 20, 0, 0, 10, per);
  {
    int lo = per[10], hi = per[10];
    for (unsigned i = 10; i < 30; i++) {
      if (per[i] < lo) lo = per[i];
      if (per[i] > hi) hi = per[i];
    }
    snprintf(what, sizeof what, "the same on a coarse clock: each frame %d to %d counts", lo, hi);
    check(lo > 0 && hi - lo <= lo / 3 + 1, what);
  }
  pfeed(x, y, false, 0, 1, false, ms + 8);

  /* Slow, one unit a frame (about 9 mm/s): 150 units is 10 mm, which at
   * speed 5 (12 counts a mm, no acceleration) is 120 counts; nothing lost
   * to rounding a frame at a time. */
  reset();
  hidtouch_engine_init(&E, &s);
  x = 200, y = 400, ms = 70000;
  pfeed(x, y, true, 0, 1, false, ms);
  stroke(&x, &y, &ms, 150, 1, 0, 7, 8, NULL);
  snprintf(what, sizeof what, "a slow finger, 1 unit a frame for 10 mm: %d counts (120)", sum_dx);
  check(sum_dx >= 118 && sum_dx <= 121, what);
  pfeed(x, y, false, 0, 1, false, ms + 8);

  /* Faster goes further: 10 mm at 20 units a frame against the same 10 mm
   * slowly, up to three times as far. */
  {
    int slow = sum_dx;
    reset();
    hidtouch_engine_init(&E, &s);
    x = 200, y = 400, ms = 80000;
    pfeed(x, y, true, 0, 1, false, ms);
    stroke(&x, &y, &ms, 15, 10, 0, 7, 8, NULL);
    stroke(&x, &y, &ms, 15, 0, 0, 7, 8, NULL);
    snprintf(what, sizeof what, "10 mm at 10 units a frame goes %d counts, slowly %d", sum_dx, slow);
    check(sum_dx > slow * 3 / 2 && sum_dx <= slow * 3, what);
    pfeed(x, y, false, 0, 1, false, ms + 8);
  }

  /* The pad's slow movement, steps of 3 units with frames of none between
   * (the board's log): with the dead band and smoothing on (Andy's
   * settings), the pointer still moves, nearly the whole way, and in more
   * than one step a pad step once smoothed. */
  s = base();
  s.jitter = s.smooth = true;
  s.settle = s.edge = false;
  reset();
  hidtouch_engine_init(&E, &s);
  x = 400, y = 400, ms = 90000;
  pfeed(x, y, true, 0, 1, false, ms);
  {
    unsigned moves = 0;
    for (unsigned i = 0; i < 40; i++) {
      int before = sum_dx;
      if (i % 3 == 0)
        x += 3;
      ms += (i & 1u) ? 8 : 7;
      pfeed(x, y, true, 0, 1, false, ms);
      if (sum_dx != before)
        moves++;
    }
    for (unsigned i = 0; i < 6; i++) {
      ms += 8;
      pfeed(x, y, true, 0, 1, false, ms);
    }
    /* 42 units = 2.8 mm = 33.6 counts, less the 0.2 mm dead band (2.4). */
    snprintf(what, sizeof what, "slow steps through the dead band and smoothing: %d counts in %u moves",
             sum_dx, moves);
    check(sum_dx >= 28 && sum_dx <= 34 && moves > 14, what);
  }
  pfeed(x, y, false, 0, 1, false, ms + 8);

  /* Once moving the dead band is behind it: a finger that has passed it
   * and turns back moves the pointer back at once, with no band to cross. */
  s.smooth = false;                          /* the dead band alone */
  reset();
  hidtouch_engine_init(&E, &s);
  x = 400, y = 400, ms = 95000;
  pfeed(x, y, true, 0, 1, false, ms);
  stroke(&x, &y, &ms, 10, 2, 0, 7, 8, NULL);
  {
    int at = sum_dx;
    stroke(&x, &y, &ms, 2, -2, 0, 7, 8, NULL);
    snprintf(what, sizeof what, "a moving finger turning back moves the pointer back at once (%d then %d)",
             at, sum_dx);
    check(sum_dx < at, what);
  }
  pfeed(x, y, false, 0, 1, false, ms + 8);

  /* Smoothing does not hold a quick stroke back: by the stroke's end the
   * pointer has gone nearly as far as without it. */
  {
    int plain, smoothed;
    s = base();
    nofilt(&s);
    reset();
    hidtouch_engine_init(&E, &s);
    x = 200, y = 400, ms = 100000;
    pfeed(x, y, true, 0, 1, false, ms);
    stroke(&x, &y, &ms, 20, 15, 0, 7, 8, NULL);
    plain = sum_dx;
    pfeed(x, y, false, 0, 1, false, ms + 8);
    s.smooth = true;
    reset();
    hidtouch_engine_init(&E, &s);
    x = 200, y = 400, ms = 110000;
    pfeed(x, y, true, 0, 1, false, ms);
    stroke(&x, &y, &ms, 20, 15, 0, 7, 8, NULL);
    smoothed = sum_dx;
    pfeed(x, y, false, 0, 1, false, ms + 8);
    snprintf(what, sizeof what, "a quick stroke smoothed goes %d counts by its end, unsmoothed %d",
             smoothed, plain);
    check(smoothed * 100 >= plain * 95, what);
  }
  pfeed_scan_zero = false;
}

int main(void)
{
  uint8_t mode[8];
  char    what[120];

  /* --- the descriptor --- */
  check(hidtouch_parse(ptp, sizeof ptp, &L), "a Precision Touchpad descriptor is a touchpad");
  check(L.numbered && L.report_id == 3, "its fingers are in report 3");
  check(L.fingers == 2, "two fingers a report");
  check(L.report_bytes == 17, "report 3 is 17 bytes with its ID");
  check(L.finger[0].tip.offset == 1 && L.finger[0].confidence.offset == 0,
        "confidence bit 0, tip bit 1 of the first byte");
  check(L.finger[0].id.offset == 8 && L.finger[0].id.size == 8, "the contact identifier is byte 1");
  check(L.finger[0].x.offset == 16 && L.finger[0].x.size == 16, "X is bytes 2 and 3");
  check(L.finger[1].x.offset == 64, "the second finger's X is bytes 8 and 9");
  check(L.scan_time.offset == 96 && L.count.offset == 112 && L.button.offset == 120,
        "scan time, contact count and the button after the fingers");
  check(L.width_mm100 == 10000 && L.height_mm100 == 6000, "the pad is 100 by 60 mm");
  check(L.mode_found && L.mode_id == 4 && L.mode_bytes == 2, "Input Mode is report 4, 2 bytes");
  check(hidtouch_mode_report(&L, mode, sizeof mode) == 2 && mode[0] == 4 && mode[1] == 3,
        "the Input Mode report sets 3, touchpad");
  {
    hidtouch_settings_t d = HIDTOUCH_SETTINGS_DEFAULT;
    check(d.speed == 6 && d.jitter && d.smooth && !d.settle && d.tap && d.tapdrag &&
          d.tap2_menu && d.tap3_adjust && d.zones && d.scroll && !d.natural && d.palm && d.edge,
          "the shipped defaults are Andy's Pinebook Pro settings (speed 6; jitter, smoothing on; settle off)");
  }


  /* --- taps --- */
  {
    f_t a = { 2000, 2000, true, true, 1 }, b = { 2600, 2000, true, true, 2 },
        c = { 3000, 2000, true, true, 3 };
    f_t a0 = a, b0 = b, c0 = c;
    f_t two[2];

    a0.tip = b0.tip = c0.tip = false;

    reset();
    feed(&a, 1, 1, false, 1000);
    feed(&a, 1, 1, false, 1040);
    feed(&a0, 1, 1, false, 1100);
    check(presses[HIDTOUCH_SELECT] == 1 && releases == 1, "a one-finger tap clicks Select");
    check(last.gesture == HIDTOUCH_G_TAP1, "and is said to be a one-finger tap");

    reset();
    two[0] = a; two[1] = b;
    feed(two, 2, 2, false, 2000);
    feed(two, 2, 2, false, 2050);
    two[0] = a0; two[1] = b0;
    feed(two, 2, 2, false, 2120);
    check(presses[HIDTOUCH_MENU] == 1 && releases == 1, "a two-finger tap clicks Menu");

    reset();
    /* Three fingers: hybrid, two in the first report and one in the next. */
    two[0] = a; two[1] = b;
    feed(two, 2, 3, false, 3000);
    feed(&c, 1, 0, false, 3000);
    two[0] = a; two[1] = b;
    feed(two, 2, 3, false, 3050);
    feed(&c, 1, 0, false, 3050);
    two[0] = a0; two[1] = b0;
    feed(two, 2, 3, false, 3100);
    feed(&c0, 1, 0, false, 3100);
    check(presses[HIDTOUCH_ADJUST] == 1 && releases == 1,
          "a three-finger tap, in two reports a frame, clicks Adjust");

    reset();
    feed(&a, 1, 1, false, 4000);
    feed(&a0, 1, 1, false, 4600);
    check(presses[HIDTOUCH_SELECT] == 0, "a long touch is not a tap");

    {
      hidtouch_settings_t off = base();
      nofilt(&off);
      off.tap = false;
      reset();
      hidtouch_engine_init(&E, &off);
      feed(&a, 1, 1, false, 5000);
      feed(&a0, 1, 1, false, 5050);
      check(presses[HIDTOUCH_SELECT] == 0, "no tap with tap to click off");
    }
  }

  /* --- moving --- */
  {
    f_t      a = { 1000, 2000, true, true, 1 };
    int      slow_dx, fast_dx;

    reset();
    feed(&a, 1, 1, false, 6000);
    for (unsigned i = 1; i <= 10; i++) {
      a.x = 1000 + (int)i * 20;               /* about 0.5 mm in 10 ms: 50 mm/s */
      feed(&a, 1, 1, false, 6000 + i * 10);
    }
    slow_dx = sum_dx;
    a.tip = false;
    feed(&a, 1, 1, false, 6120);
    snprintf(what, sizeof what, "a finger moving right moves the pointer right (%d counts)", slow_dx);
    check(slow_dx > 0 && sum_dy == 0, what);
    check(presses[HIDTOUCH_SELECT] == 0, "and lifting it after a move is not a tap");

    reset();
    a.x = 1000;
    a.tip = true;
    feed(&a, 1, 1, false, 7000);
    for (unsigned i = 1; i <= 2; i++) {
      a.x = 1000 + (int)i * 100;              /* the same 200 units in 20 ms: faster */
      feed(&a, 1, 1, false, 7000 + i * 10);
    }
    fast_dx = sum_dx;
    snprintf(what, sizeof what, "the same distance faster goes further (%d against %d counts)",
             fast_dx, slow_dx);
    check(fast_dx > slow_dx, what);

    reset();
    a.x = 1000;
    a.y = 2000;
    feed(&a, 1, 1, false, 8000);
    a.y = 2400;                               /* down the pad */
    feed(&a, 1, 1, false, 8020);
    check(sum_dy < 0, "a finger moving down the pad moves the pointer down (RISC OS's y up)");

    reset();
    a.y = 2000;
    feed(&a, 1, 1, false, 9000);
    a.conf = false;                           /* a palm */
    a.x = 3000;
    feed(&a, 1, 1, false, 9010);
    check(sum_dx == 0, "a contact the pad calls a palm does not move the pointer");
  }

  /* --- scrolling --- */
  {
    f_t two[2] = { { 1500, 1000, true, true, 1 }, { 2200, 1000, true, true, 2 } };

    reset();
    feed(two, 2, 2, false, 10000);
    for (unsigned i = 1; i <= 16; i++) {
      two[0].y = two[1].y = 1000 + (int)i * 70;   /* 16 mm down in all */
      feed(two, 2, 2, false, 10000 + i * 10);
    }
    snprintf(what, sizeof what, "two fingers 16 mm down turn the wheel about 4 notches down (%d)",
             sum_wheel);
    check(sum_wheel >= 3 && sum_wheel <= 5 && sum_dx == 0 && sum_dy == 0, what);
    two[0].tip = two[1].tip = false;
    feed(two, 2, 2, false, 10200);
    check(presses[HIDTOUCH_MENU] == 0, "and lifting them after scrolling is not a tap");
  }

  /* --- the pad's button --- */
  {
    f_t a = { 2000, 3000, true, true, 1 }, b = { 2800, 3000, true, true, 2 }, two[2];

    reset();
    feed(&a, 1, 1, false, 11000);
    feed(&a, 1, 1, true, 11100);
    check(presses[HIDTOUCH_SELECT] == 1, "pressing the pad with one finger presses Select");
    feed(&a, 1, 1, true, 11300);
    feed(&a, 1, 1, false, 11400);
    check(releases == 1, "and letting go releases it");
    a.tip = false;
    feed(&a, 1, 1, false, 11450);
    check(presses[HIDTOUCH_SELECT] == 1, "a click is not also a tap");

    reset();
    two[0] = a; two[0].tip = true; two[1] = b;
    feed(two, 2, 2, false, 12000);
    feed(two, 2, 2, true, 12100);
    feed(two, 2, 2, false, 12200);
    check(presses[HIDTOUCH_MENU] == 1 && releases == 1, "pressing with two fingers is Menu");
  }

  /* --- the settings (USB_TouchpadSettings, Configure's Mouse page) --- */
  {
    hidtouch_settings_t s;
    int32_t xmax = L.finger[0].x.lmax, ymax = L.finger[0].y.lmax;
    f_t a = { 2000, 2000, true, true, 1 }, b = { 2600, 2000, true, true, 2 }, a0, b0, two[2];

    a0 = a; b0 = b;
    a0.tip = b0.tip = false;

    s = base();
    nofilt(&s);
    s.tap2_menu = false;
    reset();
    hidtouch_engine_init(&E, &s);
    two[0] = a; two[1] = b;
    feed(two, 2, 2, false, 20000);
    two[0] = a0; two[1] = b0;
    feed(two, 2, 2, false, 20080);
    check(presses[HIDTOUCH_MENU] == 0 && releases == 0, "two-finger tap off: no Menu");

    /* Two fingers down: the wheel up with natural scrolling. */
    s = base();
    nofilt(&s);
    s.natural = true;
    reset();
    hidtouch_engine_init(&E, &s);
    {
      f_t sc[2] = { { 1500, 1000, true, true, 1 }, { 2200, 1000, true, true, 2 } };
      feed(sc, 2, 2, false, 21000);
      for (unsigned i = 1; i <= 16; i++) {
        sc[0].y = sc[1].y = 1000 + (int)i * 70;
        feed(sc, 2, 2, false, 21000 + i * 10);
      }
      snprintf(what, sizeof what, "natural scrolling turns the wheel the other way (%d)", sum_wheel);
      check(sum_wheel <= -3, what);
    }
    s.natural = false;
    s.scroll = false;
    reset();
    hidtouch_engine_init(&E, &s);
    {
      f_t sc[2] = { { 1500, 1000, true, true, 1 }, { 2200, 1000, true, true, 2 } };
      feed(sc, 2, 2, false, 22000);
      for (unsigned i = 1; i <= 10; i++) {
        sc[0].y = sc[1].y = 1000 + (int)i * 70;
        feed(sc, 2, 2, false, 22000 + i * 10);
      }
      check(sum_wheel == 0, "two-finger scrolling off: no wheel");
    }

    /* A palm moves the pointer once palm rejection is off. */
    s = base();
    nofilt(&s);
    s.palm = false;
    reset();
    hidtouch_engine_init(&E, &s);
    {
      f_t p = { 1000, 2000, true, false, 1 };
      feed(&p, 1, 1, false, 23000);
      p.x = 3000;
      feed(&p, 1, 1, false, 23010);
      check(sum_dx > 0, "palm rejection off: a low-confidence contact moves the pointer");
    }

    /* Click zones: the bottom right is Adjust, the bottom middle Menu; with
     * zones off, both are Select. */
    {
      f_t br = { xmax - xmax / 10, ymax - ymax / 20, true, true, 1 },
          bm = { xmax / 2, ymax - ymax / 20, true, true, 1 };
      reset();
      feed(&br, 1, 1, false, 24000);
      feed(&br, 1, 1, true, 24100);
      feed(&br, 1, 1, false, 24200);
      check(presses[HIDTOUCH_ADJUST] == 1, "a click at the bottom right is Adjust");
      reset();
      feed(&bm, 1, 1, false, 25000);
      feed(&bm, 1, 1, true, 25100);
      feed(&bm, 1, 1, false, 25200);
      check(presses[HIDTOUCH_MENU] == 1, "a click at the bottom middle is Menu");
      s = base();
      nofilt(&s);
      s.zones = false;
      reset();
      hidtouch_engine_init(&E, &s);
      feed(&br, 1, 1, false, 26000);
      feed(&br, 1, 1, true, 26100);
      feed(&br, 1, 1, false, 26200);
      check(presses[HIDTOUCH_SELECT] == 1 && presses[HIDTOUCH_ADJUST] == 0,
            "with click zones off, a one-finger click anywhere is Select");
    }

    /* Tap and drag: a tap, then the finger down again holds Select. */
    reset();
    feed(&a, 1, 1, false, 27000);
    feed(&a0, 1, 1, false, 27060);
    feed(&a, 1, 1, false, 27150);
    a.x += 400;
    feed(&a, 1, 1, false, 27200);
    check(presses[HIDTOUCH_SELECT] == 2 && releases == 1,
          "tap and drag: down again and moving holds Select");
    feed(&a0, 1, 1, false, 27300);
    check(releases == 2, "and lifting lets it go");
    a.x -= 400;
    s = base();
    nofilt(&s);
    s.tapdrag = false;
    reset();
    hidtouch_engine_init(&E, &s);
    feed(&a, 1, 1, false, 28000);
    feed(&a0, 1, 1, false, 28060);
    feed(&a, 1, 1, false, 28150);
    a.x += 400;
    feed(&a, 1, 1, false, 28200);
    check(presses[HIDTOUCH_SELECT] == 1, "with tap and drag off, down again does not hold Select");
    a.x -= 400;
  }

  /* --- the sensitivity filters (on by default) --- */
  {
    int32_t xm = (L.finger[0].x.lmin + L.finger[0].x.lmax) / 2;
    int32_t ym = (L.finger[0].y.lmin + L.finger[0].y.lmax) / 2;
    int32_t xs = L.finger[0].x.lmax - L.finger[0].x.lmin;
    hidtouch_contact_t c;
    unsigned ms;

    /* Stationary noise: a finger held still, its position wandering by a
     * couple of units (under 0.5 mm), moves nothing. */
    reset_filtered();
    for (ms = 30000; ms < 30400; ms += 10) {
      c = con(xm + (int32_t)((ms / 10) % 3) - 1, ym + (int32_t)((ms / 10) % 2), 1);
      feedc(&L, &c, 1, false, ms);
    }
    snprintf(what, sizeof what, "a finger held still with noise moves nothing (%d,%d)", sum_dx, sum_dy);
    check(sum_dx == 0 && sum_dy == 0, what);
    c.tip = false;
    feedc(&L, &c, 0, false, ms);
    check(presses[HIDTOUCH_SELECT] == 0, "and a long still touch is not a tap");

    /* Touch-down jump: a finger that lands and lurches 2 mm in its first
     * 20 ms, then stays, moves nothing. */
    reset_filtered();
    c = con(xm, ym, 1);
    feedc(&L, &c, 1, false, 31000);
    c.x = xm + xs / 50;                       /* 2 mm on a 100 mm pad */
    feedc(&L, &c, 1, false, 31010);
    feedc(&L, &c, 1, false, 31020);
    for (ms = 31030; ms < 31200; ms += 10)
      feedc(&L, &c, 1, false, ms);
    snprintf(what, sizeof what, "a lurch as a finger lands moves nothing (%d)", sum_dx);
    check(sum_dx == 0, what);

    /* Lift jump: a still finger that jumps 3 mm in the frame before it
     * lifts moves nothing. */
    reset_filtered();
    c = con(xm, ym, 1);
    for (ms = 32000; ms < 32200; ms += 10)
      feedc(&L, &c, 1, false, ms);
    c.x = xm + xs * 3 / 100;
    feedc(&L, &c, 1, false, 32200);
    c.tip = false;
    feedc(&L, &c, 0, false, 32210);
    snprintf(what, sizeof what, "a jump in the last frame before a lift moves nothing (%d)", sum_dx);
    check(sum_dx == 0, what);

    /* A real stroke still moves the pointer, smoothly, as far. */
    reset_filtered();
    c = con(xm - xs / 5, ym, 1);
    for (ms = 33000; ms <= 33300; ms += 10) {
      c.x = xm - xs / 5 + (int32_t)(ms - 33000) * xs / 1000 / 3;   /* 10 mm in 300 ms */
      feedc(&L, &c, 1, false, ms);
    }
    {
      int filtered = sum_dx;
      reset();
      c = con(xm - xs / 5, ym, 1);
      for (ms = 33000; ms <= 33300; ms += 10) {
        c.x = xm - xs / 5 + (int32_t)(ms - 33000) * xs / 1000 / 3;
        feedc(&L, &c, 1, false, ms);
      }
      snprintf(what, sizeof what, "a 10 mm stroke moves the pointer about as far filtered (%d against %d)",
               filtered, sum_dx);
      check(filtered > 0 && filtered * 10 >= sum_dx * 7, what);
    }

    /* A tap still taps with the filters on. */
    reset_filtered();
    c = con(xm, ym, 1);
    feedc(&L, &c, 1, false, 34000);
    feedc(&L, &c, 1, false, 34040);
    feedc(&L, &c, 1, false, 34080);
    c.tip = false;
    feedc(&L, &c, 0, false, 34100);
    check(presses[HIDTOUCH_SELECT] == 1 && releases == 1, "a tap taps with the filters on");

    /* Palm at the edge: a touch landing 1 mm from the left edge, then
     * sweeping in, is ignored; and its lift is no tap. */
    reset_filtered();
    c = con(L.finger[0].x.lmin + xs / 100, ym, 1);
    for (ms = 35000; ms < 35200; ms += 10) {
      c.x += xs / 100;
      feedc(&L, &c, 1, false, ms);
    }
    check(sum_dx == 0, "a touch landing at the left edge is ignored");
    c.tip = false;
    feedc(&L, &c, 0, false, 35200);
    reset_filtered();
    c = con(xm, L.finger[0].y.lmin + (L.finger[0].y.lmax - L.finger[0].y.lmin) / 100, 1);
    feedc(&L, &c, 1, false, 36000);
    feedc(&L, &c, 1, false, 36040);
    c.tip = false;
    feedc(&L, &c, 0, false, 36080);
    check(presses[HIDTOUCH_SELECT] == 0, "a tap landing at the top edge is ignored");
    reset_filtered();
    c = con(xm, L.finger[0].y.lmax - (L.finger[0].y.lmax - L.finger[0].y.lmin) / 100, 1);
    feedc(&L, &c, 1, false, 37000);
    feedc(&L, &c, 1, false, 37040);
    c.tip = false;
    feedc(&L, &c, 0, false, 37080);
    check(presses[HIDTOUCH_SELECT] == 1, "but one at the bottom edge (the click row) taps");

    /* Palm by size, and a tap's pressure, where the pad gives them. */
    {
      hidtouch_layout_t L2 = L;
      L2.finger[0].width.size = 8;
      L2.finger[0].pressure.size = 8;
      L2.finger[0].pressure.lmin = 0;
      L2.finger[0].pressure.lmax = 255;
      reset_filtered();
      c = con(xm, ym, 1);
      c.width = xs / 2;                       /* half the pad wide: a palm */
      for (ms = 38000; ms < 38200; ms += 10) {
        c.x += xs / 100;
        feedc(&L2, &c, 1, false, ms);
      }
      check(sum_dx == 0, "a contact half the pad wide is a palm and ignored");
      reset_filtered();
      c = con(xm, ym, 1);
      c.width = xs / 20;
      c.pressure = 10;                        /* a brush: under a tenth */
      feedc(&L2, &c, 1, false, 39000);
      feedc(&L2, &c, 1, false, 39040);
      c.tip = false;
      feedc(&L2, &c, 0, false, 39080);
      check(presses[HIDTOUCH_SELECT] == 0, "a touch too light to be meant is no tap");
      reset_filtered();
      c = con(xm, ym, 1);
      c.width = xs / 20;
      c.pressure = 90;
      feedc(&L2, &c, 1, false, 40000);
      feedc(&L2, &c, 1, false, 40040);
      c.tip = false;
      feedc(&L2, &c, 0, false, 40080);
      check(presses[HIDTOUCH_SELECT] == 1, "a firm one is");
    }

    /* Typing: the touchpad quiet for the time after a key (c.mouse). */
    check(hidtouch_quiet(10000, 9800, 500) && !hidtouch_quiet(10000, 9400, 500) &&
              !hidtouch_quiet(10000, 9800, 0) && !hidtouch_quiet(10000, 0, 500),
          "quiet within 500 ms of a key, not after, not when off, not with no key yet");
  }

  /* --- the Pinebook Pro's descriptor as the board logged it --- */
  {
    FILE   *f = fopen("pbp-desc.hex", "r");
    uint8_t d[512];
    size_t  n = 0;
    unsigned v;
    hidtouch_layout_t pl;

    if (f != NULL) {
      while (n < sizeof d && fscanf(f, "%x", &v) == 1)
        d[n++] = (uint8_t)v;
      fclose(f);
      (void)hidtouch_parse(d, n, &pl);
      check(1, "the Pinebook Pro's logged (truncated) descriptor is read without harm");
    }
  }

  pinebook();
  tracking();

  printf("hidtouchtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
