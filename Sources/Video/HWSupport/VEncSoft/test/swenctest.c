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
/* swenctest.c: c.swenc on the host.  Raw I420 pictures in, an Annex B
 * H.264 stream out (test/GNUmakefile decodes it with GStreamer's
 * avdec_h264 and measures it against the pictures).  Checks here: an
 * access unit for every picture, an IDR picture (with SPS and PPS) at
 * the first and every gop-th one and when forced (a forced one starts
 * the count again, as OpenH264 does), the SPS's profile.
 *
 *   swenctest in.i420 width height bitrate gop baseline|main out.h264 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "swenc.h"

static void say(const char *line) { fprintf(stderr, "%s\n", line); }

/* The NAL unit types in an access unit, as bits. */
static uint32_t nal_types(const uint8_t *p, uint32_t n, uint8_t *profile)
{
  uint32_t bits = 0;
  for (uint32_t i = 0; i + 4 < n; i++)
    if (p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1) {
      unsigned t = p[i + 3] & 0x1Fu;
      bits |= 1u << t;
      if (t == 7)
        *profile = p[i + 4];
      i += 2;
    }
  return bits;
}

int main(int argc, char **argv)
{
  FILE          *in, *out;
  unsigned       w, h, gop, frame = 0, last_key = 0;
  swenc_params_t p;
  swenc_t       *e;
  const char    *why;
  uint8_t       *buf;
  size_t         size;
  int            fails = 0;
  uint64_t       total = 0;

  if (argc != 8 || (in = fopen(argv[1], "rb")) == NULL || (out = fopen(argv[7], "wb")) == NULL) {
    fprintf(stderr, "usage: swenctest in.i420 width height bitrate gop baseline|main out.h264\n");
    return 2;
  }
  w = (unsigned)atoi(argv[2]);
  h = (unsigned)atoi(argv[3]);
  gop = (unsigned)atoi(argv[5]);
  memset(&p, 0, sizeof p);
  p.width = w;
  p.height = h;
  p.bitrate = (uint32_t)atoi(argv[4]);
  p.fps_milli = 30000;
  p.gop = gop;
  p.baseline = strcmp(argv[6], "baseline") == 0;
  p.level31 = w * h <= 1280u * 720u;
  if ((e = swenc_open(&p, say, &why)) == NULL) {
    fprintf(stderr, "swenctest: %s\n", why);
    return 1;
  }
  size = (size_t)w * h * 3u / 2u;
  buf = malloc(size);
  while (fread(buf, 1, size, in) == size) {
    const uint8_t *au;
    uint32_t       n, types;
    bool           key, force = frame == 45;
    uint8_t        profile = 0;
    if (swenc_encode(e, buf, buf + w * h, buf + w * h + (w / 2u) * (h / 2u), w, w / 2u,
                     (int64_t)frame * 33333, force, &au, &n, &key) != 0 || n == 0) {
      fprintf(stderr, "swenctest: picture %u gave no access unit\n", frame);
      return 1;
    }
    types = nal_types(au, n, &profile);
    bool want_key = frame == 0 || force || (gop != 0 && frame - last_key == gop);
    if (key != want_key || key != ((types & (1u << 5)) != 0) ||
        (key && (types & ((1u << 7) | (1u << 8))) != ((1u << 7) | (1u << 8)))) {
      fprintf(stderr, "swenctest: picture %u: key %d, NAL types &%X\n", frame, key, (unsigned)types);
      fails++;
    }
    if (key && profile != (p.baseline ? 66 : 77)) {
      fprintf(stderr, "swenctest: profile %u\n", profile);
      fails++;
    }
    if (key)
      last_key = frame;
    fwrite(au, 1, n, out);
    total += n;
    frame++;
  }
  swenc_close(e);
  fclose(out);
  printf("swenctest: %u pictures, %llu bytes (%llu kbit/s at 30 a second)\n", frame,
         (unsigned long long)total, (unsigned long long)(total * 8u * 30u / (frame ? frame : 1) / 1000u));
  return fails != 0;
}
