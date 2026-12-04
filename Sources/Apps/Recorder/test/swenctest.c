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
 * the decoder must give back (the same conversion as c.swenc's); the
 * GNUmakefile's test then decodes the stream with FFmpeg and compares.
 *
 *   swenctest <width> <height> <frames> <gop> <out.h264> <expected.yuv> */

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
      if (n % 3 == 0 && x >= w - 40 && y >= h - 20)
        p[0] = (uint8_t)(n * 37), p[1] = (uint8_t)(n * 11), p[2] = 0;
    }
}

static void expect(FILE *o, const uint8_t *f, unsigned w, unsigned h)
{
  for (unsigned y = 0; y < h; y++)
    for (unsigned x = 0; x < w; x++) {
      const uint8_t *p = f + ((size_t)y * w + x) * 4;
      fputc(((66 * p[0] + 129 * p[1] + 25 * p[2] + 128) >> 8) + 16, o);
    }
  for (unsigned c = 0; c < 2; c++)
    for (unsigned y = 0; y < h / 2; y++)
      for (unsigned x = 0; x < w / 2; x++) {
        int r = 0, g = 0, b = 0;
        for (unsigned k = 0; k < 4; k++) {
          const uint8_t *p = f + ((size_t)(y * 2 + (k >> 1)) * w + x * 2 + (k & 1)) * 4;
          r += p[0], g += p[1], b += p[2];
        }
        r = (r + 2) >> 2, g = (g + 2) >> 2, b = (b + 2) >> 2;
        fputc(c == 0 ? ((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128 : ((112 * r - 94 * g - 18 * b + 128) >> 8) + 128, o);
      }
}

int main(int argc, char **argv)
{
  unsigned w, h, frames, gop;
  uint8_t *f, *out;
  swenc_t *e;
  FILE    *s, *y;
  size_t   total = 0, keys = 0;
  if (argc < 7)
    return 2;
  w = (unsigned)atoi(argv[1]), h = (unsigned)atoi(argv[2]), frames = (unsigned)atoi(argv[3]), gop = (unsigned)atoi(argv[4]);
  f = malloc((size_t)w * h * 4);
  e = swenc_open(w, h, false, gop);
  out = malloc(swenc_max_bytes(e));
  s = fopen(argv[5], "wb");
  y = fopen(argv[6], "wb");
  if (f == NULL || e == NULL || out == NULL || s == NULL || y == NULL)
    return 1;
  for (unsigned n = 0; n < frames; n++) {
    bool   key = false;
    size_t bytes;
    picture(f, w, h, n);
    bytes = swenc_frame(e, f, w * 4, false, out, swenc_max_bytes(e), &key);
    if (bytes == 0)
      return 1;
    fwrite(out, 1, bytes, s);
    expect(y, f, w, h);
    total += bytes;
    keys += key;
  }
  fclose(s);
  fclose(y);
  printf("swenctest: %u frames (%zu key) %ux%u, %zu bytes\n", frames, keys, w, h, total);
  swenc_close(e);
  return 0;
}
