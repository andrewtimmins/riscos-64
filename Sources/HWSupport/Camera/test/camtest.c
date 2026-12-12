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

/* camtest.c: host tests of c.debayer and c.camsensor (gmake test). */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "camsensor.h"
#include "debayer.h"

static unsigned checks, failed;

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* --- RAW10 frames ----------------------------------------------------------------- */

static void put_pixel(uint8_t *line, unsigned x, unsigned v)
{
  uint8_t *g = line + x / 4u * 5u;
  unsigned i = x & 3u;

  g[i] = (uint8_t)(v >> 2);
  g[4] = (uint8_t)((g[4] & ~(3u << (2u * i))) | (v & 3u) << (2u * i));
}

/* A frame whose every cell is (r, g, b) in the given order. */
static uint8_t *frame(unsigned w, unsigned h, unsigned order, unsigned r, unsigned g, unsigned b)
{
  unsigned stride = db_raw10_stride(w);
  uint8_t *f = calloc(stride, h);
  unsigned rr = (order == CS_GBRG || order == CS_BGGR), rc = (order == CS_GRBG || order == CS_BGGR);

  for (unsigned y = 0; y < h; y++)
    for (unsigned x = 0; x < w; x++) {
      unsigned j = y & 1u, i = x & 1u, v;
      if (j == rr && i == rc)
        v = r;
      else if (j != rr && i != rc)
        v = b;
      else
        v = g;
      put_pixel(f + (size_t)y * stride, x, v);
    }
  return f;
}

static void test_raw10(void)
{
  uint8_t  line[10] = { 0 };
  unsigned v[8] = { 0, 1, 2, 3, 1023, 512, 341, 682 };

  CHECK(db_raw10_bytes(1640) == 2050);
  CHECK(db_raw10_stride(1640) == 2064);
  CHECK(db_raw10_stride(1536) == 1920);
  for (unsigned i = 0; i < 8; i++)
    put_pixel(line, i, v[i]);
  CHECK(line[4] == (0u | 1u << 2 | 2u << 4 | 3u << 6));
  CHECK(line[5] == 0xFF);
  for (unsigned i = 0; i < 8; i++)
    CHECK(db_raw10_pixel(line, i) == v[i]);
}

static void test_gamma(void)
{
  db_params_t p;
  bool        rising = true, close = true;

  db_gamma(&p);
  CHECK(p.gamma[0] == 0);
  CHECK(p.gamma[1023] == 255);
  for (unsigned i = 1; i < 1024; i++)
    if (p.gamma[i] < p.gamma[i - 1])
      rising = false;
  CHECK(rising);
  for (unsigned i = 0; i < 1024; i++) {
    double x = i / 1023.0;
    double y = x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1 / 2.4) - 0.055;
    int    want = (int)(y * 255 + 0.5);
    if (abs(want - p.gamma[i]) > 1) {
      close = false;
      printf("  gamma[%u] %u, sRGB %d\n", i, p.gamma[i], want);
      break;
    }
  }
  CHECK(close);
  CHECK(p.gamma[512] >= 187 && p.gamma[512] <= 189);     /* sRGB(0.5) 188 */
}

static void yuyv_at(const uint8_t *o, unsigned stride, unsigned x, unsigned y, int *Y, int *U, int *V)
{
  const uint8_t *q = o + (size_t)y * stride + x / 2u * 4u;
  *Y = q[(x & 1u) * 2u];
  *U = q[1];
  *V = q[3];
}

static void test_colours(void)
{
  const unsigned w = 16, h = 8, ow = w / 2, os = ow * 2;
  db_params_t    p;
  uint8_t        out[8 * 4 * 2];
  db_stats_t     st;
  int            Y, U, V;

  db_gamma(&p);
  p.black = 64;
  p.gain_r = p.gain_b = 256;
  for (unsigned order = 0; order < 4; order++) {
    uint8_t *f;

    /* white */
    f = frame(w, h, order, 1023, 1023, 1023);
    db_half_yuyv(f, db_raw10_stride(w), w, h, order, &p, out, os, &st);
    yuyv_at(out, os, 3, 2, &Y, &U, &V);
    CHECK(Y == 235 && U == 128 && V == 128);
    CHECK(st.cells == (w / 2) * (h / 2) && st.clipped == st.cells);
    free(f);
    /* black (at the black level) */
    f = frame(w, h, order, 64, 64, 64);
    db_half_yuyv(f, db_raw10_stride(w), w, h, order, &p, out, os, &st);
    yuyv_at(out, os, 0, 0, &Y, &U, &V);
    CHECK(Y == 16 && U == 128 && V == 128);
    CHECK(st.r == 0 && st.g == 0 && st.b == 0);
    free(f);
    /* red: the order puts it in the right place */
    f = frame(w, h, order, 1023, 64, 64);
    db_half_yuyv(f, db_raw10_stride(w), w, h, order, &p, out, os, &st);
    yuyv_at(out, os, 5, 3, &Y, &U, &V);
    CHECK(Y == 82 && U == 90 && V == 240);
    CHECK(st.r == (uint64_t)959 * st.cells && st.g == 0 && st.b == 0);
    free(f);
    /* blue */
    f = frame(w, h, order, 64, 64, 1023);
    db_half_yuyv(f, db_raw10_stride(w), w, h, order, &p, out, os, NULL);
    yuyv_at(out, os, 1, 1, &Y, &U, &V);
    CHECK(Y == 41 && U == 240 && V == 110);
    free(f);
  }
  /* a gain lifts red */
  {
    uint8_t *f = frame(w, h, CS_BGGR, 64 + 400, 64 + 400, 64 + 400);
    int      Y0, U0, V0;

    db_half_yuyv(f, db_raw10_stride(w), w, h, CS_BGGR, &p, out, os, &st);
    yuyv_at(out, os, 0, 0, &Y0, &U0, &V0);
    CHECK(U0 == 128 && V0 == 128);
    p.gain_r = 512;
    db_half_yuyv(f, db_raw10_stride(w), w, h, CS_BGGR, &p, out, os, NULL);
    yuyv_at(out, os, 0, 0, &Y, &U, &V);
    CHECK(V > V0 && Y > Y0);
    free(f);
  }
}

static void test_balance(void)
{
  db_params_t p;
  db_stats_t  s = { 100, 200, 400, 1, 0 };

  p.gain_r = p.gain_b = 256;
  for (unsigned i = 0; i < 40; i++)
    db_balance(&p, &s);
  CHECK(p.gain_r >= 510 && p.gain_r <= 512);
  CHECK(p.gain_b >= 128 && p.gain_b <= 130);
  s.r = 0;
  db_balance(&p, &s);
  CHECK(p.gain_r <= 2048);
  s.g = 0;
  p.gain_r = 300;
  db_balance(&p, &s);
  CHECK(p.gain_r == 300);
}

/* --- a model sensor behind the I2C -------------------------------------------------- */

typedef struct {
  uint8_t  reg[65536];
  bool     written[65536];
  unsigned writes, reads;
  unsigned fail_after;          /* 0: never */
  unsigned slept;
  uint16_t last;
  unsigned first_stream;        /* the write number that set MODE_SELECT 1 */
} model_t;

static bool m_write(void *ctx, uint16_t reg, const uint8_t *d, unsigned n)
{
  model_t *m = ctx;

  if (m->fail_after != 0 && m->writes + 1 >= m->fail_after)
    return false;
  for (unsigned i = 0; i < n; i++) {
    m->reg[(uint16_t)(reg + i)] = d[i];
    m->written[(uint16_t)(reg + i)] = true;
  }
  m->writes++;
  m->last = reg;
  if (reg == 0x0100 && d[0] == 1)
    m->first_stream = m->writes;
  return true;
}

static bool m_read(void *ctx, uint16_t reg, uint8_t *d, unsigned n)
{
  model_t *m = ctx;

  for (unsigned i = 0; i < n; i++)
    d[i] = m->reg[(uint16_t)(reg + i)];
  m->reads++;
  return true;
}

static void m_delay(void *ctx, unsigned us)
{
  ((model_t *)ctx)->slept += us;
}

static unsigned be16(const model_t *m, uint16_t reg)
{
  return (unsigned)m->reg[reg] << 8 | m->reg[(uint16_t)(reg + 1)];
}

static void test_sensors(void)
{
  model_t *m = calloc(1, sizeof *m);
  cs_io_t  io = { m_write, m_read, m_delay, m };

  /* nothing there */
  CHECK(cs_probe(&io, 0, 0) == NULL);
  /* an IMX219 */
  m->reg[0] = 0x02;
  m->reg[1] = 0x19;
  CHECK(cs_probe(&io, 0, 0) == &cs_imx219);
  CHECK(cs_probe(&io, 708, 0) == &cs_imx219);
  CHECK(cs_probe(&io, 0, 0x1A) == NULL);
  CHECK(cs_start(&io, &cs_imx219));
  CHECK(m->last == 0x0100 && m->reg[0x0100] == 1 && m->first_stream == m->writes);
  CHECK(be16(m, 0x016C) == 1640 && be16(m, 0x016E) == 1232);
  CHECK(be16(m, 0x018C) == 0x0A0A && m->reg[0x0309] == 10);
  CHECK(m->reg[0x0114] == 1 && be16(m, 0x0306) == 57 && be16(m, 0x030C) == 114);
  CHECK(be16(m, 0x0162) == 3448 && be16(m, 0x0160) == 1763);
  CHECK(m->reg[0x0172] == 3 && m->reg[0x0174] == 1 && m->reg[0x0175] == 1);
  CHECK(be16(m, 0x012A) == 0x1800 && be16(m, 0x015A) == 0x640);
  CHECK(cs_set_exposure(&io, &cs_imx219, 100000) && be16(m, 0x015A) == 1759);
  CHECK(cs_set_exposure(&io, &cs_imx219, 0) && be16(m, 0x015A) == 4);
  CHECK(cs_set_gain(&io, &cs_imx219, 500) && m->reg[0x0157] == 232);
  CHECK(cs_gain_x256(&cs_imx219, 128) == 512);
  CHECK(cs_gain_x256(&cs_imx219, 0) == 256);
  CHECK(cs_stop(&io, &cs_imx219) && m->reg[0x0100] == 0);
  /* a failing bus stops at the failure */
  memset(m, 0, sizeof *m);
  m->fail_after = 5;
  CHECK(!cs_start(&io, &cs_imx219));
  CHECK(m->writes == 4 && m->reg[0x0100] == 0);

  /* an IMX708, SPC gains wanted */
  memset(m, 0, sizeof *m);
  m->reg[0x16] = 0x07;
  m->reg[0x17] = 0x08;
  m->reg[0x7B10] = 0x40;
  CHECK(cs_probe(&io, 0, 0) == &cs_imx708);
  CHECK(cs_probe(&io, 708, 0x1A) == &cs_imx708);
  CHECK(cs_start(&io, &cs_imx708));
  CHECK(m->last == 0x0100 && m->reg[0x0100] == 1);
  CHECK(m->reg[0x0136] == 0x18 && m->reg[0x0137] == 0x00);           /* EXCK 24 MHz */
  CHECK(m->reg[0x7B10] == 0x4C && m->reg[0x7B10 + 53] == 0x36);
  CHECK(m->reg[0x7C00] == 0x36 && m->reg[0x7C00 + 8] == 0x4C && m->reg[0x7C00 + 9] == 0x36);
  CHECK(be16(m, 0x034C) == 1536 && be16(m, 0x034E) == 864);           /* X_, Y_OUT_SIZE */
  CHECK(m->reg[0x030E] == 0x01 && m->reg[0x030F] == 0x2C);
  CHECK(m->reg[0xC428] == 0x01 && be16(m, 0x0340) == 864 + 2755);
  CHECK(be16(m, 0x0204) == 112 && m->reg[0x0101] == 3);
  CHECK(cs_set_exposure(&io, &cs_imx708, 101) && be16(m, 0x0202) == 100);
  CHECK(cs_set_gain(&io, &cs_imx708, 0) && be16(m, 0x0204) == 112);
  CHECK(cs_gain_x256(&cs_imx708, 512) == 512);
  CHECK(cs_line_ns(&cs_imx219) == 18903 && cs_line_ns(&cs_imx708) == 9209);
  CHECK(cs_line_ns(&cs_imx219) * cs_imx219.frame_lines / 1000u == 33325u);
  /* SPC gains not wanted: none written */
  memset(m, 0, sizeof *m);
  CHECK(cs_start(&io, &cs_imx708));
  CHECK(!m->written[0x7B11] && !m->written[0x7C00]);
  free(m);
}

/* Not a check: how long a frame takes on this host, for both sensors. */
static void time_frames(void)
{
  const cs_sensor_t *s[2] = { &cs_imx219, &cs_imx708 };
  static db_params_t p;

  db_gamma(&p);
  p.black = 64;
  p.gain_r = p.gain_b = 300;
  for (unsigned k = 0; k < 2; k++) {
    unsigned        w = s[k]->width, h = s[k]->height, st = db_raw10_stride(w);
    uint8_t        *raw = malloc((size_t)st * h), *out = malloc((size_t)w * h / 2);
    db_stats_t      stats;
    struct timespec t0, t1;

    srand(1);
    for (size_t i = 0; i < (size_t)st * h; i++)
      raw[i] = (uint8_t)rand();
    db_half_yuyv(raw, st, w, h, s[k]->order, &p, out, w, &stats);   /* tables, pages */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (unsigned i = 0; i < 10; i++)
      db_half_yuyv(raw, st, w, h, s[k]->order, &p, out, w, &stats);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("camtest: %s RAW10 %ux%u to YUYV %ux%u: %.2f ms a frame on this host\n", s[k]->name,
           w, h, w / 2, h / 2,
           ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / 10);
    free(raw);
    free(out);
  }
}

int main(void)
{
  test_raw10();
  test_gamma();
  test_colours();
  test_balance();
  test_sensors();
  time_frames();
  printf("camtest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
