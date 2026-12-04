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
/* notosanstest: the Modern theme's desktop font, NotoSans.Regular and
 * NotoSans.Bold as Sources.SystemRes.DesktopBoot.Themes.mkfont makes them
 * (04/12/2026), read back by c.outlines, c.encoding and c.raster.
 *
 * Every Latin 1 character the encoding maps (font_map_strict) that Noto
 * has must have an outline that renders, a width, and a box that holds
 * its ink; the winding must be non-zero (TrueType's) so the counters of
 * "o", "e", "B" are holes and the overlaps of composites are not.  With
 * an output name it also writes a line of text in both fonts at 16 and
 * 32 pixels to the em (12 and 24 point at 96 dpi), black ink on white,
 * as a PGM, to be compared with the TrueType rendered by FreeType.
 *
 *   notosanstest <fonts directory> [<out.pgm>]
 *
 * The fonts directory holds Base0, Latin1 and Encodings (the Font
 * Manager's Resources.UK.Fonts) and NotoSans (GNUmakefile links them). */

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

/* Latin 1 characters Base0 names but Noto Sans has no glyph for: the
 * ornaments of 135 to 139 (Acorn's own). */
static int absent(unsigned c)
{
  return c >= 135 && c <= 139;
}

static font_bitmap_t bm;

/* The ink rows and columns of a rendering, as pixels from the pen. */
static int ink(int *x0, int *y0, int *x1, int *y1)
{
  int any = 0;

  for (unsigned y = 0; y < bm.height; y++)
    for (unsigned x = 0; x < bm.width; x++)
      if (bm.cover[y * bm.width + x] != 0) {
        int px = bm.left + (int)x, py = bm.top - 1 - (int)y;

        if (!any || px < *x0) *x0 = px;
        if (!any || px > *x1) *x1 = px;
        if (!any || py < *y0) *y0 = py;
        if (!any || py > *y1) *y1 = py;
        any = 1;
      }
  return any;
}

static void check_font(const font_t *f, const char *name)
{
  char what[160];

  snprintf(what, sizeof what, "%s: design size %u, non-zero winding %d", name,
           (unsigned)f->design, f->non_zero);
  check(f->design == 1000 && f->non_zero, what);
  for (unsigned c = 32; c < 256; c++) {
    unsigned       code = font_map_strict(f, c);
    font_outline_t o;
    int32_t        w, h;
    int            x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    if (code == FONT_NO_GLYPH || absent(c))
      continue;
    font_char_width(f, code, &w, &h);
    snprintf(what, sizeof what, "%s: character %u has width %d", name, c, (int)w);
    check(w > 0 && w < 1500, what);
    if (c == 32 || c == 160)
      continue;
    snprintf(what, sizeof what, "%s: character %u (internal %u) has an outline", name, c, code);
    check(font_glyph(f, code, &o), what);
    snprintf(what, sizeof what, "%s: character %u renders at 32 pixels", name, c);
    check(font_render(f, code, 32, 32, 0, 0, &bm) && ink(&x0, &y0, &x1, &y1), what);
    /* The ink inside the box the file gives, a pixel's slack. */
    snprintf(what, sizeof what, "%s: character %u ink %d,%d..%d,%d outside its box %d,%d+%d,%d",
             name, c, x0, y0, x1, y1, (int)o.x0, (int)o.y0, (int)o.xs, (int)o.ys);
    check(x0 * 1000 >= (o.x0 - 32) * 32 && (x1 + 1) * 1000 <= (o.x0 + o.xs + 32) * 32 &&
          y0 * 1000 >= (o.y0 - 32) * 32 && (y1 + 1) * 1000 <= (o.y0 + o.ys + 32) * 32, what);
  }
  /* The counter of an "o" is a hole: the middle of the letter at 64
   * pixels is not inked. */
  if (font_render(f, font_map_strict(f, 'o'), 64, 64, 0, 0, &bm)) {
    unsigned mx = bm.width / 2, my = bm.height / 2;

    snprintf(what, sizeof what, "%s: the counter of 'o' is filled (%u)", name,
             bm.cover[my * bm.width + mx]);
    check(bm.cover[my * bm.width + mx] == 0, what);
  } else
    check(0, "'o' renders at 64 pixels");
}

/* --- a line of text, for the eye ----------------------------------------- */

#define W 1100
#define H 200
static unsigned char canvas[H][W];

/* The text at pixel size px, its baseline at y (rows down from the top),
 * pens placed to a quarter pixel as the cache's sub-pixel positions are. */
static void line(const font_t *f, const char *latin1, unsigned px, int y)
{
  int pen = 4 * 8;                         /* quarter pixels */

  for (const unsigned char *s = (const unsigned char *)latin1; *s != 0; s++) {
    unsigned code = font_map(f, *s);
    int32_t  w, h;

    if (font_render(f, code, px, px, (unsigned)(pen & 3), 0, &bm))
      for (unsigned r = 0; r < bm.height; r++)
        for (unsigned c = 0; c < bm.width; c++) {
          int cx = pen / 4 + bm.left + (int)c, cy = y - bm.top + (int)r;
          unsigned v;

          if (cx < 0 || cx >= W || cy < 0 || cy >= H)
            continue;
          v = canvas[cy][cx] + bm.cover[r * bm.width + c];
          canvas[cy][cx] = (unsigned char)(v > 255 ? 255 : v);
        }
    font_char_width(f, code, &w, &h);
    pen += (int)(((int64_t)w * px * 4 + 500) / 1000);
  }
}

int main(int argc, char **argv)
{
  static font_t      fonts[2];
  static const char *names[] = { "NotoSans.Regular", "NotoSans.Bold" };
  /* "The quick brown fox, Filer 0123 £€": the pound is Latin 1's 163,
   * the euro RISC OS Latin 1's 128. */
  static const char  text[] = "The quick brown fox, Filer 0123 \xA3\x80";

  if (argc != 2 && argc != 3) {
    fprintf(stderr, "notosanstest <fonts> [<out.pgm>]\n");
    return 2;
  }
  riscos_fonts = argv[1];
  for (unsigned n = 0; n < 2; n++) {
    if (font_open_files(&fonts[n], names[n]) != NULL) {
      printf("FAIL: %s is not in %s\n", names[n], argv[1]);
      return 1;
    }
    check_font(&fonts[n], names[n]);
  }
  if (argc == 3) {
    FILE *out = fopen(argv[2], "wb");

    line(&fonts[0], text, 16, 30);
    line(&fonts[1], text, 16, 60);
    line(&fonts[0], text, 32, 110);
    line(&fonts[1], text, 32, 160);
    if (out == NULL) {
      printf("FAIL: cannot write %s\n", argv[2]);
      return 1;
    }
    fprintf(out, "P5\n%d %d\n255\n", W, H);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        fputc(255 - canvas[y][x], out);
    fclose(out);
  }
  printf("notosanstest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
