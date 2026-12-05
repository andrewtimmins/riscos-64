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

/* striptest: c.pdspt on the build machine with 5.30's palettes.  Blocks
 * (Claim, Find, Free, TidyJob), SetColour for every strip type, and
 * PrepareStrip for every output type over white, black and mid-grey
 * strips of several strips each: white must give no ink, black solid
 * black ink (K, or all of grey, up to the palette's ink limit), a mid
 * grey a density between, red magenta and yellow, blue cyan and magenta.  Blocks come from
 * below 4 GB (MAP_32BIT), as the RMA's do.
 *
 *   striptest <palette directory> */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "pdspt.h"

static unsigned failures;

static void expect(int ok, const char *what)
{
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok)
    failures++;
}

void *pds_alloc(size_t size)
{
  size_t *p = mmap(NULL, size + 16, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT,
                   -1, 0);
  if (p == MAP_FAILED)
    return NULL;
  p[0] = size + 16;
  return p + 2;
}

void pds_free(void *block)
{
  size_t *p = (size_t *)block - 2;
  munmap(p, p[0]);
}

bool pds_device_colour(uint32_t rgb, const void *calibration, uint32_t *device)
{
  (void)calibration;
  *device = rgb;
  return true;
}

static uint8_t *low(size_t n)
{
  uint8_t *p = pds_alloc(n);
  memset(p, 0, n);
  return p;
}

static pds_ws_t ws;
static uint32_t *anchor;

static int load_palette(const char *dir, int n)
{
  char     path[512];
  FILE    *f;
  long     len;
  uint8_t *b;

  snprintf(path, sizeof path, "%s/%d", dir, n);
  f = fopen(path, "rb");
  if (f == NULL)
    return 0;
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (pds_claim(anchor, (uint32_t)len, PDS_BLOCK_PALETTE, &b) != PDS_OK ||
      fread(b, 1, (size_t)len, f) != (size_t)len) {
    fclose(f);
    return 0;
  }
  fclose(f);
  return b[0] == 2;
}

static void start_job(const char *dir, int palette)
{
  (void)pds_tidy_job(anchor, NULL, true);
  pds_reset(&ws);
  expect(load_palette(dir, palette), "palette loads, version 2");
  pds_job_started(&ws);
}

/* the fraction of output pixels with ink bit `mask` set, over strips */
static double density(const uint8_t *out, size_t n, uint8_t mask)
{
  size_t on = 0;
  for (size_t i = 0; i < n; i++)
    on += (out[i] & mask) != 0;
  return (double)on / (double)n;
}

#define W     64
#define ROWS  16
#define NSTRIPS 4

/* a grey strip (types 0, 1): 8bpp ink levels from SetColour grey */
static void grey_run(int type, uint32_t rgb, double want, double tol, const char *what)
{
  uint8_t *s = low(W * ROWS), *out;
  uint32_t c;
  size_t   on = 0, n = 0;
  char     msg[160];
  uint32_t ht = type == 0 ? 4 | 4 << 8 : 1 | 1 << 8;

  pds_set_colour(&ws, anchor, rgb, 1, ht, &c);
  for (int k = 0; k < NSTRIPS; k++) {
    memset(s, (int)c, W * ROWS);
    if (pds_prepare_strip(&ws, anchor, s, (uint32_t)type, W, ROWS, W, ht, &out) != PDS_OK) {
      expect(0, "prepare grey");
      return;
    }
    for (int r = 0; r < ROWS; r++)                 /* the first 4 pixels hold margins */
      for (int x = 4; x < W; x++, n++)
        on += out[r * W + x] == 0xFF;
  }
  snprintf(msg, sizeof msg, "%s: density %.3f (want %.2f)", what, (double)on / (double)n, want);
  expect((double)on / (double)n >= want - tol && (double)on / (double)n <= want + tol, msg);
  pds_free(s);
}

/* a 24-bit strip (types 8, 9): &00BBGGRR words */
static void rgb_run(int type, uint32_t bbggrr, double wk, double wc, double wm, double wy,
                    const char *what)
{
  uint8_t *s = low(W * ROWS * 4), *out;
  double   dk = 0, dc = 0, dm = 0, dy = 0;
  char     msg[200];

  for (int k = 0; k < NSTRIPS; k++) {
    for (int i = 0; i < W * ROWS; i++)
      memcpy(s + 4 * i, &bbggrr, 4);
    if (pds_prepare_strip(&ws, anchor, s, (uint32_t)type, W, ROWS, W, type == 8 ? 4 | 4 << 8 : 1 | 1 << 8,
                          &out) != PDS_OK) {
      expect(0, "prepare 24-bit");
      return;
    }
    for (int r = 0; r < ROWS; r++) {
      const uint8_t *row = out + r * W + 4;
      dk += density(row, W - 4, 8);
      dc += density(row, W - 4, 4);
      dm += density(row, W - 4, 2);
      dy += density(row, W - 4, 1);
    }
  }
  dk /= NSTRIPS * ROWS;
  dc /= NSTRIPS * ROWS;
  dm /= NSTRIPS * ROWS;
  dy /= NSTRIPS * ROWS;
  snprintf(msg, sizeof msg, "%s: K %.2f C %.2f M %.2f Y %.2f", what, dk, dc, dm, dy);
  expect((wk < 0 || (dk >= wk - 0.15 && dk <= wk + 0.15)) &&
         (wc < 0 || (dc >= wc - 0.15 && dc <= wc + 0.15)) &&
         (wm < 0 || (dm >= wm - 0.15 && dm <= wm + 0.15)) &&
         (wy < 0 || (dy >= wy - 0.15 && dy <= wy + 0.15)), msg);
  pds_free(s);
}

/* a 256-colour strip (types 2, 3): pixels from SetColour 8bpp */
static void pal_run(int type, uint32_t rgb, double wk, double wc, double wm, double wy,
                    const char *what)
{
  uint8_t *s = low(W * ROWS), *out;
  uint32_t c;
  double   dk = 0, dc = 0, dm = 0, dy = 0;
  char     msg[200];

  pds_set_colour(&ws, anchor, rgb, 2, 0, &c);
  for (int k = 0; k < NSTRIPS; k++) {
    memset(s, (int)c, W * ROWS);
    if (pds_prepare_strip(&ws, anchor, s, (uint32_t)type, W, ROWS, W, type == 2 ? 4 | 4 << 8 : 1 | 1 << 8,
                          &out) != PDS_OK) {
      expect(0, "prepare 8bpp");
      return;
    }
    dk += density(out, W * ROWS, 8);
    dc += density(out, W * ROWS, 4);
    dm += density(out, W * ROWS, 2);
    dy += density(out, W * ROWS, 1);
  }
  dk /= NSTRIPS;
  dc /= NSTRIPS;
  dm /= NSTRIPS;
  dy /= NSTRIPS;
  snprintf(msg, sizeof msg, "%s: colour %u, K %.2f C %.2f M %.2f Y %.2f", what, c, dk, dc, dm, dy);
  expect((wk < 0 || (dk >= wk - 0.15 && dk <= wk + 0.15)) &&
         (wc < 0 || (dc >= wc - 0.15 && dc <= wc + 0.15)) &&
         (wm < 0 || (dm >= wm - 0.15 && dm <= wm + 0.15)) &&
         (wy < 0 || (dy >= wy - 0.15 && dy <= wy + 0.15)), msg);
  pds_free(s);
}

/* a 16-bit strip (types 6, 7): 5:5:5 pixels */
static void rgb16_run(int type, uint16_t px, double wk, double wc, double wm, double wy,
                      const char *what)
{
  uint8_t *s = low(W * ROWS * 2), *out;
  double   dk = 0, dc = 0, dm = 0, dy = 0;
  char     msg[200];

  for (int k = 0; k < NSTRIPS; k++) {
    for (int i = 0; i < W * ROWS; i++)
      memcpy(s + 2 * i, &px, 2);
    if (pds_prepare_strip(&ws, anchor, s, (uint32_t)type, W, ROWS, W, type == 6 ? 4 | 4 << 8 : 1 | 1 << 8,
                          &out) != PDS_OK) {
      expect(0, "prepare 16-bit");
      return;
    }
    dk += density(out, W * ROWS, 8);
    dc += density(out, W * ROWS, 4);
    dm += density(out, W * ROWS, 2);
    dy += density(out, W * ROWS, 1);
  }
  dk /= NSTRIPS;
  dc /= NSTRIPS;
  dm /= NSTRIPS;
  dy /= NSTRIPS;
  snprintf(msg, sizeof msg, "%s: K %.2f C %.2f M %.2f Y %.2f", what, dk, dc, dm, dy);
  expect((wk < 0 || (dk >= wk - 0.15 && dk <= wk + 0.15)) &&
         (wc < 0 || (dc >= wc - 0.15 && dc <= wc + 0.15)) &&
         (wm < 0 || (dm >= wm - 0.15 && dm <= wm + 0.15)) &&
         (wy < 0 || (dy >= wy - 0.15 && dy <= wy + 0.15)), msg);
  pds_free(s);
}

/* a multi-pass strip (types 4, 5): three planes and a 32bpp buffer */
static void multi_run(int type, uint8_t r, uint8_t g, uint8_t b, double wk, const char *what)
{
  uint8_t *pl[4], *desc = low(16), *out;
  double   dk = 0;
  char     msg[160];

  pl[0] = low(W * ROWS);
  pl[1] = low(W * ROWS);
  pl[2] = low(W * ROWS);
  pl[3] = low(W * ROWS * 4);
  for (int i = 0; i < 4; i++) {
    uint32_t a = (uint32_t)(uintptr_t)pl[i];
    memcpy(desc + 4 * i, &a, 4);
  }
  for (int k = 0; k < NSTRIPS; k++) {
    memset(pl[0], r, W * ROWS);
    memset(pl[1], g, W * ROWS);
    memset(pl[2], b, W * ROWS);
    if (pds_prepare_strip(&ws, anchor, desc, (uint32_t)type, W, ROWS, W, type == 4 ? 4 | 4 << 8 : 1 | 1 << 8,
                          &out) != PDS_OK || out != pl[3]) {
      expect(0, "prepare multi gives the 32bpp buffer");
      return;
    }
    for (int row = 0; row < ROWS; row++)
      dk += density(out + row * W + 4, W - 4, 8);
  }
  dk /= NSTRIPS * ROWS;
  snprintf(msg, sizeof msg, "%s: K %.2f (want %.2f)", what, dk, wk);
  expect(dk >= wk - 0.15 && dk <= wk + 0.15, msg);
}

int main(int argc, char **argv)
{
  uint8_t *a, *b, *c, *d;
  uint32_t v, list[] = { 0x1000, 0 };

  if (argc < 2) {
    fprintf(stderr, "striptest <palette directory>\n");
    return 2;
  }
  anchor = (uint32_t *)low(4);

  /* blocks */
  expect(pds_claim(anchor, 100, 0x1000, &a) == PDS_OK && pds_claim(anchor, 50, 7, &b) == PDS_OK &&
         pds_claim(anchor, 10, 0x1000, &c) == PDS_OK, "claim three blocks");
  expect(pds_find(anchor, 7, &d) == PDS_OK && d == b, "find by tag");
  expect(pds_find(anchor, 0x1000, &d) == PDS_OK && d == c, "find gives the newest");
  expect(pds_find(anchor, 99, &d) == PDS_E_BLKMISS, "find a missing tag: BlkMiss");
  expect(pds_free_block(anchor, b) == PDS_OK && pds_find(anchor, 7, &d) == PDS_E_BLKMISS,
         "free one");
  expect(pds_free_block(anchor, b) == PDS_E_NOTLINK, "free it again: NotLink");
  expect(pds_tidy_job(anchor, list, false) == PDS_OK && *anchor == 0, "tidy by list empties");

  /* SetColour */
  pds_reset(&ws);
  pds_set_colour(&ws, anchor, 0xFFFFFF00u, 0, 0, &v);
  expect(v == 0, "mono white is 0");
  pds_set_colour(&ws, anchor, 0, 0, 0, &v);
  expect(v == (1u | 64u << 16 | 16u << 8), "mono black");
  pds_set_colour(&ws, anchor, 0x00FF0000u, 4, 0, &v);
  expect(v == 0x3E0, "16-bit green");
  pds_set_colour(&ws, anchor, 0x11223300u, 5, 0, &v);
  expect(v == 0x112233, "24-bit");
  pds_set_colour(&ws, anchor, 0x11223300u, 3 | 2u << 24, 0, &v);
  expect(v == 0x22, "multi pass 2 green");
  expect(pds_set_colour(&ws, anchor, 0, 6, 0, &v) == PDS_E_BADSTRP, "strip 6: BadStrp");
  expect(pds_set_colour(&ws, anchor, 0, 1, 0, &v) == PDS_E_BLKMISS, "grey without a palette");
  expect(pds_prepare_strip(&ws, anchor, a, 0, 12, 1, 12, 0, &d) == PDS_E_OLDPDRIVER,
         "width not a multiple of 8");
  expect(pds_prepare_strip(&ws, anchor, a, 0x100, 8, 1, 8, 0, &d) == PDS_E_RESERVD,
         "bit 8: Reservd, as 5.30");
  expect(pds_prepare_strip(&ws, anchor, a, 10, 8, 1, 8, 0, &d) == PDS_E_BADTYPE, "type 10");

  /* PrepareStrip with palette 3 (HP 4-ink) */
  start_job(argv[1], 3);
  grey_run(0, 0xFFFFFF00u, 0.0, 0.001, "grey halftone, white");
  start_job(argv[1], 3);
  grey_run(0, 0, 0.9, 0.06, "grey halftone, black (palette 3 limits black ink to 230)");
  start_job(argv[1], 3);
  grey_run(0, 0x80808000u, 0.35, 0.25, "grey halftone, mid grey");
  start_job(argv[1], 3);
  grey_run(1, 0xFFFFFF00u, 0.0, 0.001, "grey diffused, white");
  start_job(argv[1], 3);
  grey_run(1, 0, 0.9, 0.06, "grey diffused, black");
  start_job(argv[1], 3);
  grey_run(1, 0x80808000u, 0.35, 0.25, "grey diffused, mid grey");

  start_job(argv[1], 3);
  rgb_run(9, 0x00FFFFFF, 0, 0, 0, 0, "24-bit diffused, white");
  start_job(argv[1], 3);
  rgb_run(9, 0, 1.0, 0, 0, 0, "24-bit diffused, black");
  start_job(argv[1], 3);
  rgb_run(9, 0x000000FF, 0, 0.0, 0.9, 0.9, "24-bit diffused, red");
  start_job(argv[1], 3);
  rgb_run(8, 0, 1.0, 0, 0, 0, "24-bit halftone, black");
  start_job(argv[1], 3);
  rgb_run(8, 0x00FF0000, 0, 0.9, 0.6, 0, "24-bit halftone, blue: cyan and magenta");
  start_job(argv[1], 3);
  rgb_run(8, 0x00FFFFFF, 0, 0, 0, 0, "24-bit halftone, white");

  start_job(argv[1], 3);
  pal_run(3, 0, 1.0, 0, 0, 0, "256-colour diffused, black");
  start_job(argv[1], 3);
  pal_run(3, 0xFFFFFF00u, 0, 0, 0, 0, "256-colour diffused, white");
  start_job(argv[1], 3);
  pal_run(2, 0, 1.0, 0, 0, 0, "256-colour halftone, black");
  start_job(argv[1], 3);
  pal_run(2, 0x0000FF00u, 0, 0, 0.9, 0.9, "256-colour halftone, red");

  start_job(argv[1], 3);
  rgb16_run(7, 0x7FFF, 0, 0, 0, 0, "16-bit diffused, white");
  start_job(argv[1], 3);
  rgb16_run(7, 0, 1.0, -1, -1, -1, "16-bit diffused, black");
  start_job(argv[1], 3);
  rgb16_run(6, 0, 1.0, -1, -1, -1, "16-bit halftone, black");

  start_job(argv[1], 3);
  multi_run(5, 0, 0, 0, 1.0, "multi-pass diffused, black");
  start_job(argv[1], 3);
  multi_run(4, 255, 255, 255, 0.0, "multi-pass halftone, white");

  /* the same job twice gives the same dots */
  {
    uint8_t *s1 = low(W * ROWS * 4), *s2 = low(W * ROWS * 4), *o;
    uint32_t px = 0x00406080;
    for (int i = 0; i < W * ROWS; i++) {
      memcpy(s1 + 4 * i, &px, 4);
      memcpy(s2 + 4 * i, &px, 4);
    }
    start_job(argv[1], 3);
    pds_prepare_strip(&ws, anchor, s1, 9, W, ROWS, W, 1 | 1 << 8, &o);
    start_job(argv[1], 3);
    pds_prepare_strip(&ws, anchor, s2, 9, W, ROWS, W, 1 | 1 << 8, &o);
    expect(memcmp(s1, s2, W * ROWS) == 0, "repeatable: same job, same dots");
  }
  (void)pds_tidy_job(anchor, NULL, true);
  expect(*anchor == 0, "end of job frees the palette and diffusion blocks");

  printf("%u failures\n", failures);
  return failures != 0;
}
