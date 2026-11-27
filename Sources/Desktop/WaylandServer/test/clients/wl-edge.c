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

/* wl-edge: resizing a window with its own frame by its edge (Doc.Plans.
 * WindowFrames 4).  Each window asks for client_side and draws a 20-pixel
 * margin (a CSD shadow) outside its window geometry, which is not shown.
 *   1. "wl-edge": its input region is its geometry alone, so it takes no
 *      presses beyond it and has no input margin.  The fake Wimp presses
 *      Select 1 pixel inside the shown window's left edge and then in its
 *      middle (fakewimp.c, edge_events): the server must start the Wimp's
 *      resize by the left edge for the first (the host test reads "drag
 *      type 2 flags &10") and give the client only the second press.
 *   2. "wl-edge-margin": no input region (all of it), so its input margin
 *      is its shadow, 16 pixels at most a side (the host test reads "input
 *      margin 16 16 16 16"); the fake presses 5 pixels outside the left
 *      edge (in the margin) and 1 pixel inside it: both are the client's,
 *      at 15 and 21 in its surface, the band inside being gone where the
 *      client resizes from outside (twm: a scroll bar at the edge).
 * It prints "passed" and exits 0 if so. */

#include "wl-common.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"

#define W 200
#define H 100
#define M 20

static struct zxdg_decoration_manager_v1 *decoman;
static struct wl_seat                    *seat;
static int                                presses, releases;
static wl_fixed_t                         press_x, press_xs[4];

static void add(void *data, struct wl_registry *r, uint32_t name, const char *iface, uint32_t version)
{
  global_add(data, r, name, iface, version);
  if (strcmp(iface, zxdg_decoration_manager_v1_interface.name) == 0)
    decoman = wl_registry_bind(r, name, &zxdg_decoration_manager_v1_interface, 1);
  else if (strcmp(iface, wl_seat_interface.name) == 0 && seat == NULL)
    seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
}

static const struct wl_registry_listener registry = { add, global_remove };

static wl_fixed_t last_x;

static void p_enter(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s,
                    wl_fixed_t x, wl_fixed_t y)
{
  (void)d; (void)p; (void)serial; (void)s; (void)y;
  last_x = x;
}

static void p_leave(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s)
{
  (void)d; (void)p; (void)serial; (void)s;
}

static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y)
{
  (void)d; (void)p; (void)t; (void)y;
  last_x = x;
}

static void p_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t button,
                     uint32_t state)
{
  (void)d; (void)p; (void)serial; (void)t; (void)button;
  if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
    if (presses < 4)
      press_xs[presses] = last_x;
    presses++;
    press_x = last_x;
  } else {
    releases++;
  }
}

static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v)
{
  (void)d; (void)p; (void)t; (void)a; (void)v;
}

static const struct wl_pointer_listener p_listener = { p_enter, p_leave, p_motion, p_button, p_axis };

static struct zxdg_toplevel_decoration_v1 *deco;
static shm_buffer_t                        buf;

static void window_open(const char *title, bool geometry_only)
{
  wl.configured = false;
  wl.surface = wl_compositor_create_surface(wl.compositor);
  wl.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, wl.surface);
  xdg_surface_add_listener(wl.xsurface, &xsurface_listener, NULL);
  wl.toplevel = xdg_surface_get_toplevel(wl.xsurface);
  xdg_toplevel_add_listener(wl.toplevel, &toplevel_listener, NULL);
  xdg_toplevel_set_app_id(wl.toplevel, title);
  xdg_toplevel_set_title(wl.toplevel, title);
  deco = zxdg_decoration_manager_v1_get_toplevel_decoration(decoman, wl.toplevel);
  zxdg_toplevel_decoration_v1_set_mode(deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
  wl_surface_commit(wl.surface);
  while (!wl.configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
  if (buf.buffer == NULL) {
    shm_buffer(&buf, W + 2 * M, H + 2 * M, WL_SHM_FORMAT_ARGB8888);
    for (int i = 0; i < (W + 2 * M) * (H + 2 * M); i++)
      buf.pixels[i] = 0x30000000u;
  }
  if (geometry_only) {
    struct wl_region *r = wl_compositor_create_region(wl.compositor);

    wl_region_add(r, M, M, W, H);
    wl_surface_set_input_region(wl.surface, r);
    wl_region_destroy(r);
  }
  xdg_surface_set_window_geometry(wl.xsurface, M, M, W, H);
  wl_surface_attach(wl.surface, buf.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W + 2 * M, H + 2 * M);
  wl_surface_commit(wl.surface);
}

static void window_close(void)
{
  zxdg_toplevel_decoration_v1_destroy(deco);
  xdg_toplevel_destroy(wl.toplevel);
  xdg_surface_destroy(wl.xsurface);
  wl_surface_destroy(wl.surface);
  wl_display_roundtrip(wl.display);
}

static int presses_wait(int want)
{
  uint64_t start = now_ns();

  while (releases < want && now_ns() - start < 2000000000u)
    if (wl_wait(100) < 0)
      wl_die("the connection ended");
  wl_display_roundtrip(wl.display);
  return releases;
}

int main(int argc, char *argv[])
{
  struct wl_pointer *pointer;
  int                failures = 0;
  wl_fixed_t         first_x;

  (void)wl_limit(argc, argv, 0);
  wl.name = "wl-edge";
  if ((wl.display = wl_display_connect(NULL)) == NULL)
    wl_die("no Wayland display");
  wl.registry = wl_display_get_registry(wl.display);
  wl_registry_add_listener(wl.registry, &registry, NULL);
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);
  if (wl.compositor == NULL || wl.shm == NULL || wl.wm == NULL || decoman == NULL || seat == NULL)
    wl_die("the compositor has no wl_compositor, wl_shm, xdg_wm_base, xdg-decoration or wl_seat");
  pointer = wl_seat_get_pointer(seat);
  wl_pointer_add_listener(pointer, &p_listener, NULL);

  /* 1: no input margin: the band inside. */
  window_open("org.riscos.wl-edge", true);
  presses_wait(1);
  /* The press it was given: the middle one, 100 shown pixels in, which is
   * 120 in its surface (the margin). */
  printf("wl-edge: %d presses, %d releases, the press at x %d\n", presses, releases,
         wl_fixed_to_int(press_x));
  if (presses != 1 || releases != 1 || wl_fixed_to_int(press_x) != 100 + M) {
    printf("wl-edge: FAILED: want one press and release, at x %d\n", 100 + M);
    failures++;
  }
  window_close();

  /* 2: an input margin: both presses the client's. */
  presses = releases = 0;
  first_x = 0;
  window_open("org.riscos.wl-edge-margin", false);
  presses_wait(2);
  first_x = press_xs[0];
  printf("wl-edge: margin: %d presses, %d releases, at x %d and %d\n", presses, releases,
         wl_fixed_to_int(first_x), wl_fixed_to_int(press_x));
  if (presses != 2 || releases != 2 || wl_fixed_to_int(first_x) != M - 5 ||
      wl_fixed_to_int(press_x) != M + 1) {
    printf("wl-edge: FAILED: want two presses, at x %d and %d\n", M - 5, M + 1);
    failures++;
  }
  window_close();
  printf("wl-edge: %s\n", failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}
