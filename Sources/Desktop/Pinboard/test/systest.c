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

/* systest.c: the Battery, System and Network widgets (c.syscards) on this
 * computer: their sums (shares, rates, histories, words), and each card
 * drawn through a recorder in Paper light and dark and Classic, kept
 * inside the card, the lists drawn to work/shots/sys-*.png by cardrender. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "syscards.h"

static int checks, failed;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static FILE   *shot;
static int32_t box[4];
static bool    outside, modern_now;

static int32_t width(const char *s, int size16)
{
  return (int32_t)strlen(s) * (size16 == 0 ? 14 : size16 * 55 / 16 * 25 / 1000);
}

static void rgb_out(uint32_t c)
{
  fprintf(shot, " %02X%02X%02X", (unsigned)(c >> 8) & 255, (unsigned)(c >> 16) & 255, (unsigned)(c >> 24) & 255);
}

static void rec_card(const int32_t b[4], const char *title)
{
  fprintf(shot, "card %d %d %d %d %s\n", (int)b[0], (int)b[1], (int)b[2], (int)b[3], title);
}

static void rec_text(const char *s, int32_t x, int32_t y, uint32_t rgb, int size16)
{
  char kind = modern_now ? 'm' : size16 > 0 ? 'o' : 's';

  if (kind == 's')
    y += 8;
  fprintf(shot, "text %c %d %d %d", kind, size16, (int)x, (int)y);
  rgb_out(rgb);
  fprintf(shot, " %s\n", s);
  if (x < box[0] + 16 || x + width(s, size16) > box[2] - 8 || y < box[1] + 8 || y > box[3] - 32)
    { outside = true; fprintf(stderr, "out: %s %d %d\n", s, (int)x, (int)y); }
}

static void rec_image(int32_t x0, int32_t y0, int32_t w, int32_t h, const uint8_t *rgba)
{
  fprintf(shot, "image %d %d %d %d ", (int)x0, (int)y0, (int)w, (int)h);
  for (int32_t i = 0; i < w * h * 4; i++)
    fprintf(shot, "%02x", rgba[i]);
  fputc('\n', shot);
  if (x0 < box[0] || y0 < box[1] || x0 + w * 2 > box[2] || y0 + h * 2 > box[3] - 56)
    { outside = true; fprintf(stderr, "out: %s\n", __func__); }
}

static const char *const style_names[3] = { "light", "dark", "classic" };

typedef void (*draw_fn)(const void *m, const int32_t b[4], const wx_paint_t *p);

static void d_battery(const void *m, const int32_t b[4], const wx_paint_t *p) { sc_battery_draw(m, b, p); }
static void d_system(const void *m, const int32_t b[4], const wx_paint_t *p)  { sc_system_draw(m, b, p); }
static void d_network(const void *m, const int32_t b[4], const wx_paint_t *p) { sc_network_draw(m, b, p); }

static void draw_one(const char *name, draw_fn f, const void *m, int32_t height, int style)
{
  char       path[200];
  wx_paint_t p;

  memset(&p, 0, sizeof p);
  p.modern = style < 2;
  p.dark = style == 1;
  p.xeig = p.yeig = 1;
  p.ink = !p.modern ? 0x00000000u : p.dark ? 0xF5F2F200u : 0x211D1D00u;
  p.ink2 = !p.modern ? 0x44444400u : p.dark ? 0xAEA6A600u : 0x766E6E00u;
  p.accent = p.dark ? 0xFF8D4C00u : 0xEB6F2F00u;   /* Paper's blue */
  p.card = rec_card;
  p.text = rec_text;
  p.width = width;
  p.image = rec_image;
  modern_now = p.modern;
  box[0] = 48;
  box[1] = 48;
  box[2] = 48 + SC_CARD_W;
  box[3] = 48 + height;
  snprintf(path, sizeof path, "work/shots/sys-%s-%s.txt", name, style_names[style]);
  if ((shot = fopen(path, "w")) == NULL) {
    printf("FAIL can't write %s\n", path);
    failed++;
    return;
  }
  fprintf(shot, "canvas %d %d %s\n", SC_CARD_W + 96, height + 96, style_names[style]);
  outside = false;
  f(m, box, &p);
  fclose(shot);
  if (outside)
    printf("FAIL %s-%s: drawn outside the card\n", name, style_names[style]);
  CHECK(!outside);
}

static void sums(void)
{
  char    s[32];
  uint8_t h[SC_HISTORY];
  int     n = 0;

  CHECK(sc_share(100, 100, 150, 150) == 50);
  CHECK(sc_share(0, 0, 0, 0) == 0);
  CHECK(sc_share(10, 10, 5, 20) == 0);             /* went back */
  CHECK(sc_share(0, 0, 1000, 0) == 100);
  CHECK(sc_rate(1000, 2000, 100) == 1000);
  CHECK(sc_rate(1000, 2000, 50) == 2000);
  CHECK(sc_rate(2000, 1000, 100) == 0);
  CHECK(sc_rate(1, 2, 0) == 0);
  sc_rate_text(0, s, sizeof s);
  CHECK(strcmp(s, "0 B/s") == 0);
  sc_rate_text(1234, s, sizeof s);
  CHECK(strcmp(s, "1.2 KB/s") == 0);
  sc_rate_text(84000, s, sizeof s);
  CHECK(strcmp(s, "84 KB/s") == 0);
  sc_rate_text(1250000, s, sizeof s);
  CHECK(strcmp(s, "1.2 MB/s") == 0);
  sc_bytes_text(1400000000ull, s, sizeof s);
  CHECK(strcmp(s, "1.4 GB") == 0);
  sc_bytes_text(900000000ull, s, sizeof s);
  CHECK(strcmp(s, "900 MB") == 0);
  for (int i = 0; i < 70; i++)
    sc_push8(h, &n, (uint8_t)i);
  CHECK(n == SC_HISTORY && h[0] == 10 && h[SC_HISTORY - 1] == 69);
  CHECK(strcmp(sc_battery_words(SCB_CHARGING), "Charging") == 0);
  {
    static uint8_t px[40 * 40 * 4];
    int            on = 0;

    sc_ring_pixels(px, 40, 6, 250, 0xFF000000u, 0x00000000u, 30);
    /* a quarter: the top right filled, the bottom left only the track */
    for (int y = 0; y < 20; y++)
      for (int x = 20; x < 40; x++)
        on += px[(y * 40 + x) * 4 + 3] > 200 && px[(y * 40 + x) * 4 + 2] > 200;
    CHECK(on > 40);
    CHECK(px[(37 * 40 + 3) * 4 + 3] < 60);
  }
}

static void shots(void)
{
  sc_battery_t bat;
  sc_system_t  sys;
  sc_network_t net;

  for (int style = 0; style < 3; style++) {
    memset(&bat, 0, sizeof bat);
    bat.percent = 84;
    bat.state = SCB_CHARGING;
    bat.devices = 2;
    snprintf(bat.device[0].name, sizeof bat.device[0].name, "Keyboard");
    bat.device[0].percent = 62;
    snprintf(bat.device[1].name, sizeof bat.device[1].name, "MX Master 3 mouse");
    bat.device[1].percent = 12;
    draw_one("battery-1-charging", d_battery, &bat, sc_battery_height(&bat), style);
    bat.percent = 17;
    bat.state = SCB_ON_BATTERY;
    bat.devices = 0;
    draw_one("battery-2-low", d_battery, &bat, sc_battery_height(&bat), style);
    bat.percent = -1;
    bat.devices = 3;
    snprintf(bat.device[2].name, sizeof bat.device[2].name, "Headphones");
    bat.device[2].percent = 100;
    draw_one("battery-3-pi-devices", d_battery, &bat, sc_battery_height(&bat), style);
    bat.devices = 0;
    draw_one("battery-4-pi-none", d_battery, &bat, sc_battery_height(&bat), style);

    memset(&sys, 0, sizeof sys);
    sys.cpus = 6;
    {
      static const uint8_t share[6] = { 42, 18, 8, 27, 11, 5 };
      unsigned             seed = 4, a = 20;

      memcpy(sys.share, share, sizeof share);
      sys.total = 19;
      for (int i = 0; i < SC_HISTORY; i++) {
        seed = seed * 1103515245u + 12345u;
        a = (unsigned)((int)a + (int)((seed >> 16) % 25) - 12);
        if ((int)a < 2 || a > 200)
          a = 2;
        if (a > 95)
          a = 95;
        sc_push8(sys.history, &sys.samples, (uint8_t)a);
      }
    }
    sys.used = 1400000000ull;
    sys.ram = 3800000000ull;
    sys.millideg = 52300;
    sys.mhz = 1416;
    draw_one("system-1-pinebook", d_system, &sys, sc_system_height(&sys), style);
    sys.cpus = 4;
    sys.samples = 5;
    sys.used = 400000000ull;
    sys.ram = 948000000ull;
    draw_one("system-2-pi-fresh", d_system, &sys, sc_system_height(&sys), style);

    memset(&net, 0, sizeof net);
    net.count = 2;
    snprintf(net.ifs[0].name, sizeof net.ifs[0].name, "ej0");
    net.ifs[0].link = true;
    net.ifs[0].down = 1250000;
    net.ifs[0].up = 84000;
    snprintf(net.ifs[1].name, sizeof net.ifs[1].name, "wl0");
    net.ifs[1].wireless = true;
    net.ifs[1].link = true;
    net.ifs[1].down = 3000;
    net.ifs[1].up = 900;
    for (int i = 0; i < SC_HISTORY; i++) {
      net.ifs[0].hdown[i] = (uint32_t)(600000 + (i * 7919 % 13) * 60000);
      net.ifs[0].hup[i] = (uint32_t)(40000 + (i * 31 % 7) * 9000);
      net.ifs[1].hdown[i] = (uint32_t)(2000 + (i % 5) * 400);
      net.ifs[1].hup[i] = 800;
    }
    net.ifs[0].samples = net.ifs[1].samples = SC_HISTORY;
    draw_one("network-1-two", d_network, &net, sc_network_height(&net), style);
    net.count = 0;
    draw_one("network-2-none", d_network, &net, sc_network_height(&net), style);
  }
}

/* The battery's state over a run of readings (sc_battery_state). */
static void battery_states(void)
{
  sc_battery_track_t t;
  const long present = 1L << 6, mains = 1L << 7, charging = 1L << 8;

  /* Andy's Pinebook, 22/12/2026: charging, charger in, flags &1E2, the
   * gauge stepping back from 87 to 85: charging throughout. */
  memset(&t, 0, sizeof t);
  CHECK(sc_battery_state(&t, 0x1E2, 87, -1) == SCB_CHARGING);
  CHECK(sc_battery_state(&t, 0x1E2, 86, -1) == SCB_CHARGING);
  CHECK(sc_battery_state(&t, 0x1E2, 85, -1) == SCB_CHARGING);
  CHECK(sc_battery_state(&t, 0x1E2, 85, -1) == SCB_CHARGING);
  /* Charger in, not charging, falling: plugged in, not charging. */
  memset(&t, 0, sizeof t);
  CHECK(sc_battery_state(&t, present | mains, 90, -1) == SCB_ADAPTER);
  CHECK(sc_battery_state(&t, present | mains, 90, -1) == SCB_ADAPTER);
  CHECK(sc_battery_state(&t, present | mains, 89, -1) == SCB_ADAPTER);
  CHECK(sc_battery_state(&t, present | mains, 88, -1) == SCB_PLUGGED);
  CHECK(strcmp(sc_battery_words(SCB_PLUGGED), "Plugged in, not charging") == 0);
  /* It rises: the highest starts again from there. */
  CHECK(sc_battery_state(&t, present | mains, 89, -1) == SCB_ADAPTER);
  CHECK(sc_battery_state(&t, present | mains, 88, -1) == SCB_ADAPTER);
  CHECK(sc_battery_state(&t, present | mains, 87, -1) == SCB_PLUGGED);
  /* Charging reported: the highest starts again. */
  CHECK(sc_battery_state(&t, present | mains | charging, 87, -1) == SCB_CHARGING);
  CHECK(sc_battery_state(&t, present | mains, 86, -1) == SCB_ADAPTER);
  /* The charger out, then in again. */
  CHECK(sc_battery_state(&t, present, 86, -1) == SCB_ON_BATTERY);
  CHECK(sc_battery_state(&t, present, 80, -1) == SCB_ON_BATTERY);
  CHECK(sc_battery_state(&t, present | mains, 80, -1) == SCB_ADAPTER);
  /* Full, and the battery powering USB-C. */
  CHECK(sc_battery_state(&t, present | mains | charging, 100, -1) == SCB_FULL);
  CHECK(sc_battery_state(&t, present | mains, 99, -1) == SCB_FULL);
  CHECK(sc_battery_state(&t, present, 70, 2) == SCB_POWERING);
  /* With the charger in, never "On battery", whatever the readings do. */
  memset(&t, 0, sizeof t);
  {
    unsigned x = 12345u;
    bool     never = true;

    for (int i = 0; i < 10000; i++) {
      long f = present | mains | ((x >> 7) & 1u ? charging : 0);
      long pc = 40 + (long)(x % 61u);

      x = x * 1103515245u + 12345u;
      if (sc_battery_state(&t, f, pc, -1) == SCB_ON_BATTERY)
        never = false;
    }
    CHECK(never);
  }
}

int main(void)
{
  battery_states();
  sums();
  shots();
  printf("systest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
