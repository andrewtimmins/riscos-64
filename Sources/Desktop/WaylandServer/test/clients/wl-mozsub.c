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

/* wl-mozsub: the surfaces Firefox's GTK widget (MozContainer) makes, as a
 * WAYLAND_DEBUG trace of Debian's Firefox ESR showed them (tfirefox,
 * 24/11/2026): a toplevel whose own buffer is a transparent margin (GTK's
 * client-side shadow, MARGIN pixels each side) with set_window_geometry
 * inside it, and the content in a desync wl_subsurface placed at the
 * margin, sized by a wp_viewport destination, committed on its own every
 * frame while the parent commits once.  The content is a moving bar over
 * four coloured quarters: if the window shows only the desktop behind it,
 * the subsurface is not being shown.  The content's input region is empty,
 * as Firefox's is, so the pointer must be given to the toplevel, at the
 * content's place in it: each enter, motion (every 50th) and button is
 * printed with the surface it named ("toplevel" is right, "content" wrong).
 * -t <seconds> stops after that long. */

#include "wl-common.h"

#define W 400
#define H 300
#define MARGIN_X 26
#define MARGIN_Y 23

static shm_buffer_t outer, inner[2];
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
  int bar = (int)(n * 3u % W);

  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c = y < H / 2 ? (x < W / 2 ? 0xFFFF0000u : 0xFF00FF00u)
                             : (x < W / 2 ? 0xFF0000FFu : 0xFFFFFF00u);
      if (x >= bar && x < bar + 6)
        c = 0xFFFFFFFFu;
      p[y * W + x] = c;
    }
}

static struct wl_surface *content;
static unsigned motions;

static const char *which(struct wl_surface *s)
{
  return s == wl.surface ? "toplevel" : s == content ? "content" : "other";
}

static void p_enter(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s,
                    wl_fixed_t x, wl_fixed_t y)
{
  printf("wl-mozsub: enter %s at %.1f,%.1f\n", which(s), wl_fixed_to_double(x), wl_fixed_to_double(y));
  fflush(stdout);
}

static void p_leave(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s)
{
  printf("wl-mozsub: leave %s\n", which(s));
  fflush(stdout);
}

static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y)
{
  if (motions++ % 50 == 0) {
    printf("wl-mozsub: motion %.1f,%.1f\n", wl_fixed_to_double(x), wl_fixed_to_double(y));
    fflush(stdout);
  }
}

static void p_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t b,
                     uint32_t state)
{
  printf("wl-mozsub: button %#x %s\n", b, state ? "down" : "up");
  fflush(stdout);
}

static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v) { }

static const struct wl_pointer_listener pointer_listener = {
  .enter = p_enter, .leave = p_leave, .motion = p_motion, .button = p_button, .axis = p_axis
};

/* The subcompositor and the seat's pointer, which wl-common does not bind. */
static void sub_global(void *data, struct wl_registry *reg, uint32_t name, const char *iface,
                       uint32_t v)
{
  if (strcmp(iface, wl_subcompositor_interface.name) == 0)
    *(struct wl_subcompositor **)data = wl_registry_bind(reg, name, &wl_subcompositor_interface, 1);
  else if (strcmp(iface, wl_seat_interface.name) == 0) {
    struct wl_seat *seat = wl_registry_bind(reg, name, &wl_seat_interface, 1);
    wl_pointer_add_listener(wl_seat_get_pointer(seat), &pointer_listener, NULL);
  }
}

static void sub_gone(void *data, struct wl_registry *reg, uint32_t name)
{
  (void)data;
  (void)reg;
  (void)name;
}

static const struct wl_registry_listener sub_listener = { sub_global, sub_gone };

int main(int argc, char *argv[])
{
  struct wl_subcompositor *subc = NULL;
  struct wl_subsurface *sub;
  struct wp_viewport *vp;
  unsigned n = 0;
  uint64_t start, limit;

  limit = wl_limit(argc, argv, 0);
  wl_start("wl-mozsub", "wl-mozsub: Firefox's subsurface");
  {
    struct wl_registry *r = wl_display_get_registry(wl.display);
    wl_registry_add_listener(r, &sub_listener, &subc);
    wl_display_roundtrip(wl.display);
  }
  if (subc == NULL || wl.viewporter == NULL)
    wl_die("the compositor has no wl_subcompositor or wp_viewporter");

  /* The content surface first, as Firefox makes it, with its viewport. */
  content = wl_compositor_create_surface(wl.compositor);
  vp = wp_viewporter_get_viewport(wl.viewporter, content);
  sub = wl_subcompositor_get_subsurface(subc, content, wl.surface);
  {
    struct wl_region *none = wl_compositor_create_region(wl.compositor);
    wl_surface_set_input_region(content, none);
    wl_region_destroy(none);
  }
  wl_subsurface_set_desync(sub);
  wl_subsurface_set_position(sub, 0, 0);

  /* The parent: a transparent buffer with the margin, the geometry inside. */
  shm_buffer(&outer, W + 2 * MARGIN_X, H + 2 * MARGIN_Y, WL_SHM_FORMAT_ARGB8888);
  memset(outer.pixels, 0, (size_t)(W + 2 * MARGIN_X) * (H + 2 * MARGIN_Y) * 4);
  wl_subsurface_set_position(sub, MARGIN_X, MARGIN_Y);
  wp_viewport_set_destination(vp, W, H);
  wl_surface_attach(wl.surface, outer.buffer, 0, 0);
  wl_surface_damage(wl.surface, 0, 0, W + 2 * MARGIN_X, H + 2 * MARGIN_Y);
  xdg_surface_set_window_geometry(wl.xsurface, MARGIN_X, MARGIN_Y, W, H);
  wl_surface_commit(wl.surface);

  shm_buffer(&inner[0], W, H, WL_SHM_FORMAT_XRGB8888);
  shm_buffer(&inner[1], W, H, WL_SHM_FORMAT_XRGB8888);
  start = now_ns();
  while (!wl.closed && (limit == 0 || now_ns() - start < limit)) {
    if (frame_due) {
      shm_buffer_t *b = inner[0].busy ? &inner[1] : &inner[0];
      if (!b->busy) {
        draw(b->pixels, n++);
        wl_surface_attach(content, b->buffer, 0, 0);
        wl_surface_damage_buffer(content, 0, 0, W, H);
        wl_callback_add_listener(wl_surface_frame(content), &frame_listener, NULL);
        wl_surface_commit(content);
        b->busy = true;
        frame_due = false;
      }
    }
    if (wl_wait(100) < 0)
      break;
  }
  printf("wl-mozsub: %u frames\n", n);
  return wl_testing && n < 3 ? 1 : 0;
}
