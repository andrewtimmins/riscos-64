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

/* wl-viewport: wp_viewporter (Doc.Plans.Wayland 11.2).  A 160 by 120 buffer
 * of four coloured quarters (red top left, green top right, blue bottom
 * left, yellow bottom right) with a white bar moving across it, shown in
 * turn every three seconds as:
 *   1. scaled three times to 480 by 360 (set_destination);
 *   2. its red quarter only, cropped and scaled to 480 by 360 (set_source);
 *   3. as it is, 160 by 120 (the viewport unset).
 * The window's size follows.  -t <seconds> stops after that long. */

#include "wl-common.h"

#define W 160
#define H 120

static shm_buffer_t buf[2];
static struct wp_viewport *viewport;
static bool frame_due = true;

static void frame_done(void *data, struct wl_callback *cb, uint32_t t)
{
  (void)data;
  (void)t;
  wl_callback_destroy(cb);
  frame_due = true;
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void draw(uint32_t *p, unsigned n)
{
  int bar = (int)(n * 2u % W);

  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c = y < H / 2 ? (x < W / 2 ? 0xFFFF0000u : 0xFF00FF00u)
                             : (x < W / 2 ? 0xFF0000FFu : 0xFFFFFF00u);

      if (x == W / 2 || y == H / 2 || (x >= bar && x < bar + 4))
        c = 0xFFFFFFFFu;
      p[y * W + x] = c;
    }
}

int main(int argc, char *argv[])
{
  unsigned n = 0, mode = 99;
  uint64_t start, limit = 0;

  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    limit = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-viewport", "wl-viewport: wp_viewporter");
  if (wl.viewporter == NULL)
    wl_die("the compositor has no wp_viewporter");
  viewport = wp_viewporter_get_viewport(wl.viewporter, wl.surface);
  shm_buffer(&buf[0], W, H, WL_SHM_FORMAT_XRGB8888);
  shm_buffer(&buf[1], W, H, WL_SHM_FORMAT_XRGB8888);
  start = now_ns();
  while (!wl.closed && (limit == 0 || now_ns() - start < limit)) {
    if (frame_due) {
      shm_buffer_t *b = buf[0].busy ? &buf[1] : &buf[0];
      unsigned      m = (unsigned)((now_ns() - start) / 3000000000u) % 3u;

      if (m != mode) {
        mode = m;
        if (m == 0) {
          wp_viewport_set_source(viewport, wl_fixed_from_int(-1), wl_fixed_from_int(-1),
                                 wl_fixed_from_int(-1), wl_fixed_from_int(-1));
          wp_viewport_set_destination(viewport, W * 3, H * 3);
          printf("wl-viewport: the whole buffer scaled to %dx%d\n", W * 3, H * 3);
        } else if (m == 1) {
          wp_viewport_set_source(viewport, 0, 0, wl_fixed_from_int(W / 2), wl_fixed_from_int(H / 2));
          wp_viewport_set_destination(viewport, W * 3, H * 3);
          printf("wl-viewport: the red quarter (0,0 %dx%d) scaled to %dx%d\n", W / 2, H / 2,
                 W * 3, H * 3);
        } else {
          wp_viewport_set_source(viewport, wl_fixed_from_int(-1), wl_fixed_from_int(-1),
                                 wl_fixed_from_int(-1), wl_fixed_from_int(-1));
          wp_viewport_set_destination(viewport, -1, -1);
          printf("wl-viewport: no viewport, %dx%d as it is\n", W, H);
        }
        fflush(stdout);
      }
      if (!b->busy) {
        draw(b->pixels, n++);
        wl_surface_attach(wl.surface, b->buffer, 0, 0);
        wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
        wl_callback_add_listener(wl_surface_frame(wl.surface), &frame_listener, NULL);
        wl_surface_commit(wl.surface);
        b->busy = true;
        frame_due = false;
      }
    }
    if (wl_wait(100) < 0)
      break;
  }
  printf("wl-viewport: %u frames\n", n);
  return 0;
}
