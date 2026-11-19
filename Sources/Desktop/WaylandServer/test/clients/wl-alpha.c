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

/* wl-alpha: ARGB8888 shown translucent (Doc.Plans.Wayland 11.5).  A 400
 * by 300 buffer, premultiplied as Wayland's ARGB8888 is: clear corners
 * (alpha 0), a disc whose alpha falls from 255 in the middle to 0 at its
 * edge, and a band across it of half-alpha green.  With *WimpSurfaces
 * Translucent On the desktop and windows behind show through the corners
 * and the band; off, the corners are black and everything is opaque.
 * Stays until closed (or -t <seconds>). */

#include "wl-common.h"

#define W 400
#define H 300

static uint32_t premul(uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
  return a << 24 | (r * a / 255u) << 16 | (g * a / 255u) << 8 | (b * a / 255u);
}

int main(int argc, char *argv[])
{
  shm_buffer_t b;
  uint64_t     start, limit = 0;

  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    limit = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-alpha", "wl-alpha: ARGB8888");
  shm_buffer(&b, W, H, WL_SHM_FORMAT_ARGB8888);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int      dx = x - W / 2, dy = y - H / 2;
      int      d2 = dx * dx + dy * dy, r = H / 2 - 10;
      uint32_t p = 0;                     /* clear */

      if (d2 < r * r) {
        uint32_t a = (uint32_t)(255 - 255 * d2 / (r * r));

        p = premul(a, 255, 64, 32);
      }
      if (y >= H / 2 - 20 && y < H / 2 + 20)
        p = premul(128, 0, 255, 0);
      b.pixels[y * W + x] = p;
    }
  wl_surface_attach(wl.surface, b.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
  wl_surface_commit(wl.surface);
  printf("wl-alpha: a %dx%d ARGB8888 buffer: clear corners, a fading disc, a half-alpha band "
         "(*WimpSurfaces Translucent On to see through them)\n", W, H);
  fflush(stdout);
  start = now_ns();
  while (!wl.closed && (limit == 0 || now_ns() - start < limit))
    if (wl_wait(100) < 0)
      break;
  return 0;
}
