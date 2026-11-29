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

/* wl-fullscreen: xdg_toplevel set_fullscreen and unset_fullscreen on a
 * window the Wimp frames (Doc.Plans.VideoDisplay 11.2; c.server
 * wimp_full).  A 640 by 400 window of colour bars; after 3 s made full
 * screen, after 6 s put back, after 9 s full screen again, after 12 s put
 * back, then it ends.  Each configure's size and states are printed, and
 * every buffer is drawn at the size the last configure gave (its own
 * 640 by 400 when 0 by 0).  With -s <seconds> each step is that long. */

#include "wl-common.h"

static bool full_state;

static void configure_states(void *data, struct xdg_toplevel *t, int32_t w, int32_t h,
                             struct wl_array *states)
{
  uint32_t *s;

  (void)data;
  (void)t;
  wl.config_w = w;
  wl.config_h = h;
  full_state = false;
  wl_array_for_each(s, states)
    if (*s == XDG_TOPLEVEL_STATE_FULLSCREEN)
      full_state = true;
  printf("configure %dx%d%s\n", (int)w, (int)h, full_state ? " fullscreen" : "");
  fflush(stdout);
}

static const struct xdg_toplevel_listener listener2 = {
  .configure = configure_states, .close = toplevel_close
};

static void draw(shm_buffer_t *b, int32_t w, int32_t h)
{
  static const uint32_t bars[8] = { 0xFFFFFF, 0xFFFF00, 0x00FFFF, 0x00FF00,
                                    0xFF00FF, 0xFF0000, 0x0000FF, 0x000000 };

  if (b->buffer != NULL && (b->w != w || b->h != h)) {
    munmap(b->pixels, (size_t)b->w * (size_t)b->h * 4u);
    wl_buffer_destroy(b->buffer);
    b->buffer = NULL;
  }
  if (b->buffer == NULL)
    shm_buffer(b, w, h, WL_SHM_FORMAT_XRGB8888);
  for (int32_t y = 0; y < h; y++)
    for (int32_t x = 0; x < w; x++) {
      uint32_t c = bars[(x * 8) / w];

      /* A one pixel white border, to see that every edge is on the screen. */
      if (x == 0 || y == 0 || x == w - 1 || y == h - 1)
        c = 0xFFFFFF;
      b->pixels[(size_t)y * (size_t)w + (size_t)x] = c;
    }
  wl_surface_attach(wl.surface, b->buffer, 0, 0);
  wl_surface_damage(wl.surface, 0, 0, w, h);
  wl_surface_commit(wl.surface);
  b->busy = true;
}

int main(int argc, char *argv[])
{
  shm_buffer_t b = { 0 };
  uint64_t     step = 3000000000u, t0;
  int          stage = 0;
  int32_t      drawn_w = 0, drawn_h = 0;

  if (argc > 2 && strcmp(argv[1], "-s") == 0)
    step = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-fullscreen", "Full screen test");
  xdg_toplevel_destroy(wl.toplevel);       /* again with the listener that reads the states */
  wl.toplevel = NULL;
  xdg_surface_destroy(wl.xsurface);
  wl_surface_destroy(wl.surface);
  wl.configured = false;
  wl.surface = wl_compositor_create_surface(wl.compositor);
  wl.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, wl.surface);
  xdg_surface_add_listener(wl.xsurface, &xsurface_listener, NULL);
  wl.toplevel = xdg_surface_get_toplevel(wl.xsurface);
  xdg_toplevel_add_listener(wl.toplevel, &listener2, NULL);
  xdg_toplevel_set_title(wl.toplevel, "Full screen test");
  xdg_toplevel_set_app_id(wl.toplevel, "wl-fullscreen");
  wl_surface_commit(wl.surface);
  while (!wl.configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
  t0 = now_ns();
  while (!wl.closed && stage < 5) {
    int32_t w = wl.config_w > 0 ? wl.config_w : 640, h = wl.config_h > 0 ? wl.config_h : 400;

    if (w != drawn_w || h != drawn_h) {
      draw(&b, w, h);
      printf("drawn %dx%d\n", (int)w, (int)h);
      fflush(stdout);
      drawn_w = w;
      drawn_h = h;
    }
    if (now_ns() - t0 >= step * (uint64_t)(stage + 1)) {
      stage++;
      if (stage == 1 || stage == 3)
        xdg_toplevel_set_fullscreen(wl.toplevel, NULL);
      else if (stage == 2 || stage == 4)
        xdg_toplevel_unset_fullscreen(wl.toplevel);
      printf("step %d: %s\n", stage, stage == 1 || stage == 3 ? "set_fullscreen" :
                                      stage == 5 ? "end" : "unset_fullscreen");
      fflush(stdout);
    }
    if (wl_wait(50) < 0)
      wl_die("the connection ended");
  }
  wl_display_disconnect(wl.display);
  return 0;
}
