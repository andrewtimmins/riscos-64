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
/* swdectest.c: c.swh264 on the host.  An Annex B H.264 file is cut into
 * access units, as a V4L2 program (FFmpeg's h264_v4l2m2m) gives them, fed
 * to the decoder with each one's number as its time stamp, and the
 * pictures written out as raw I420 (each through swh264_to_i420 at a
 * pitch wider than the picture, and back), so the result can be compared
 * byte for byte with another decoder's (test/GNUmakefile: GStreamer's
 * avdec_h264).  Checks also that each access unit's time stamp comes out
 * with one picture, once (they are decode order numbers here, so they
 * come out of order wherever the stream reorders).
 *
 *   swdectest in.h264 out.i420 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "swh264.h"

static void say(const char *line) { fprintf(stderr, "%s\n", line); }

/* The start of the next NAL unit's start code at or after at, or n. */
static size_t next_start(const uint8_t *p, size_t n, size_t at)
{
  for (size_t i = at; i + 3 <= n; i++)
    if (p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1)
      return i > 0 && p[i - 1] == 0 ? i - 1 : i;
  return n;
}

static FILE    *out;
static unsigned frames, w, h;
static uint8_t  seen[1u << 16];
static int      fails;

static void put(const swh264_picture_t *pic)
{
  unsigned pitch = (pic->width + 63u) & ~31u, rows = pic->height + 2u;
  uint8_t *buf = malloc((size_t)pitch * rows * 3u / 2u);
  memset(buf, 0x5A, (size_t)pitch * rows * 3u / 2u);
  swh264_to_i420(pic, buf, pitch, rows);
  for (unsigned r = 0; r < pic->height; r++)
    fwrite(buf + (size_t)r * pitch, 1, pic->width, out);
  for (unsigned k = 0; k < 2; k++) {
    uint8_t *c = buf + (size_t)pitch * rows + k * (size_t)(pitch / 2u) * (rows / 2u);
    for (unsigned r = 0; r < (pic->height + 1u) / 2u; r++)
      fwrite(c + (size_t)r * (pitch / 2u), 1, (pic->width + 1u) / 2u, out);
  }
  free(buf);
  if (pic->pts < 0 || pic->pts >= (int64_t)sizeof seen || seen[pic->pts]++ != 0) {
    fprintf(stderr, "swdectest: time stamp %lld again or out of range\n", (long long)pic->pts);
    fails++;
  }
  w = pic->width;
  h = pic->height;
  frames++;
}

int main(int argc, char **argv)
{
  FILE            *in;
  uint8_t         *p;
  long             n;
  const char      *why;
  swh264_t        *d;
  swh264_picture_t pic;
  bool             got, have_vcl = false;
  size_t           au = 0, at;
  int64_t          pts = 0;
  unsigned         errors = 0, aus = 0;

  if (argc != 3 || (in = fopen(argv[1], "rb")) == NULL || (out = fopen(argv[2], "wb")) == NULL) {
    fprintf(stderr, "usage: swdectest in.h264 out.i420\n");
    return 2;
  }
  fseek(in, 0, SEEK_END);
  n = ftell(in);
  fseek(in, 0, SEEK_SET);
  p = malloc((size_t)n + 64);
  if (fread(p, 1, (size_t)n, in) != (size_t)n)
    return 2;
  memset(p + n, 0, 64);
  if ((d = swh264_open(say, &why)) == NULL) {
    fprintf(stderr, "swdectest: %s\n", why);
    return 1;
  }
  at = next_start(p, (size_t)n, 0);
  au = at;
  while (at < (size_t)n) {
    size_t   sc = p[at + 2] == 1 ? at + 3 : at + 4;
    size_t   next = next_start(p, (size_t)n, sc);
    unsigned type = p[sc] & 0x1Fu;
    bool     vcl = type == 1 || type == 5;
    bool     first = vcl && (p[sc + 1] & 0x80u) != 0;   /* first_mb_in_slice 0 */
    /* A new access unit starts before this NAL unit (7.4.1.2.3). */
    if (have_vcl && (first || type == 6 || type == 7 || type == 8 || type == 9)) {
      if (swh264_decode(d, p + au, at - au, pts++, &pic, &got) != 0)
        errors++;
      aus++;
      if (got)
        put(&pic);
      au = at;
      have_vcl = false;
    }
    have_vcl |= vcl;
    at = next;
  }
  if (au < (size_t)n) {
    if (swh264_decode(d, p + au, (size_t)n - au, pts++, &pic, &got) != 0)
      errors++;
    aus++;
    if (got)
      put(&pic);
  }
  do {
    swh264_flush(d, &pic, &got);
    if (got)
      put(&pic);
  } while (got);
  swh264_close(d);
  fclose(out);
  printf("swdectest: %s: %u access units, %u pictures %ux%u, %u decode errors\n", argv[1], aus,
         frames, w, h, errors);
  if (frames != aus) {
    fprintf(stderr, "swdectest: %u pictures for %u access units\n", frames, aus);
    fails++;
  }
  return fails != 0 || errors != 0;
}
