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

/* wl-fracscale: wp_fractional_scale_v1 (Doc.Plans.Wayland 11.3).  Asks the
 * preferred scale, draws its buffer at 200 by 150 logical pixels times that
 * scale (a one-pixel checkerboard, sharp only if each buffer pixel is one
 * screen pixel), and sets the viewport's destination to 200 by 150 logical
 * pixels, as a client that knows fractional scaling does.  Says what it was
 * told.  Stays until closed (or -t <seconds>). */

#include "wl-common.h"

#define LW 200
#define LH 150

static uint32_t preferred;

static void preferred_scale(void *data, struct wp_fractional_scale_v1 *f, uint32_t scale)
{
  (void)data;
  (void)f;
  preferred = scale;
}

static const struct wp_fractional_scale_v1_listener fraction_listener = { preferred_scale };

int main(int argc, char *argv[])
{
  shm_buffer_t                  b;
  struct wp_fractional_scale_v1 *f;
  struct wp_viewport            *v;
  int32_t                        bw, bh;
  uint64_t                       start, limit = 0;

  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    limit = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-fracscale", "wl-fracscale: wp_fractional_scale_v1");
  if (wl.fractions == NULL || wl.viewporter == NULL)
    wl_die("the compositor has no wp_fractional_scale_manager_v1 or wp_viewporter");
  f = wp_fractional_scale_manager_v1_get_fractional_scale(wl.fractions, wl.surface);
  wp_fractional_scale_v1_add_listener(f, &fraction_listener, NULL);
  wl_display_roundtrip(wl.display);
  if (preferred == 0)
    wl_die("no preferred_scale came");
  bw = (LW * (int32_t)preferred + 60) / 120;
  bh = (LH * (int32_t)preferred + 60) / 120;
  printf("wl-fracscale: preferred_scale %u (%u.%02u), buffer %dx%d, destination %dx%d logical\n",
         preferred, preferred / 120, preferred % 120 * 100 / 120, (int)bw, (int)bh, LW, LH);
  fflush(stdout);
  shm_buffer(&b, bw, bh, WL_SHM_FORMAT_XRGB8888);
  for (int y = 0; y < bh; y++)
    for (int x = 0; x < bw; x++)
      b.pixels[y * bw + x] = ((x ^ y) & 1) ? 0xFF000000u : 0xFFFFFFFFu;
  /* A frame round it, so its edges show where the buffer ends. */
  for (int x = 0; x < bw; x++)
    b.pixels[x] = b.pixels[(bh - 1) * bw + x] = 0xFFFF0000u;
  for (int y = 0; y < bh; y++)
    b.pixels[y * bw] = b.pixels[y * bw + bw - 1] = 0xFFFF0000u;
  v = wp_viewporter_get_viewport(wl.viewporter, wl.surface);
  wp_viewport_set_destination(v, LW, LH);
  wl_surface_attach(wl.surface, b.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, bw, bh);
  wl_surface_commit(wl.surface);
  start = now_ns();
  while (!wl.closed && (limit == 0 || now_ns() - start < limit))
    if (wl_wait(100) < 0)
      break;
  return 0;
}
