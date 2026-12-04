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

/* mp4test: c.mp4 on the host.  Reads an H.264 elementary stream (Annex
 * B), splits it into access units (a new one at an AUD, SPS or PPS after
 * a slice, or at a slice whose first_mb_in_slice is 0), and writes them to
 * an MP4 at fps frames a second, with a second of a 440 Hz tone a second
 * of video when given a sample rate; ffprobe then reads the file.
 *
 *   mp4test <in.h264> <out.mp4> <fps> [<sample rate>] */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mp4.h"

int main(int argc, char **argv)
{
  FILE    *f;
  uint8_t *d;
  long     n;
  size_t   at = 0, au_start = 0;
  int      fps, rate;
  unsigned frames = 0;
  uint32_t written = 0;
  bool     in_slices = false, key = false;
  mp4_t   *m;
  if (argc < 4)
    return 2;
  fps = atoi(argv[3]);
  rate = argc > 4 ? atoi(argv[4]) : 0;
  if ((f = fopen(argv[1], "rb")) == NULL)
    return 1;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  d = malloc((size_t)n);
  if (fread(d, 1, (size_t)n, f) != (size_t)n)
    return 1;
  fclose(f);
  m = mp4_open(argv[2], 1280, 720, (uint32_t)rate);
  if (m == NULL)
    return 1;
  /* AU boundaries. */
  for (;;) {
    size_t i = at, start;
    bool   end;
    while (i + 3 <= (size_t)n && !(d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1))
      i++;
    end = i + 3 > (size_t)n;
    start = end ? (size_t)n : i + 3;
    if (!end) {
      unsigned type = d[start] & 0x1F;
      bool     boundary = false;
      if ((type == 9 || type == 7 || type == 8 || type == 6) && in_slices)
        boundary = true;
      if ((type == 1 || type == 5) && in_slices && (d[start + 1] & 0x80))
        boundary = true;
      if (boundary) {
        size_t s = i;
        while (s > au_start && d[s - 1] == 0)
          s--;
        mp4_video(m, d + au_start, s - au_start, (int64_t)frames * 1000000 / fps, key);
        frames++;
        au_start = s;
        in_slices = key = false;
      }
      if (type == 1 || type == 5)
        in_slices = true;
      if (type == 5 || type == 7)
        key = true;
      at = start;
    } else {
      if (in_slices) {
        mp4_video(m, d + au_start, (size_t)n - au_start, (int64_t)frames * 1000000 / fps, key);
        frames++;
      }
      break;
    }
    static unsigned toned;
    if (rate != 0 && frames % (unsigned)fps == 0 && frames != 0 && toned != frames) {
      toned = frames;
      /* A second of tone after each second of video, in blocks of 1024. */
      static unsigned long t;
      int16_t blk[2048];
      for (int k = 0; k < rate; k += 1024) {
        int c = rate - k < 1024 ? rate - k : 1024;
        for (int j = 0; j < c; j++, t++)
          blk[2 * j] = blk[2 * j + 1] = (int16_t)(8000 * sin(2 * 3.14159265 * 440 * (double)t / rate));
        mp4_audio(m, blk, (size_t)c);
      }
    }
  }
  if (!mp4_close(m, &written))
    return 1;
  printf("mp4test: %u access units read, %u frames written\n", frames, (unsigned)written);
  return 0;
}
