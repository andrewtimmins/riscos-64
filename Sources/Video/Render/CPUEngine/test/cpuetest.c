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

/* cpuetest.c: the CPU engine's rows and bands (h.cpueng) on the host.
 *
 *   1. muld's vector form, t = a * b + 128, (t + (t >> 8)) >> 8, against
 *      (a * b + 127) / 255 for every a and b.
 *   2. The model below, a pixel at a time from Doc.Interface.
 *      Graphics2DEngines, against the Wimp's own CPU paths (Desktop.Wimp
 *      c.effects blend_cpu and shadow_cpu, c.surface's copy), copied here
 *      as they are, on random rectangles.
 *   3. Random chains of jobs (every operation, flag, alpha, clips that
 *      overlap, rectangles off the edges) on random surfaces (sizes 1 to
 *      300 and wider, strides with padding, bases at each 4-byte
 *      alignment), drawn by each variant cut into random bands in a random
 *      order, against the model: every byte of every surface, padding too.
 *   4. With "time": each operation over 1920 x 1080 by each variant.
 *
 * Built with CPUE_HOST, where an SVE row need not mask IRQs; SVE2 is
 * tested where the CPU has it (QEMU -cpu max; the GNUmakefile's runs). */

#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <time.h>

#include "cpueng.h"


static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static uint64_t seed = 0x9E3779B97F4A7C15ull;

static uint32_t rnd(void)
{
  seed ^= seed << 13;
  seed ^= seed >> 7;
  seed ^= seed << 17;
  return (uint32_t)(seed >> 16);
}

static int32_t between(int32_t lo, int32_t hi)  /* inclusive */
{
  return lo + (int32_t)(rnd() % (uint32_t)(hi - lo + 1));
}

/* --- the model ------------------------------------------------------------------------- */

static uint32_t muld(uint32_t a, uint32_t b)
{
  return (a * b + 127u) / 255u;
}

static uint32_t swap_rb(uint32_t p)
{
  return (p & 0xFF00FF00u) | (p >> 16 & 0xFFu) | (p & 0xFFu) << 16;
}

static uint32_t m_over(uint32_t s, uint32_t d, uint32_t a)
{
  uint32_t out = d & 0xFF000000u;

  for (unsigned sh = 0; sh < 24; sh += 8) {
    uint32_t m = muld(s >> sh & 0xFFu, a) + muld(d >> sh & 0xFFu, 255u - a);

    out |= (m > 255u ? 255u : m) << sh;
  }
  return out;
}

#define SURFS 4
static cpue_surface_t surfs[SURFS + 1];   /* handles 1 to SURFS */

static const cpue_surface_t *lookup(uint32_t h)
{
  return h >= 1 && h <= SURFS && surfs[h].base != NULL ? &surfs[h] : NULL;
}

static uint32_t *px(const cpue_surface_t *s, int64_t x, int64_t y)
{
  return (uint32_t *)(void *)(s->base + (uint64_t)y * s->stride) + x;
}

static int64_t pos(int64_t start, int64_t size, int64_t d, int64_t span)
{
  return ((start + ((2 * d + 1) * size) / (2 * span)) >> 8) - 128;
}

static uint32_t bilinear(const cpue_surface_t *s, int64_t u, int64_t v)
{
  int64_t  i0 = u >> 8, j0 = v >> 8, i1 = i0 + 1, j1 = j0 + 1, w = s->width, h = s->height;
  uint32_t fx = (uint32_t)(u & 255), fy = (uint32_t)(v & 255), out = 0;

  i0 = i0 < 0 ? 0 : i0 >= w ? w - 1 : i0;
  i1 = i1 < 0 ? 0 : i1 >= w ? w - 1 : i1;
  j0 = j0 < 0 ? 0 : j0 >= h ? h - 1 : j0;
  j1 = j1 < 0 ? 0 : j1 >= h ? h - 1 : j1;
  for (unsigned sh = 0; sh < 32; sh += 8) {
    uint32_t c00 = *px(s, i0, j0) >> sh & 0xFFu, c10 = *px(s, i1, j0) >> sh & 0xFFu;
    uint32_t c01 = *px(s, i0, j1) >> sh & 0xFFu, c11 = *px(s, i1, j1) >> sh & 0xFFu;
    uint32_t top = c00 * (256u - fx) + c10 * fx, bot = c01 * (256u - fx) + c11 * fx;

    out |= ((top * (256u - fy) + bot * fy + 32768u) >> 16) << sh;
  }
  return out;
}

static uint32_t shadow_k(const gfxengine_job_t *j, int64_t x, int64_t y)
{
  int64_t s = j->size, ax = j->rect[0] + j->dx - s, bx = j->rect[2] + j->dx + s;
  int64_t ay = j->rect[1] + j->dy - s, by = j->rect[3] + j->dy + s, den = 16 * s * s;
  int64_t nx = (2 * x + 1 - 2 * ax) < (2 * bx - (2 * x + 1)) ? 2 * x + 1 - 2 * ax : 2 * bx - (2 * x + 1);
  int64_t ny = (2 * y + 1 - 2 * ay) < (2 * by - (2 * y + 1)) ? 2 * y + 1 - 2 * ay : 2 * by - (2 * y + 1);
  int64_t a = j->alpha > 255u ? 255 : j->alpha;

  nx = nx < 0 ? 0 : nx > 4 * s ? 4 * s : nx;
  ny = ny < 0 ? 0 : ny > 4 * s ? 4 * s : ny;
  return 255u - (uint32_t)((nx * ny * a * 2 + den) / (2 * den));
}

static void model(const gfxengine_job_t *j)
{
  const cpue_surface_t *d = lookup(j->dst), *s = lookup(j->src);
  uint32_t              a = j->alpha > 255u ? 255u : j->alpha;
  unsigned              n = j->clip_count == 0 ? 1 : j->clip_count;

  for (unsigned k = 0; k < n; k++) {
    int64_t c[4];

    if (j->op == GFXENGINE_JOB_SHADOW && j->clip_count == 0) {
      c[0] = j->rect[0] + j->dx - j->size; c[1] = j->rect[1] + j->dy - j->size;
      c[2] = j->rect[2] + j->dx + j->size; c[3] = j->rect[3] + j->dy + j->size;
    } else {
      const int32_t *q = j->clip_count == 0 ? j->rect : j->clips[k];
      c[0] = q[0]; c[1] = q[1]; c[2] = q[2]; c[3] = q[3];
    }
    for (int64_t y = 0; y < d->height; y++)
      for (int64_t x = 0; x < d->width; x++) {
        uint32_t *o = px(d, x, y);

        if (x < c[0] || x >= c[2] || y < c[1] || y >= c[3])
          continue;
        if (j->op != GFXENGINE_JOB_SHADOW &&
            (x < j->rect[0] || x >= j->rect[2] || y < j->rect[1] || y >= j->rect[3]))
          continue;
        switch (j->op) {
          case GFXENGINE_JOB_FILL:
            if (a != 0)
              *o = m_over(j->colour, *o, a);
            break;
          case GFXENGINE_JOB_BLEND: {
            int64_t  sx = j->sx + x - j->rect[0], sy = j->sy + y - j->rect[1];
            uint32_t p;

            if (a == 0 || sx < 0 || sy < 0 || sx >= s->width || sy >= s->height)
              break;
            p = *px(s, sx, sy);
            if (j->flags & GFXENGINE_JOB_SWAP_RB)
              p = swap_rb(p);
            if (j->flags & GFXENGINE_JOB_SRC_ALPHA)
              *o = m_over(p, *o, muld(a, p >> 24));
            else if (a == 255u)
              *o = p;
            else
              *o = m_over(p, *o, a);
            break;
          }
          case GFXENGINE_JOB_SCALE: {
            int64_t  w = j->rect[2] - j->rect[0], h = j->rect[3] - j->rect[1];
            uint32_t p;

            if (a == 0)
              break;
            p = bilinear(s, pos(j->sx, j->sw, x - j->rect[0], w), pos(j->sy, j->sh, y - j->rect[1], h));
            if (j->flags & GFXENGINE_JOB_SWAP_RB)
              p = swap_rb(p);
            *o = a == 255u ? p : m_over(p, *o, a);
            break;
          }
          case GFXENGINE_JOB_SHADOW: {
            uint32_t kk = shadow_k(j, x, y), v = *o;

            *o = (v & 0xFF000000u) | muld(v >> 16 & 0xFFu, kk) << 16 | muld(v >> 8 & 0xFFu, kk) << 8 |
                 muld(v & 0xFFu, kk);
            break;
          }
        }
      }
  }
}

/* --- the Wimp's own CPU paths, as Desktop.Wimp c.effects and c.surface have them --------- */

static struct { uint8_t *base; uint32_t pitch; } scr;

static uint32_t *px_at(int32_t x, int32_t y)
{
  return (uint32_t *)(void *)(scr.base + (uint64_t)y * scr.pitch) + x;
}

static void shadow_cpu(const int32_t r[4], int32_t s, int32_t dx, int32_t dy, uint32_t a,
                       const int32_t c[4])
{
  int64_t ax = r[0] + dx - s, bx = r[2] + dx + s, ay = r[1] + dy - s, by = r[3] + dy + s;
  int64_t den = 16 * (int64_t)s * s;

  for (int32_t y = c[1]; y < c[3]; y++) {
    int64_t   ny = (2 * y + 1 - 2 * ay) < (2 * by - (2 * y + 1)) ? 2 * y + 1 - 2 * ay
                                                              : 2 * by - (2 * y + 1);
    uint32_t *p = px_at(c[0], y);

    ny = ny < 0 ? 0 : ny > 4 * s ? 4 * s : ny;
    if (ny == 0)
      continue;
    for (int32_t x = c[0]; x < c[2]; x++, p++) {
      int64_t  nx = (2 * x + 1 - 2 * ax) < (2 * bx - (2 * x + 1)) ? 2 * x + 1 - 2 * ax
                                                                : 2 * bx - (2 * x + 1);
      uint32_t k, v = *p;

      nx = nx < 0 ? 0 : nx > 4 * s ? 4 * s : nx;
      if (nx == 0)
        continue;
      k = 255u - (uint32_t)((nx * ny * (int64_t)a * 2 + den) / (2 * den));
      *p = (v & 0xFF000000u) | muld(v >> 16 & 0xFFu, k) << 16 | muld(v >> 8 & 0xFFu, k) << 8 |
           muld(v & 0xFFu, k);
    }
  }
}

static void blend_cpu(const uint8_t *src, uint32_t stride, int32_t rx, int32_t ry, const int32_t c[4],
                      uint32_t a)
{
  for (int32_t y = c[1]; y < c[3]; y++) {
    const uint32_t *s = (const uint32_t *)(const void *)(src + (uint64_t)(y - ry) * stride) +
                        (c[0] - rx);
    uint32_t       *p = px_at(c[0], y);

    for (int32_t x = c[0]; x < c[2]; x++, p++, s++) {
      uint32_t v = *p, w = *s, out = 0;

      for (unsigned sh = 0; sh < 24; sh += 8) {
        uint32_t m = muld(w >> sh & 0xFFu, a) + muld(v >> sh & 0xFFu, 255u - a);

        out |= (m > 255u ? 255u : m) << sh;
      }
      *p = (v & 0xFF000000u) | out;
    }
  }
}

/* c.surface's unity opaque run onto a 32 bpp page (the top byte 0). */
static uint32_t as_page(uint32_t p, bool rgb_screen)
{
  return rgb_screen ? p & 0xFFFFFFu : (p >> 16 & 0xFFu) | (p & 0xFF00u) | (p & 0xFFu) << 16;
}

/* --- surfaces ------------------------------------------------------------------------------ */

static uint8_t *blocks[SURFS + 1];

static void make(uint32_t h, uint32_t w, uint32_t ht)
{
  uint32_t pad = (uint32_t)between(0, 3), lead = (uint32_t)between(0, 3);
  uint32_t stride = (w + pad) * 4u;

  free(blocks[h]);
  blocks[h] = malloc((size_t)stride * ht + 64u);
  surfs[h].base = blocks[h] + 16 + lead * 4u;
  surfs[h].stride = stride;
  surfs[h].width = w;
  surfs[h].height = ht;
  surfs[h].bytes = stride * ht;
  surfs[h].shared = true;
  for (uint32_t i = 0; i < stride * ht / 4u; i++)
    ((uint32_t *)(void *)surfs[h].base)[i] = rnd() ^ (rnd() << 16);
}

static void save(uint32_t h, uint8_t *to)
{
  memcpy(to, surfs[h].base, (size_t)surfs[h].stride * surfs[h].height);
}

static void load(uint32_t h, const uint8_t *from)
{
  memcpy(surfs[h].base, from, (size_t)surfs[h].stride * surfs[h].height);
}

/* --- random jobs ---------------------------------------------------------------------------- */

static void random_rect(int32_t r[4], uint32_t w, uint32_t h)
{
  int32_t x0 = between(-20, (int32_t)w + 5), y0 = between(-20, (int32_t)h + 5);

  r[0] = x0;
  r[1] = y0;
  r[2] = x0 + between(0, (int32_t)w + 30);
  r[3] = y0 + between(0, (int32_t)h + 30);
}

static void random_job(gfxengine_job_t *j, uint32_t dst, uint32_t src)
{
  const cpue_surface_t *d = &surfs[dst], *s = &surfs[src];
  static const uint32_t alphas[] = { 0, 1, 2, 64, 127, 128, 200, 254, 255, 255, 255, 300 };

  memset(j, 0, sizeof *j);
  j->op = (uint32_t)between(0, 3);
  j->dst = dst;
  j->src = src;
  j->alpha = alphas[rnd() % (sizeof alphas / sizeof alphas[0])];
  j->colour = rnd() ^ (rnd() << 16);
  j->flags = rnd() & 3u;
  random_rect(j->rect, d->width, d->height);
  j->sx = between(-4, (int32_t)s->width + 2);
  j->sy = between(-4, (int32_t)s->height + 2);
  if (j->op == GFXENGINE_JOB_SCALE) {
    j->flags &= ~GFXENGINE_JOB_SRC_ALPHA;
    j->sx = between(-3 * 65536, (int32_t)s->width << 16);
    j->sy = between(-3 * 65536, (int32_t)s->height << 16);
    j->sw = between(1, (int32_t)s->width * 3) << 16 | (int32_t)(rnd() & 0xFFFFu);
    j->sh = between(1, (int32_t)s->height * 3) << 16 | (int32_t)(rnd() & 0xFFFFu);
  }
  if (j->op == GFXENGINE_JOB_SHADOW) {
    j->size = between(1, 40);
    j->dx = between(-10, 10);
    j->dy = between(-10, 10);
  }
  j->clip_count = (uint32_t)(rnd() % 3u == 0 ? 0 : between(1, (int32_t)GFXENGINE_JOB_CLIPS));
  for (uint32_t k = 0; k < j->clip_count; k++)
    random_rect(j->clips[k], d->width, d->height);
}

/* --- the checks ---------------------------------------------------------------------------- */

static cpue_scratch_t scratch;

static void band_up(const gfxengine_job_t *jobs, unsigned n, uint32_t h, const cpue_rows_t *r)
{
  int32_t cuts[40], m = 0, order[40];

  cuts[m++] = 0;
  while (m < 38 && rnd() % 3u != 0)
    cuts[m++] = between(0, (int32_t)h);
  cuts[m++] = (int32_t)h;
  for (int a = 0; a < m; a++)
    for (int b = a + 1; b < m; b++)
      if (cuts[b] < cuts[a]) {
        int32_t t = cuts[a];
        cuts[a] = cuts[b];
        cuts[b] = t;
      }
  for (int i = 0; i < m - 1; i++)
    order[i] = i;
  for (int i = m - 2; i > 0; i--) {
    int k = (int)(rnd() % (uint32_t)(i + 1)), t = order[i];
    order[i] = order[k];
    order[k] = t;
  }
  for (int i = 0; i < m - 1; i++)
    cpue_band(jobs, n, cuts[order[i]], cuts[order[i] + 1], lookup, r, &scratch);
}

static void test_muld(void)
{
  unsigned bad = 0;

  for (uint32_t a = 0; a < 256; a++)
    for (uint32_t b = 0; b < 256; b++) {
      uint32_t t = a * b + 128u;
      bad += ((t + (t >> 8)) >> 8) != muld(a, b);
    }
  check(bad == 0, "muld's vector form for every a and b");
}

static void test_wimp(void)
{
  unsigned bad_blend = 0, bad_shadow = 0, bad_copy = 0;

  for (int it = 0; it < 300; it++) {
    uint32_t w = (uint32_t)between(1, 200), h = (uint32_t)between(1, 120);
    int32_t  c[4];
    gfxengine_job_t j;
    static uint8_t a[1 << 20], b[1 << 20];

    make(1, w, h);
    make(2, w, h);
    save(1, a);
    memset(&j, 0, sizeof j);
    c[0] = between(0, (int32_t)w - 1); c[2] = between(c[0] + 1, (int32_t)w);
    c[1] = between(0, (int32_t)h - 1); c[3] = between(c[1] + 1, (int32_t)h);
    scr.base = surfs[1].base;
    scr.pitch = surfs[1].stride;
    /* BLEND below 255: blend_cpu with the source's rectangle the whole of surface 2. */
    j.op = GFXENGINE_JOB_BLEND; j.dst = 1; j.src = 2; j.alpha = (uint32_t)between(0, 254);
    j.rect[2] = (int32_t)w; j.rect[3] = (int32_t)h; j.clip_count = 1;
    memcpy(j.clips[0], c, sizeof c);
    cpue_band(&j, 1, 0, (int32_t)h, lookup, &cpue_rows_c, &scratch);
    save(1, b);
    load(1, a);
    blend_cpu(surfs[2].base, surfs[2].stride, 0, 0, c, j.alpha);
    bad_blend += memcmp(b, surfs[1].base, (size_t)surfs[1].stride * h) != 0;
    /* SHADOW: shadow_cpu. */
    load(1, a);
    memset(&j, 0, sizeof j);
    j.op = GFXENGINE_JOB_SHADOW; j.dst = 1; j.size = between(1, 30); j.alpha = (uint32_t)between(0, 255);
    j.dx = between(-8, 8); j.dy = between(-8, 8);
    j.rect[0] = between(-10, (int32_t)w); j.rect[1] = between(-10, (int32_t)h);
    j.rect[2] = j.rect[0] + between(1, 100); j.rect[3] = j.rect[1] + between(1, 100);
    j.clip_count = 1;
    memcpy(j.clips[0], c, sizeof c);
    cpue_band(&j, 1, 0, (int32_t)h, lookup, &cpue_rows_c, &scratch);
    save(1, b);
    load(1, a);
    shadow_cpu(j.rect, j.size, j.dx, j.dy, j.alpha, c);
    bad_shadow += memcmp(b, surfs[1].base, (size_t)surfs[1].stride * h) != 0;
    /* COPY (BLEND at 255, red and blue swapped or not): c.surface's run, bar the top byte. */
    for (int rgb = 0; rgb < 2; rgb++) {
      load(1, a);
      memset(&j, 0, sizeof j);
      j.op = GFXENGINE_JOB_BLEND; j.dst = 1; j.src = 2; j.alpha = 255;
      j.flags = rgb ? 0u : GFXENGINE_JOB_SWAP_RB;
      j.rect[2] = (int32_t)w; j.rect[3] = (int32_t)h; j.clip_count = 1;
      memcpy(j.clips[0], c, sizeof c);
      cpue_band(&j, 1, 0, (int32_t)h, lookup, &cpue_rows_c, &scratch);
      for (int32_t y = c[1]; y < c[3]; y++)
        for (int32_t x = c[0]; x < c[2]; x++)
          bad_copy += (*px(&surfs[1], x, y) & 0xFFFFFFu) != as_page(*px(&surfs[2], x, y), rgb != 0);
    }
  }
  check(bad_blend == 0, "BLEND below 255 is the Wimp's blend_cpu, every byte (300 cases)");
  check(bad_shadow == 0, "SHADOW is the Wimp's shadow_cpu, every byte (300 cases)");
  check(bad_copy == 0, "a COPY is c.surface's opaque run on RGB and BGR pages (600 cases)");
}

static void test_variant(const cpue_rows_t *r, int rounds)
{
  static uint8_t   want[SURFS + 1][1 << 20], start[SURFS + 1][1 << 20];
  unsigned         bad = 0, jobs_run = 0, by_op[4] = { 0 };
  char             line[160];

  for (int it = 0; it < rounds; it++) {
    gfxengine_job_t chain[6];
    unsigned        n = (unsigned)between(1, 6), made = 0;

    for (uint32_t h = 1; h <= SURFS; h++) {
      uint32_t w = rnd() % 8u == 0 ? (uint32_t)between(300, 700) : (uint32_t)between(1, 120);
      make(h, w, (uint32_t)between(1, 90));
      save(h, start[h]);
    }
    for (unsigned k = 0; k < n; k++) {
      uint32_t dst = (uint32_t)between(1, 2), src = (uint32_t)between(3, 4);

      random_job(&chain[made], dst, src);
      if (cpue_job_ok(&chain[made], lookup))
        by_op[chain[made++].op]++;
    }
    for (unsigned k = 0; k < made; k++)
      model(&chain[k]);
    for (uint32_t h = 1; h <= SURFS; h++) {
      save(h, want[h]);
      load(h, start[h]);
    }
    /* Each destination's rows: the bands cover the tallest. */
    band_up(chain, made, surfs[1].height > surfs[2].height ? surfs[1].height : surfs[2].height, r);
    for (uint32_t h = 1; h <= SURFS; h++)
      bad += memcmp(want[h], surfs[h].base, (size_t)surfs[h].stride * surfs[h].height) != 0;
    jobs_run += made;
  }
  snprintf(line, sizeof line, "%s: %d random chains (%u jobs: %u fills, %u blends, %u scales, %u "
           "shadows) in random bands, every byte as the model's", r->name, rounds, jobs_run,
           by_op[0], by_op[1], by_op[2], by_op[3]);
  check(bad == 0, line);
  if (bad == 0)
    printf("ok: %s\n", line);
}

/* --- timings -------------------------------------------------------------------------------- */

static double now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void time_variant(const cpue_rows_t *r)
{
  static const char *names[] = { "fill 50%", "blend 50%", "copy", "blend src alpha", "copy swap",
                                 "scale x2", "shadow 16" };
  gfxengine_job_t j;

  for (unsigned t = 0; t < sizeof names / sizeof names[0]; t++) {
    double best = 1e9;

    memset(&j, 0, sizeof j);
    j.dst = 1; j.src = 2;
    j.rect[2] = 1920; j.rect[3] = 1080;
    switch (t) {
      case 0: j.op = GFXENGINE_JOB_FILL; j.alpha = 128; j.colour = 0x336699; break;
      case 1: j.op = GFXENGINE_JOB_BLEND; j.alpha = 128; break;
      case 2: j.op = GFXENGINE_JOB_BLEND; j.alpha = 255; break;
      case 3: j.op = GFXENGINE_JOB_BLEND; j.alpha = 255; j.flags = GFXENGINE_JOB_SRC_ALPHA; break;
      case 4: j.op = GFXENGINE_JOB_BLEND; j.alpha = 255; j.flags = GFXENGINE_JOB_SWAP_RB; break;
      case 5: j.op = GFXENGINE_JOB_SCALE; j.alpha = 255; j.sw = 960 << 16; j.sh = 540 << 16; break;
      case 6: j.op = GFXENGINE_JOB_SHADOW; j.alpha = 128; j.size = 16;
              j.rect[0] = 200; j.rect[1] = 200; j.rect[2] = 1700; j.rect[3] = 900;
              j.clip_count = 1; j.clips[0][2] = 1920; j.clips[0][3] = 1080; break;
    }
    for (int k = 0; k < 3; k++) {
      double a = now();

      cpue_band(&j, 1, 0, 1080, lookup, r, &scratch);
      a = now() - a;
      best = a < best ? a : best;
    }
    printf("time: %-5s %-16s %7.2f ns a pixel (1920 x 1080, best of 3)\n", r->name, names[t],
           best * 1e9 / (1920.0 * 1080.0));
  }
}

int main(int argc, char **argv)
{
  bool sve2 = (getauxval(AT_HWCAP) & HWCAP_SVE) != 0 && (getauxval(AT_HWCAP2) & HWCAP2_SVE2) != 0;

  test_muld();
  test_wimp();
  test_variant(&cpue_rows_c, 1500);
  test_variant(&cpue_rows_neon, 1500);
  if (sve2) {
    unsigned vl;

    __asm__ volatile(".arch_extension sve\n\trdvl %0, #1" : "=r"(vl));
    printf("SVE2 here, vectors of %u bits\n", vl * 8u);
    test_variant(&cpue_rows_sve2, 1500);
  } else {
    printf("no SVE2 here: its rows not run\n");
  }
  if (argc > 1 && strcmp(argv[1], "time") == 0) {
    make(1, 1920, 1080);
    make(2, 1920, 1080);
    time_variant(&cpue_rows_c);
    time_variant(&cpue_rows_neon);
    if (sve2)
      time_variant(&cpue_rows_sve2);
  }
  printf("%u checks, %u failed\n", checks, failures);
  return failures != 0;
}
