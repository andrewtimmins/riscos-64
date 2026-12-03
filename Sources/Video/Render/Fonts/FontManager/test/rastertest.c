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
/* rastertest: c.raster's scaling across and down (03/12/2026).
 *
 * A character asked for wider than it is tall, in pixels, must be filled
 * that wide.  Hopper's title font is 45 by 19 points in MODE 13, at 90
 * by 45 dpi (180 >> eig, s.Fonts03 defaultres): 56 by 11 pixels to the
 * em.  The fill used the em's height across as well as down, so the ink
 * was a fifth of its box wide while the advances were right.  Here the
 * ink of a character at 56 by 11 is measured against the same character
 * at 56 by 56 (as wide) and 11 by 11 (as tall).
 *
 *   rastertest <the tree's Resources/UK/Fonts> */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "riscos.h"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAIL: %s\n", what);
  }
}

/* The ink: the first and last column and row with any coverage. */
typedef struct { int width, height; } ink_t;

static ink_t ink(const font_t *f, unsigned c, uint32_t xp, uint32_t yp)
{
  static font_bitmap_t bm;
  ink_t                out = { 0, 0 };
  int                  x0 = -1, x1 = -1, y0 = -1, y1 = -1;

  if (!font_render(f, font_map(f, c), xp, yp, 0, 0, &bm))
    return out;
  for (unsigned y = 0; y < bm.height; y++)
    for (unsigned x = 0; x < bm.width; x++)
      if (bm.cover[y * bm.width + x] != 0) {
        if (x0 < 0 || (int)x < x0) x0 = (int)x;
        if ((int)x > x1) x1 = (int)x;
        if (y0 < 0 || (int)y < y0) y0 = (int)y;
        if ((int)y > y1) y1 = (int)y;
      }
  if (x0 >= 0) {
    out.width = x1 - x0 + 1;
    out.height = y1 - y0 + 1;
  }
  return out;
}

int main(int argc, char **argv)
{
  static font_t f;
  static const char *const names[] = { "Trinity.Bold.Italic", "Trinity.Medium" };
  static const char        chars[] = "HoperM";
  char                     what[128];

  if (argc != 2) {
    fprintf(stderr, "rastertest <fonts>\n");
    return 2;
  }
  riscos_fonts = argv[1];
  for (unsigned n = 0; n < sizeof names / sizeof names[0]; n++) {
    memset(&f, 0, sizeof f);
    if (font_open_files(&f, names[n]) != NULL) {
      printf("FAIL: %s is not in %s\n", names[n], argv[1]);
      return 1;
    }
    for (const char *c = chars; *c != 0; c++) {
      ink_t wide = ink(&f, (unsigned char)*c, 56, 11);
      ink_t square = ink(&f, (unsigned char)*c, 56, 56);
      ink_t small = ink(&f, (unsigned char)*c, 11, 11);

      snprintf(what, sizeof what, "%s '%c' at 56x11 is %d wide, at 56x56 %d", names[n], *c,
               wide.width, square.width);
      check(wide.width >= square.width - 2 && wide.width <= square.width + 2, what);
      snprintf(what, sizeof what, "%s '%c' at 56x11 is %d tall, at 11x11 %d", names[n], *c,
               wide.height, small.height);
      check(wide.height >= small.height - 1 && wide.height <= small.height + 1, what);
    }
  }
  printf("rastertest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
