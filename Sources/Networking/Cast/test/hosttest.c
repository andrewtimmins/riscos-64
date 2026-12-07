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

/* hosttest.c: Cast's protocol code on the host: the module's self-tests
 * (c.selftest), then, with a file name, a transport stream of frames from
 * !Recorder's own encoder (c.swenc, as the Pinebook casts with) written
 * there for GStreamer to decode (test.GNUmakefile's "decode"). */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cast.h"
#include "swenc.h"

int cast_selftest(void (*report)(const char *fmt, ...));

static void report(const char *fmt, ...)
{
  va_list ap;

  va_start(ap, fmt);
  vprintf(fmt, ap);
  va_end(ap);
  putchar('\n');
}

static FILE *out;

static void write_rtp(void *ctx, const uint8_t *rtp, size_t len)
{
  (void)ctx;
  fwrite(rtp + 12, 1, len - 12, out);
}

int main(int argc, char **argv)
{
  int bad = cast_selftest(report);

  if (argc > 1) {
    enum { W = 1280, H = 720, FRAMES = 60 };
    static ts_t t;
    uint8_t    *frame = malloc((size_t)W * H * 4);
    swenc_t    *e;
    int16_t     lr[960];

    if ((out = fopen(argv[1], "wb")) == NULL || frame == NULL || (e = swenc_open(W, H, false, 60)) == NULL) {
      fprintf(stderr, "hosttest: cannot make %s\n", argv[1]);
      return 1;
    }
    memset(lr, 0, sizeof lr);
    swenc_quality(e, 1, 4000000u, 30);
    ts_init(&t, 1, 0x5151, write_rtp, NULL);
    for (int f = 0; f < FRAMES; f++) {
      static uint8_t au[2 * 1024 * 1024];
      size_t         n;
      bool           key = false;

      /* A desktop-like frame: a grey ground, a bar that moves. */
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          uint8_t *p = frame + ((size_t)y * W + x) * 4;
          bool     bar = x >= f * 16 && x < f * 16 + 120 && y > 200 && y < 400;

          p[0] = bar ? 40 : 200; p[1] = bar ? 90 : 200; p[2] = bar ? 220 : 200; p[3] = 0;
        }
      n = swenc_frame(e, frame, W * 4, f == 0, au, sizeof au, &key);
      ts_video(&t, au, n, (uint64_t)f * 33333u, key);
      for (int a = 0; a < 3; a++)
        ts_audio(&t, lr, 480, (uint64_t)f * 33333u + (uint64_t)a * 10000u);
    }
    ts_flush(&t);
    fclose(out);
    swenc_close(e);
    printf("hosttest: %d frames of %dx%d written to %s\n", FRAMES, W, H, argv[1]);
  }
  return bad != 0;
}
