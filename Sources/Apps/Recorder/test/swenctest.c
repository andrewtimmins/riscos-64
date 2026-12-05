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

/* swenctest: c.swenc on the host.  Makes frames of a desktop-like picture
 * (a backdrop, a window that moves, a counter that changes), &xBGR at
 * width x height, encodes them, and writes the stream and the YUV 4:2:0
 * the decoder must give back (what c.swenc says it decoded, swenc_decoded);
 * the GNUmakefile's test then decodes the stream with FFmpeg and compares.
 *
 *   swenctest <width> <height> <frames> <gop> <out.h264> <expected.yuv> [<quality>] */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "swenc.h"

static void picture(uint8_t *f, unsigned w, unsigned h, unsigned n)
{
  for (unsigned y = 0; y < h; y++)
    for (unsigned x = 0; x < w; x++) {
      uint8_t *p = f + ((size_t)y * w + x) * 4;
      p[0] = (uint8_t)(x * 255 / w);
      p[1] = (uint8_t)(y * 255 / h);
      p[2] = 0x80;
      p[3] = 0;
      if (x >= 20 + n * 5 && x < 120 + n * 5 && y >= 10 + n * 3 && y < 70 + n * 3)
        p[0] = p[1] = p[2] = (uint8_t)(0xF0 - ((x ^ y) & 0x10));
      /* A column of "text" that scrolls up three lines a frame: sharp
       * dark marks on white, as a document is. */
      if (x >= 8 && x < w / 3 && y >= 80 && y < h - 8) {
        unsigned ty = y + n * 3, cell = ((ty / 12) * 131u + (x / 7) * 17u) % 11u;
        bool     ink = cell < 7 && (ty % 12) >= 2 && (ty % 12) < 10 && ((x * 7 + ty * 3 + cell) % 5u) < 2;
        p[0] = p[1] = p[2] = ink ? 0x20 : 0xFF;
      }
      if (n % 3 == 0 && x >= w - 40 && y >= h - 20)
        p[0] = (uint8_t)(n * 37), p[1] = (uint8_t)(n * 11), p[2] = 0;
    }
}

/* The squared error of the decoded luma against the frame's own (BT.601,
 * as c.swenc converts), for the PSNR printed. */
static double luma_error(const uint8_t *f, const uint8_t *dec, unsigned w, unsigned h)
{
  double s = 0;
  for (unsigned i = 0; i < w * h; i++) {
    const uint8_t *p = f + (size_t)i * 4;
    int y = ((66 * p[0] + 129 * p[1] + 25 * p[2] + 128) >> 8) + 16, d = y - dec[i];
    s += (double)d * d;
  }
  return s;
}

int main(int argc, char **argv)
{
  unsigned w, h, frames, gop;
  uint8_t *f, *out, *dec;
  swenc_t *e;
  FILE    *s, *y;
  size_t   total = 0, keys = 0;
  double   err = 0;
  if (argc < 7)
    return 2;
  w = (unsigned)atoi(argv[1]), h = (unsigned)atoi(argv[2]), frames = (unsigned)atoi(argv[3]), gop = (unsigned)atoi(argv[4]);
  f = malloc((size_t)w * h * 4);
  dec = malloc((size_t)w * h * 3 / 2);
  e = swenc_open(w, h, false, gop);
  out = malloc(swenc_max_bytes(e));
  s = fopen(argv[5], "wb");
  y = fopen(argv[6], "wb");
  if (argc > 7)
    swenc_quality(e, atoi(argv[7]), 0, 0);
  if (f == NULL || dec == NULL || e == NULL || out == NULL || s == NULL || y == NULL)
    return 1;
  for (unsigned n = 0; n < frames; n++) {
    bool   key = false;
    size_t bytes;
    picture(f, w, h, n);
    bytes = swenc_frame(e, f, w * 4, false, out, swenc_max_bytes(e), &key);
    if (bytes == 0)
      return 1;
    fwrite(out, 1, bytes, s);
    swenc_decoded(e, dec, dec + (size_t)w * h, dec + (size_t)w * h + (size_t)w * h / 4);
    fwrite(dec, 1, (size_t)w * h * 3 / 2, y);
    err += luma_error(f, dec, w, h);
    total += bytes;
    keys += key;
  }
  fclose(s);
  fclose(y);
  printf("swenctest: %u frames (%zu key) %ux%u, %zu bytes, luma PSNR %.1f dB\n", frames, keys, w, h, total,
         err == 0 ? 99.0 : 10.0 * log10(255.0 * 255.0 * w * h * frames / err));
  swenc_close(e);
  return 0;
}
