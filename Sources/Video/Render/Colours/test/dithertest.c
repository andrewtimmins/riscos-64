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
/* dithertest: c.dither (03/12/2026).  The expected words are worked
 * through by hand from s.Dither's registers: getpatternmono's 0 to 16
 * brightness against its matrix, getpatterncolour's error carried on,
 * sort and diagonal, getpatterncolour16's masked colours. */

#include <stdio.h>
#include <stdint.h>

#include "dither.h"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAIL: %s\n", what);
  }
}

#define RGB(r, g, b) ((uint32_t)(r) << 8 | (uint32_t)(g) << 16 | (uint32_t)(b) << 24)

/* A palette searched entry by entry, as FindCol with the default
 * loadings (squared error, red 2, green 4, blue 1), the lowest index
 * winning a tie. */
typedef struct { const uint32_t *c; unsigned n; } pal_t;

static uint32_t best(const void *ctx, uint32_t phys)
{
  const pal_t *p = ctx;
  uint32_t     bestd = 0xFFFFFFFFu, at = 0;

  for (unsigned i = p->n; i-- > 0;) {
    int32_t  dr = (int32_t)((phys >> 8) & 255) - (int32_t)((p->c[i] >> 8) & 255);
    int32_t  dg = (int32_t)((phys >> 16) & 255) - (int32_t)((p->c[i] >> 16) & 255);
    int32_t  db = (int32_t)(phys >> 24) - (int32_t)(p->c[i] >> 24);
    uint32_t d = (uint32_t)(2 * dr * dr + 4 * dg * dg + db * db);

    if (d <= bestd) {
      bestd = d;
      at = i;
    }
  }
  return at;
}

/* 16 bits a pixel, 565 with red at the bottom (&xBGR). */
static uint32_t best565(const void *ctx, uint32_t phys)
{
  (void)ctx;
  return ((phys >> 8) & 255) >> 3 | (((phys >> 16) & 255) >> 2) << 5 |
         ((phys >> 24) >> 3) << 11;
}

static unsigned bits(uint32_t w)
{
  unsigned n = 0;

  for (; w != 0; w &= w - 1)
    n++;
  return n;
}

static void mono(void)
{
  uint32_t rows[4];
  unsigned set = 0;

  ct_dither_mono(0, RGB(255, 255, 255), rows);
  check(rows[0] == 0xFFFFFFFFu && rows[3] == 0xFFFFFFFFu, "mono: white is all set");
  ct_dither_mono(0, RGB(0, 0, 0), rows);
  check(rows[0] == 0 && rows[1] == 0 && rows[2] == 0 && rows[3] == 0, "mono: black is clear");
  /* Grey 128: X = 255*128 + &7F = 32767; (&101*X + &100) DIV &10000 = 128;
   * 128 * &10F5C >> 20 = 8, so the eight thresholds below 8 toggle. */
  ct_dither_mono(0, RGB(128, 128, 128), rows);
  for (unsigned i = 0; i < 4; i++)
    set += bits(rows[i] & 0xFu);
  check(set == 8, "mono: grey 128 is 8 of 16");
  /* Row 3 is made first, from 15,7,13,5 against 8: bits 1 and 3. */
  check(rows[3] == 0xAAAAAAAAu, "mono: row 3 from the matrix's first four");
  /* Row 0 last, from 0,8,2,10: bits 0 and 2. */
  check(rows[0] == 0x55555555u, "mono: row 0 from the matrix's last four");
  /* Black nearest colour 1: the background word is all ones. */
  ct_dither_mono(1, RGB(0, 0, 0), rows);
  check(rows[0] == 0xFFFFFFFFu, "mono: black as colour 1");
}

static void colour(void)
{
  static const uint32_t bw[4] = { RGB(0, 0, 0), RGB(255, 255, 255), RGB(0, 0, 0),
                                  RGB(255, 255, 255) };
  static const uint32_t sixteen[16] = {
    RGB(0, 0, 0), RGB(255, 0, 0), RGB(0, 255, 0), RGB(255, 255, 0),
    RGB(0, 0, 255), RGB(255, 0, 255), RGB(0, 255, 255), RGB(255, 255, 255),
    RGB(0x44, 0x44, 0x44), RGB(0x88, 0x88, 0x88), RGB(0xCC, 0xCC, 0xCC), RGB(0, 0x44, 0),
    RGB(0, 0x88, 0), RGB(0, 0xCC, 0), RGB(0x44, 0, 0), RGB(0x88, 0, 0)
  };
  pal_t    p = { bw, 4 };
  uint32_t rows[4];

  /* Grey 128 at 2 bits a pixel between black and white: white (1), then
   * 2*128-255 = 1 black (0), 256-(255+0)/2 = 129 white, 256-510/3 = 86
   * black.  Sorted: white, white, black, black; the two whites alike,
   * so R6 = n0 | n2<<2 = 1, R7 = n3 | n1<<2 = 4, doubled to the word. */
  ct_dither_colour(bw, best, &p, 1, RGB(128, 128, 128), rows);
  check(rows[0] == 0x11111111u && rows[1] == 0x44444444u, "2bpp: grey checkerboard");
  check(rows[2] == rows[0] && rows[3] == rows[1], "2bpp: rows 2 and 3 repeat 0 and 1");

  /* A colour in the palette is solid. */
  p.c = sixteen;
  p.n = 16;
  ct_dither_colour(sixteen, best, &p, 2, RGB(0x88, 0x88, 0x88), rows);
  check(rows[0] == 0x99999999u && rows[1] == 0x99999999u, "4bpp: an entry is solid");

  /* At eight bits a pixel two pixels a row, doubled once. */
  ct_dither_colour(sixteen, best, &p, 3, RGB(0x88, 0x88, 0x88), rows);
  check(rows[0] == 0x09090909u && rows[1] == 0x09090909u, "8bpp: an entry is solid");

  /* Red 128: &880000 (15) is nearest; 2*128-136 = 120: 15 (16 from 136,
   * 52 from &44); 256-136 = 120 and again 120: 15.  Solid. */
  ct_dither_colour(sixteen, best, &p, 2, RGB(128, 0, 0), rows);
  check(rows[0] == 0xFFFFFFFFu && rows[1] == 0xFFFFFFFFu, "4bpp: near an entry is solid");

  /* Red 200 between &880000 (15) and &FF0000 (1): 1 first (55 from 255,
   * 64 from 136); then 400-255 = 145: 15; 400-(255+136)/2 = 205: 1;
   * 400-(255+136+255)/3 = 185: 15 (49 from 136, 70 from 255).  Sorted
   * &FF first: 1, 1, 15, 15, loaded 510, 510, 272, 272: the first two
   * equal, so R6 = n0 | n2<<4 = &F1, R7 = n3 | n1<<4 = &1F. */
  ct_dither_colour(sixteen, best, &p, 2, RGB(200, 0, 0), rows);
  check(rows[0] == 0xF1F1F1F1u && rows[1] == 0x1F1F1F1Fu, "4bpp: red 200 dithers");
}

static void colour16(void)
{
  uint32_t rows[4];
  uint32_t mask = ct_dither_mask16(65535, 1u << 7);

  check(mask == 0xF8FCF8u, "16bpp: 64K mask");
  check(ct_dither_mask16(4095, 0) == 0xF0F0F0u, "16bpp: 4K mask");
  check(ct_dither_mask16(65535, 0) == 0xF8F8F8u, "16bpp: 32K mask");

  /* A colour 565 holds exactly is solid: two pixels a word, not doubled
   * (16<<1 AND 31 is 0). */
  ct_dither_colour16(mask, best565, NULL, RGB(0xF8, 0xFC, 0xF8), rows);
  check(rows[0] == 0xFFFFFFFFu && rows[1] == rows[0], "16bpp: exact is solid");

  /* Red 4: masked 0 (pixel 0); 2*4-0 = 8 (pixel 1, masked 8); 8-(0+8)/2
   * = 4 (pixel 0, masked 0); 8-(0+8+0)/3 = 6 (pixel 0, masked 0).
   * Sorted: 8 first, then the three 0s; loaded 16, 0, 0, 0.  (0,1) is
   * 16, (0,2) and (0,3) are not less, (1,2) is 0: R6 = n1 | n0<<16 =
   * 1<<16, R7 = n3 | n2<<16 = 0. */
  ct_dither_colour16(mask, best565, NULL, RGB(4, 0, 0), rows);
  check(rows[0] == 0x00010000u && rows[1] == 0, "16bpp: red 4 is one pixel in four");
}

int main(void)
{
  mono();
  colour();
  colour16();
  printf("dithertest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
