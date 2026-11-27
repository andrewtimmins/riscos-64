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


/* wl-winframe: a Wine window's own frame (Doc.Plans.WindowsSubsystem 7).
 * Started again with WINDOWSSUBSYSTEM=1 in its environment, as !Win's
 * runner starts Wine, so the server takes it for Wine's: its window has
 * no Wimp furniture (the host test reads the fake Wimp's line), move and
 * resize by the top left corner are the Wimp's drags (ditto), maximise is
 * the screen less the icon bar with the MAXIMIZED state and unset puts the
 * size back, full screen likewise, and minimise is taken.  It prints
 * "passed" and exits 0 if so. */

#include "wl-common.h"

#define W 300
#define H 200

static struct wl_seat *seat;
static int32_t         got_w, got_h;
static bool            got_max, got_full, got;
static int             failures;

static void seat_add(void *data, struct wl_registry *r, uint32_t name, const char *iface,
                     uint32_t version)
{
  (void)data;
  (void)version;
  if (strcmp(iface, wl_seat_interface.name) == 0 && seat == NULL)
    seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
}

static void seat_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data;
  (void)r;
  (void)name;
}

static const struct wl_registry_listener seat_listener = { seat_add, seat_remove };

static void configure(void *data, struct xdg_toplevel *t, int32_t w, int32_t h,
                      struct wl_array *states)
{
  uint32_t *st;

  (void)data;
  (void)t;
  got_w = w;
  got_h = h;
  got_max = got_full = false;
  wl_array_for_each(st, states) {
    if (*st == XDG_TOPLEVEL_STATE_MAXIMIZED)
      got_max = true;
    if (*st == XDG_TOPLEVEL_STATE_FULLSCREEN)
      got_full = true;
  }
  got = true;
}

static void close_(void *data, struct xdg_toplevel *t)
{
  (void)data;
  (void)t;
}

static const struct xdg_toplevel_listener listener = { .configure = configure, .close = close_ };

static void expect(const char *what, int32_t w, int32_t h, bool max, bool full)
{
  bool ok = got && got_w == w && got_h == h && got_max == max && got_full == full;

  printf("wl-winframe: %s: %dx%d%s%s %s\n", what, (int)got_w, (int)got_h,
         got_max ? " maximised" : "", got_full ? " fullscreen" : "", ok ? "ok" : "FAILED");
  if (!ok)
    failures++;
}

static void ask(void)
{
  got = false;
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);
}

int main(int argc, char *argv[])
{
  shm_buffer_t        buf;
  struct wl_registry *r;

  if (getenv("WINDOWSSUBSYSTEM") == NULL) {
    setenv("WINDOWSSUBSYSTEM", "1", 1);
    execv("/proc/self/exe", argv);
    wl_die("could not start again with WINDOWSSUBSYSTEM");
  }
  (void)wl_limit(argc, argv, 0);
  wl.name = "wl-winframe";
  if ((wl.display = wl_display_connect(NULL)) == NULL)
    wl_die("no Wayland display");
  wl.registry = wl_display_get_registry(wl.display);
  wl_registry_add_listener(wl.registry, &registry_listener, NULL);
  r = wl_display_get_registry(wl.display);
  wl_registry_add_listener(r, &seat_listener, NULL);
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);
  if (wl.compositor == NULL || wl.shm == NULL || wl.wm == NULL || seat == NULL)
    wl_die("the compositor has no wl_compositor, wl_shm, xdg_wm_base or wl_seat");
  wl.surface = wl_compositor_create_surface(wl.compositor);
  wl.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, wl.surface);
  xdg_surface_add_listener(wl.xsurface, &xsurface_listener, NULL);
  wl.toplevel = xdg_surface_get_toplevel(wl.xsurface);
  xdg_toplevel_add_listener(wl.toplevel, &listener, NULL);
  xdg_toplevel_set_app_id(wl.toplevel, "winframe.exe");
  xdg_toplevel_set_title(wl.toplevel, "wl-winframe");
  wl_surface_commit(wl.surface);
  while (!wl.configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
  shm_buffer(&buf, W, H, WL_SHM_FORMAT_XRGB8888);
  for (int i = 0; i < W * H; i++)
    buf.pixels[i] = 0xFF2050A0u;
  wl_surface_attach(wl.surface, buf.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
  wl_surface_commit(wl.surface);
  wl_display_roundtrip(wl.display);

  /* Wine's caption and its top left sizing corner. */
  xdg_toplevel_move(wl.toplevel, seat, 1);
  xdg_toplevel_resize(wl.toplevel, seat, 1, XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT);
  wl_display_roundtrip(wl.display);

  /* Maximise: the fake's screen, 1920 by 1080, has no icon bar. */
  xdg_toplevel_set_maximized(wl.toplevel);
  ask();
  expect("maximised", 1920, 1080, true, false);
  xdg_toplevel_unset_maximized(wl.toplevel);
  ask();
  expect("restored", W, H, false, false);
  xdg_toplevel_set_fullscreen(wl.toplevel, NULL);
  ask();
  expect("full screen", 1920, 1080, false, true);
  xdg_toplevel_unset_fullscreen(wl.toplevel);
  ask();
  expect("full screen left", W, H, false, false);

  /* Minimised: closed; a commit does not open it again. */
  xdg_toplevel_set_minimized(wl.toplevel);
  wl_surface_attach(wl.surface, buf.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
  wl_surface_commit(wl.surface);
  wl_display_roundtrip(wl.display);

  xdg_toplevel_destroy(wl.toplevel);
  xdg_surface_destroy(wl.xsurface);
  wl_surface_destroy(wl.surface);
  wl_display_roundtrip(wl.display);
  printf("wl-winframe: %s\n", failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}
