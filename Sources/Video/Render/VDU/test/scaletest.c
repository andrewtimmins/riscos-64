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

/* scaletest.c: the scaled sprite rows by a column map (h.putscalev)
 * against c.putscaled's row_scaled, the port of SpriteExtend's PutScaled
 * loop, copied here as it is for the two cases the map takes: a 32-bit
 * sprite with no table and an 8-bit one through a wide table, an
 * unmasked store onto 32 bits a pixel.  Random scales (reduced as
 * put_scaled reduces them), start counts, widths and alignments; the
 * map's plain rows and the NEON rows each byte for byte.  With "time",
 * each way over a 640-pixel sprite at two and at 5/3. */

#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "putscalev.h"

/* --- row_scaled, as c.putscaled has it, for T_NONE and T_WIDE, o 32, no mask, a store ---- */

static uint32_t fetch(const uint8_t *row, uint32_t bit, uint32_t pixmask)
{
  const uint32_t *word = (const uint32_t *)(const void *)row;

  return (word[bit >> 5] >> (bit & 31u)) & pixmask;
}

static void row_scaled(uint32_t *out, const uint8_t *in, uint32_t in_bit0, uint32_t in_bpp,
                       const uint32_t *words, int32_t xcount, int32_t xmag, int32_t xdiv,
                       unsigned xsize)
{
  uint32_t bit = in_bit0, pixmask = in_bpp >= 32 ? 0xFFFFFFFFu : (1u << in_bpp) - 1u;
  int32_t  count = xcount;
  unsigned i = 0, left = xsize;

  while (left > 0) {
    uint32_t v = fetch(in, bit, pixmask);

    if (words != NULL)
      v = words[v];
    while (left > 0 && count >= xdiv) {
      count -= xdiv;
      out[i] = v;
      i++;
      left--;
    }
    count += xmag;
    bit += in_bpp;
  }
}

static uint64_t seed = 88172645463325252ull;

static uint32_t rnd(void)
{
  seed ^= seed << 13;
  seed ^= seed >> 7;
  seed ^= seed << 17;
  return (uint32_t)(seed >> 11);
}

static void reduce(int32_t *mag, int32_t *div, int32_t *count)
{
  while ((*mag & 1) == 0 && (*div & 1) == 0 && (*count & 1) == 0) {
    *mag >>= 1;
    *div >>= 1;
    *count >>= 1;
  }
}

static uint32_t map[PUTSCALE_MAP_MOST], want[PUTSCALE_MAP_MOST + 8], got[PUTSCALE_MAP_MOST + 8];
static uint32_t words[256], image[4096 + 64];

static double now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
  unsigned bad_c = 0, bad_v = 0, cases = 0;

  for (unsigned i = 0; i < 256; i++)
    words[i] = rnd() ^ rnd() << 16;
  for (unsigned i = 0; i < sizeof image / 4; i++)
    image[i] = rnd() ^ rnd() << 16;
  for (int it = 0; it < 20000; it++) {
    bool     wide = (rnd() & 1u) != 0;
    uint32_t bpp = wide ? 8u : 32u;
    int32_t  xmag = (int32_t)(rnd() % 9u) + 1, xdiv = (int32_t)(rnd() % 9u) + 1, xcount;
    unsigned in_w = rnd() % 600u + 1u, xskip, xsize, total, rem, xin0;
    uint32_t first = wide ? (rnd() % 4u) * 8u : 0u, in_bit0;

    if (xmag == xdiv)
      xmag++;
    if (xmag % xdiv == 0) {
      xmag /= xdiv;
      xdiv = 1;
    }
    /* put_scaled's x clip, with a random number of pixels clipped off the left. */
    total = (unsigned)(((uint64_t)in_w * (uint32_t)xmag) / (uint32_t)xdiv);
    if (total == 0)
      continue;
    xskip = rnd() % total;
    xsize = total - xskip - (rnd() % (total - xskip));
    if (xsize == 0 || xsize > PUTSCALE_MAP_MOST)
      continue;
    rem = xskip * (uint32_t)xdiv;
    xin0 = rem / (uint32_t)xmag;
    xcount = xmag - (int32_t)(rem % (uint32_t)xmag);
    reduce(&xmag, &xdiv, &xcount);
    in_bit0 = first + xin0 * bpp;
    row_scaled(want, (const uint8_t *)image, in_bit0, bpp, wide ? words : NULL, xcount, xmag, xdiv,
               xsize);
    putscale_xmap(map, xsize, xcount, xmag, xdiv);
    /* c.putscaled's plain row. */
    if (wide) {
      const uint8_t *src = (const uint8_t *)image + in_bit0 / 8u;
      for (unsigned i = 0; i < xsize; i++)
        got[i] = words[src[map[i]]];
    } else {
      const uint32_t *src = image + in_bit0 / 32u;
      for (unsigned i = 0; i < xsize; i++)
        got[i] = src[map[i]];
    }
    bad_c += memcmp(want, got, xsize * 4u) != 0;
    got[xsize] = 0xDEADBEEFu;
    if (wide)
      putscalev_wide8(got, (const uint8_t *)image + in_bit0 / 8u, map, xsize, words);
    else
      putscalev_none32(got, image + in_bit0 / 32u, map, xsize);
    bad_v += memcmp(want, got, xsize * 4u) != 0 || got[xsize] != 0xDEADBEEFu;
    cases++;
  }
  printf("%s: %u random scaled rows (32-bit and 8-bit through a wide table): the map's plain "
         "rows %u differ, NEON's %u differ from row_scaled\n",
         bad_c == 0 && bad_v == 0 ? "ok" : "FAIL", cases, bad_c, bad_v);
  if (argc > 1 && strcmp(argv[1], "time") == 0) {
    static const int32_t scales[2][2] = { { 2, 1 }, { 5, 3 } };

    for (unsigned s = 0; s < 2; s++)
      for (int wide = 0; wide < 2; wide++) {
        int32_t  mag = scales[s][0], div = scales[s][1];
        unsigned xsize = (unsigned)(640 * mag / div);
        double   t[3] = { 1e9, 1e9, 1e9 };

        putscale_xmap(map, xsize, mag, mag, div);
        for (int k = 0; k < 5; k++)
          for (int way = 0; way < 3; way++) {
            double a = now();

            for (int r = 0; r < 200; r++) {
              if (way == 0)
                row_scaled(got, (const uint8_t *)image, 0, wide ? 8 : 32, wide ? words : NULL, mag,
                           mag, div, xsize);
              else if (way == 1 && wide)
                for (unsigned i = 0; i < xsize; i++)
                  got[i] = words[((const uint8_t *)image)[map[i]]];
              else if (way == 1)
                for (unsigned i = 0; i < xsize; i++)
                  got[i] = image[map[i]];
              else if (wide)
                putscalev_wide8(got, (const uint8_t *)image, map, xsize, words);
              else
                putscalev_none32(got, image, map, xsize);
              __asm__ volatile("" : : "r"(got) : "memory");
            }
            a = (now() - a) / (200.0 * xsize);
            t[way] = a < t[way] ? a : t[way];
          }
        printf("time: %s sprite at %d/%d: row_scaled %.2f, map plain %.2f, map NEON %.2f ns an "
               "output pixel\n", wide ? "8-bit (wide table)" : "32-bit", mag, div, t[0] * 1e9,
               t[1] * 1e9, t[2] * 1e9);
      }
  }
  return bad_c != 0 || bad_v != 0;
}
