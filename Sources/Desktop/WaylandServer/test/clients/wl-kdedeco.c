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

/* wl-kdedeco: what GTK 3 does about decorations and titles
 * (Doc.Plans.Wayland 13).  GTK 3 knows only KDE's server-decoration
 * protocol: it binds org_kde_kwin_server_decoration_manager, and draws its
 * own title bar and shadow unless the manager's default_mode is Server;
 * then it makes a decoration for each window's wl_surface and asks for
 * Server, or Client for a window with its own header bar, and asks again
 * on every mode event that is not what it asked for.  This client checks
 * that default_mode is Server; that the decoration's mode events are the
 * create's Server and then, for its request for Client (its own frame,
 * Doc.Plans.WindowFrames 1), one Client however often it asks (answering
 * every request is what made GTK ask again without end, 20/11/2026); that
 * twenty decorations asking for Client are not twenty lines in the log
 * (the host test counts them); that a window Wayland$WimpFrame names
 * gets no answer at all to its Client (Server stands, no loop); and that
 * the window's
 * title is the app_id until set_title, then the title (UTF-8 é shown as
 * Latin-1), and that a later app_id leaves it alone.  It prints "passed"
 * and exits 0 if so.  -t <seconds> keeps the window up that long. */

#include "wl-common.h"
#include "server-decoration-client-protocol.h"

#define W 200
#define H 100

static struct org_kde_kwin_server_decoration_manager *kde;
static int  default_mode = -1, modes, modes_not_server, last_mode = -1;
static bool frame_due;

static void kde_default_mode(void *data, struct org_kde_kwin_server_decoration_manager *m,
                             uint32_t mode)
{
  (void)data;
  (void)m;
  default_mode = (int)mode;
}

static const struct org_kde_kwin_server_decoration_manager_listener kde_listener = {
  kde_default_mode
};

static void deco_mode(void *data, struct org_kde_kwin_server_decoration *d, uint32_t mode)
{
  (void)data;
  (void)d;
  modes++;
  last_mode = (int)mode;
  if (mode != ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER)
    modes_not_server++;
}

static const struct org_kde_kwin_server_decoration_listener deco_listener = { deco_mode };

static void kde_global(void *data, struct wl_registry *r, uint32_t name, const char *iface,
                       uint32_t version)
{
  global_add(data, r, name, iface, version);
  if (strcmp(iface, org_kde_kwin_server_decoration_manager_interface.name) == 0) {
    kde = wl_registry_bind(r, name, &org_kde_kwin_server_decoration_manager_interface, 1);
    org_kde_kwin_server_decoration_manager_add_listener(kde, &kde_listener, NULL);
  }
}

static const struct wl_registry_listener kde_registry = { kde_global, global_remove };

static void frame_done(void *data, struct wl_callback *cb, uint32_t t)
{
  (void)data;
  (void)t;
  wl_callback_destroy(cb);
  frame_due = true;
}

static const struct wl_callback_listener frame_listener = { frame_done };

int main(int argc, char *argv[])
{
  struct org_kde_kwin_server_decoration *deco;
  shm_buffer_t buf;
  uint64_t     limit = wl_limit(argc, argv, 0), start;
  int          failures = 0;

  wl.name = "wl-kdedeco";
  if ((wl.display = wl_display_connect(NULL)) == NULL)
    wl_die("no Wayland display (is WAYLAND_DISPLAY set? *WaylandServer Start)");
  wl.registry = wl_display_get_registry(wl.display);
  wl_registry_add_listener(wl.registry, &kde_registry, NULL);
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);
  if (wl.compositor == NULL || wl.shm == NULL || wl.wm == NULL)
    wl_die("the compositor has no wl_compositor, wl_shm or xdg_wm_base");
  if (kde == NULL)
    wl_die("FAILED: no org_kde_kwin_server_decoration_manager (GTK 3 draws its own title bar)");
  printf("wl-kdedeco: default mode %d (2 is Server)\n", default_mode);
  if (default_mode != ORG_KDE_KWIN_SERVER_DECORATION_MANAGER_MODE_SERVER) {
    printf("wl-kdedeco: FAILED: the default mode is not Server\n");
    failures++;
  }

  wl.surface = wl_compositor_create_surface(wl.compositor);
  /* As GTK 3: the decoration for the surface, asked for Server; and Client
   * too, as a window with its own header bar asks, many times over.  The
   * mode events: the one the decoration is made with, Server, and one
   * Client. */
  deco = org_kde_kwin_server_decoration_manager_create(kde, wl.surface);
  org_kde_kwin_server_decoration_add_listener(deco, &deco_listener, NULL);
  org_kde_kwin_server_decoration_request_mode(deco, ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER);
  for (int i = 0; i < 100; i++)
    org_kde_kwin_server_decoration_request_mode(deco, ORG_KDE_KWIN_SERVER_DECORATION_MODE_CLIENT);
  wl_display_roundtrip(wl.display);
  printf("wl-kdedeco: %d mode events, %d not Server\n", modes, modes_not_server);
  if (modes != 2 || modes_not_server != 1 || last_mode != ORG_KDE_KWIN_SERVER_DECORATION_MODE_CLIENT) {
    printf("wl-kdedeco: FAILED: want 2 mode events, create's Server and one Client\n");
    failures++;
  }
  /* Server again: one Server. */
  org_kde_kwin_server_decoration_request_mode(deco, ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER);
  org_kde_kwin_server_decoration_request_mode(deco, ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER);
  wl_display_roundtrip(wl.display);
  if (modes != 3 || last_mode != ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER) {
    printf("wl-kdedeco: FAILED: Server asked again: want one more mode event, Server\n");
    failures++;
  }
  /* Twenty more, each refused Client once: each refusal is a log line,
   * which the server must not show twenty times. */
  {
    struct wl_surface                      *extra[20];
    struct org_kde_kwin_server_decoration *edeco[20];

    for (int i = 0; i < 20; i++) {
      extra[i] = wl_compositor_create_surface(wl.compositor);
      edeco[i] = org_kde_kwin_server_decoration_manager_create(kde, extra[i]);
      org_kde_kwin_server_decoration_request_mode(edeco[i],
                                                  ORG_KDE_KWIN_SERVER_DECORATION_MODE_CLIENT);
    }
    wl_display_roundtrip(wl.display);
    for (int i = 0; i < 20; i++) {
      org_kde_kwin_server_decoration_release(edeco[i]);
      wl_surface_destroy(extra[i]);
    }
  }

  /* A window the person's Wayland$WimpFrame names: its Client is never
   * answered, however often asked (the fake Wimp's WL_FAKE_VARS). */
  {
    const char           *path = getenv("WL_FAKE_VARS");
    FILE                 *f = path != NULL ? fopen(path, "w") : NULL;
    struct wl_surface    *ws = wl_compositor_create_surface(wl.compositor);
    struct xdg_surface   *wx = xdg_wm_base_get_xdg_surface(wl.wm, ws);
    struct xdg_toplevel  *wt = xdg_surface_get_toplevel(wx);
    struct org_kde_kwin_server_decoration *wd;
    int                   before;

    if (f != NULL) {
      fputs("Wayland$WimpFrame wl-kdedeco-forced\n", f);
      fclose(f);
    }
    xdg_toplevel_set_app_id(wt, "org.riscos.wl-kdedeco-forced");
    wd = org_kde_kwin_server_decoration_manager_create(kde, ws);
    org_kde_kwin_server_decoration_add_listener(wd, &deco_listener, NULL);
    wl_display_roundtrip(wl.display);
    before = modes;
    for (int i = 0; i < 50; i++)
      org_kde_kwin_server_decoration_request_mode(wd, ORG_KDE_KWIN_SERVER_DECORATION_MODE_CLIENT);
    wl_display_roundtrip(wl.display);
    if (modes != before || last_mode != ORG_KDE_KWIN_SERVER_DECORATION_MODE_SERVER) {
      printf("wl-kdedeco: FAILED: Wayland$WimpFrame: %d mode events to 50 requests (want none)\n",
             modes - before);
      failures++;
    }
    if (path != NULL && (f = fopen(path, "w")) != NULL)
      fclose(f);
    org_kde_kwin_server_decoration_release(wd);
    xdg_toplevel_destroy(wt);
    xdg_surface_destroy(wx);
    wl_surface_destroy(ws);
    wl_display_roundtrip(wl.display);
  }

  /* The app_id alone names the window as it is made. */
  wl.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, wl.surface);
  xdg_surface_add_listener(wl.xsurface, &xsurface_listener, NULL);
  wl.toplevel = xdg_surface_get_toplevel(wl.xsurface);
  xdg_toplevel_add_listener(wl.toplevel, &toplevel_listener, NULL);
  xdg_toplevel_set_app_id(wl.toplevel, "org.riscos.wl-kdedeco");
  wl_surface_commit(wl.surface);
  while (!wl.configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
  shm_buffer(&buf, W, H, WL_SHM_FORMAT_XRGB8888);
  for (int i = 0; i < W * H; i++)
    buf.pixels[i] = 0xFF3060C0u;
  wl_surface_attach(wl.surface, buf.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
  wl_callback_add_listener(wl_surface_frame(wl.surface), &frame_listener, NULL);
  wl_surface_commit(wl.surface);
  buf.busy = true;
  start = now_ns();
  while (!frame_due && now_ns() - start < 2000000000u)
    if (wl_wait(100) < 0)
      wl_die("the connection ended");
  /* Then its title, in UTF-8 (é, U+00E9, is Latin-1's &E9), and an app_id
   * after it, which must not take the title's place. */
  xdg_toplevel_set_title(wl.toplevel, "wl-kdedeco: caf\xc3\xa9 \xe2\x82\xac");
  xdg_toplevel_set_app_id(wl.toplevel, "org.riscos.not-the-title");
  wl_display_roundtrip(wl.display);
  printf("wl-kdedeco: titled \"wl-kdedeco: caf\xc3\xa9 \xe2\x82\xac\"\n");

  start = now_ns();
  while (!wl.closed && limit != 0 && !wl_testing && now_ns() - start < limit)
    if (wl_wait(100) < 0)
      break;
  org_kde_kwin_server_decoration_release(deco);
  wl_display_roundtrip(wl.display);
  printf("wl-kdedeco: %s\n", failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}
