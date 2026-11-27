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

/* wl-csd: a program's choice of frame through xdg-decoration (Doc.Plans.
 * WindowFrames 1 to 4).  Three windows:
 *   1. asks for client_side before its first commit: told client_side,
 *      and its window has no furniture (the host test reads the server's
 *      "has its own frame"); shown with a 10-pixel margin outside its
 *      window geometry, maximised (the screen, MAXIMIZED) and put back
 *      (the geometry's size), moved, resized by its right edge; then asks
 *      for server_side: told so, and its window gets the Wimp's furniture
 *      at its next commit ("now has the Wimp's frame"), and back again
 *      ("now has its own frame"); then minimised;
 *   2. Wayland$WimpFrame names it ("wl-csd2", the last part of its
 *      app_id): asking for client_side it is told server_side;
 *   3. Wayland$OwnFrame names it: unset_mode, it is told client_side.
 * The variables are the fake Wimp's (WL_FAKE_VARS).  It prints "passed"
 * and exits 0 if so. */

#include "wl-common.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"

#define W 300
#define H 200
#define M 10

static struct zxdg_decoration_manager_v1 *decoman;
static struct wl_seat                    *seat;
static int                                failures;

typedef struct {
  struct wl_surface                  *surface;
  struct xdg_surface                 *xsurface;
  struct xdg_toplevel                *toplevel;
  struct zxdg_toplevel_decoration_v1 *deco;
  int                                 mode;      /* the last decoration configure, -1 none */
  bool                                configured, max, active;
  int32_t                             w, h;
  shm_buffer_t                        buf;
} win_t;

static void add(void *data, struct wl_registry *r, uint32_t name, const char *iface, uint32_t version)
{
  global_add(data, r, name, iface, version);
  if (strcmp(iface, zxdg_decoration_manager_v1_interface.name) == 0)
    decoman = wl_registry_bind(r, name, &zxdg_decoration_manager_v1_interface, 1);
  else if (strcmp(iface, wl_seat_interface.name) == 0 && seat == NULL)
    seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
}

static const struct wl_registry_listener registry = { add, global_remove };

static void deco_configure(void *data, struct zxdg_toplevel_decoration_v1 *d, uint32_t mode)
{
  (void)d;
  ((win_t *)data)->mode = (int)mode;
}

static const struct zxdg_toplevel_decoration_v1_listener deco_listener = { deco_configure };

static void x_configure(void *data, struct xdg_surface *x, uint32_t serial)
{
  xdg_surface_ack_configure(x, serial);
  ((win_t *)data)->configured = true;
}

static const struct xdg_surface_listener x_listener = { x_configure };


static void t_configure(void *data, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *states)
{
  win_t    *v = data;
  uint32_t *st;

  (void)t;
  v->w = w;
  v->h = h;
  v->max = false;
  v->active = false;
  wl_array_for_each(st, states) {
    if (*st == XDG_TOPLEVEL_STATE_MAXIMIZED)
      v->max = true;
    if (*st == XDG_TOPLEVEL_STATE_ACTIVATED)
      v->active = true;
  }
}

/* The keyboard: which surface has it. */
static struct wl_surface *kb_on;
static int                kb_enters, kb_leaves;

static void kb_keymap(void *d, struct wl_keyboard *k, uint32_t f, int32_t fd, uint32_t n)
{
  (void)d; (void)k; (void)f; (void)n;
  close(fd);
}

static void kb_enter(void *d, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s,
                     struct wl_array *keys)
{
  (void)d; (void)k; (void)serial; (void)keys;
  kb_on = s;
  kb_enters++;
}

static void kb_leave(void *d, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s)
{
  (void)d; (void)k; (void)serial;
  if (kb_on == s)
    kb_on = NULL;
  kb_leaves++;
}

static void kb_key(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t t, uint32_t key, uint32_t st)
{
  (void)d; (void)k; (void)serial; (void)t; (void)key; (void)st;
}

static void kb_mods(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t a, uint32_t b,
                    uint32_t c, uint32_t g)
{
  (void)d; (void)k; (void)serial; (void)a; (void)b; (void)c; (void)g;
}

static void kb_repeat(void *d, struct wl_keyboard *k, int32_t rate, int32_t delay)
{
  (void)d; (void)k; (void)rate; (void)delay;
}

static const struct wl_keyboard_listener kb_listener = {
  kb_keymap, kb_enter, kb_leave, kb_key, kb_mods, kb_repeat
};

static void t_close(void *data, struct xdg_toplevel *t)
{
  (void)data;
  (void)t;
}

static const struct xdg_toplevel_listener t_listener = { .configure = t_configure, .close = t_close };

static void check(bool ok, const char *what)
{
  printf("wl-csd: %s: %s\n", what, ok ? "ok" : "FAILED");
  if (!ok)
    failures++;
}

static void sync2(void)
{
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);
}

static void vars(const char *text)
{
  const char *path = getenv("WL_FAKE_VARS");
  FILE       *f;

  if (path != NULL && (f = fopen(path, "w")) != NULL) {
    fputs(text, f);
    fclose(f);
  }
}

/* A toplevel with a decoration, the mode asked for (-1 unset_mode) before
 * its first commit. */
static void open_win(win_t *v, const char *app_id, int ask)
{
  memset(v, 0, sizeof *v);
  v->mode = -1;
  v->surface = wl_compositor_create_surface(wl.compositor);
  v->xsurface = xdg_wm_base_get_xdg_surface(wl.wm, v->surface);
  xdg_surface_add_listener(v->xsurface, &x_listener, v);
  v->toplevel = xdg_surface_get_toplevel(v->xsurface);
  xdg_toplevel_add_listener(v->toplevel, &t_listener, v);
  xdg_toplevel_set_app_id(v->toplevel, app_id);
  xdg_toplevel_set_title(v->toplevel, app_id);
  v->deco = zxdg_decoration_manager_v1_get_toplevel_decoration(decoman, v->toplevel);
  zxdg_toplevel_decoration_v1_add_listener(v->deco, &deco_listener, v);
  if (ask < 0)
    zxdg_toplevel_decoration_v1_unset_mode(v->deco);
  else
    zxdg_toplevel_decoration_v1_set_mode(v->deco, (uint32_t)ask);
  wl_surface_commit(v->surface);
  while (!v->configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
}

static void draw(win_t *v)
{
  if (v->buf.buffer == NULL) {
    shm_buffer(&v->buf, W + 2 * M, H + 2 * M, WL_SHM_FORMAT_ARGB8888);
    for (int i = 0; i < (W + 2 * M) * (H + 2 * M); i++)
      v->buf.pixels[i] = 0x40000000u;
    for (int y = M; y < M + H; y++)
      for (int x = M; x < M + W; x++)
        v->buf.pixels[y * (W + 2 * M) + x] = 0xFF30A060u;
  }
  xdg_surface_set_window_geometry(v->xsurface, M, M, W, H);
  wl_surface_attach(v->surface, v->buf.buffer, 0, 0);
  wl_surface_damage_buffer(v->surface, 0, 0, W + 2 * M, H + 2 * M);
  wl_surface_commit(v->surface);
  sync2();
}

static void close_win(win_t *v)
{
  zxdg_toplevel_decoration_v1_destroy(v->deco);
  xdg_toplevel_destroy(v->toplevel);
  xdg_surface_destroy(v->xsurface);
  wl_surface_destroy(v->surface);
  wl_display_roundtrip(wl.display);
}

int main(int argc, char *argv[])
{
  win_t v;

  (void)wl_limit(argc, argv, 0);
  wl.name = "wl-csd";
  if ((wl.display = wl_display_connect(NULL)) == NULL)
    wl_die("no Wayland display");
  wl.registry = wl_display_get_registry(wl.display);
  wl_registry_add_listener(wl.registry, &registry, NULL);
  sync2();
  if (wl.compositor == NULL || wl.shm == NULL || wl.wm == NULL || decoman == NULL || seat == NULL)
    wl_die("the compositor has no wl_compositor, wl_shm, xdg_wm_base, xdg-decoration or wl_seat");
  vars("");
  wl_keyboard_add_listener(wl_seat_get_keyboard(seat), &kb_listener, NULL);
  sync2();

  /* 1: its own frame. */
  open_win(&v, "org.riscos.wl-csd", ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
  check(v.mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE, "client_side asked, client_side told");
  draw(&v);
  xdg_toplevel_set_maximized(v.toplevel);
  sync2();
  check(v.max && v.w == 1920 && v.h == 1080, "maximised to the screen (no icon bar here)");
  xdg_toplevel_unset_maximized(v.toplevel);
  sync2();
  check(!v.max && v.w == W && v.h == H, "put back at the window geometry's size");
  xdg_toplevel_move(v.toplevel, seat, 1);
  xdg_toplevel_resize(v.toplevel, seat, 1, XDG_TOPLEVEL_RESIZE_EDGE_RIGHT);
  sync2();
  /* A move asked for after the button came up (a busy program's late
   * answer to a press): no drag (the host test reads the server's line). */
  vars("Fake$Buttons 0\n");
  xdg_toplevel_move(v.toplevel, seat, 1);
  sync2();
  vars("");
  /* Then the Wimp's after all, and back. */
  zxdg_toplevel_decoration_v1_set_mode(v.deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
  sync2();
  check(v.mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE, "server_side asked later, server_side told");
  draw(&v);
  zxdg_toplevel_decoration_v1_set_mode(v.deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
  sync2();
  check(v.mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE, "client_side again, client_side told");
  draw(&v);
  check(kb_on == v.surface && v.active, "shown: the keyboard and ACTIVATED");
  /* Minimised (closed): a commit does not open it again; the keyboard
   * leaves and it is no longer ACTIVATED (the Wimp took the caret with no
   * Lose_Caret); with no Pinboard to take its Message_Iconize it comes
   * back at once (the bounce, server_toplevel_front), given the keyboard
   * and ACTIVATED again (twm: a Chromium brought back from the icon bar
   * stayed minimised). */
  {
    int enters = kb_enters, leaves = kb_leaves;

    xdg_toplevel_set_minimized(v.toplevel);
    draw(&v);
    sync2();
    check(kb_leaves == leaves + 1 && kb_enters == enters + 1 && kb_on == v.surface && v.active,
          "minimised: the keyboard left; bounced back: entered again, ACTIVATED");
  }
  close_win(&v);

  /* 1b: the same wl_surface given a new xdg_surface and toplevel after
   * the first went (Wine hides and shows a window so): its initial commit
   * is answered with a configure, and no protocol error. */
  {
    win_t r;

    memset(&r, 0, sizeof r);
    r.surface = wl_compositor_create_surface(wl.compositor);
    for (int round = 0; round < 2; round++) {
      r.configured = false;
      r.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, r.surface);
      xdg_surface_add_listener(r.xsurface, &x_listener, &r);
      r.toplevel = xdg_surface_get_toplevel(r.xsurface);
      xdg_toplevel_add_listener(r.toplevel, &t_listener, &r);
      xdg_toplevel_set_app_id(r.toplevel, "wl-csd-again");
      wl_surface_commit(r.surface);
      sync2();
      check(r.configured, round == 0 ? "a toplevel configured" : "the same surface's second toplevel configured");
      if (round == 0) {
        draw(&r);
        xdg_toplevel_destroy(r.toplevel);
        xdg_surface_destroy(r.xsurface);
        /* Wine detaches the buffer when it takes the role away. */
        wl_surface_attach(r.surface, NULL, 0, 0);
        wl_surface_commit(r.surface);
        sync2();
      }
    }
    xdg_toplevel_destroy(r.toplevel);
    xdg_surface_destroy(r.xsurface);
    wl_surface_destroy(r.surface);
    if (r.buf.buffer != NULL)
      wl_buffer_destroy(r.buf.buffer);
    wl_display_roundtrip(wl.display);
  }

  /* 2: the person's Wayland$WimpFrame wins over client_side. */
  vars("Wayland$WimpFrame gimp, wl-csd2\n");
  open_win(&v, "org.riscos.wl-csd2", ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
  check(v.mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE, "Wayland$WimpFrame: told server_side");
  draw(&v);
  close_win(&v);

  /* 3: Wayland$OwnFrame, the program having asked for nothing. */
  vars("Wayland$OwnFrame WL-CSD3\n");
  open_win(&v, "wl-csd3", -1);
  check(v.mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE, "Wayland$OwnFrame: told client_side");
  draw(&v);
  close_win(&v);
  vars("");

  printf("wl-csd: %s\n", failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}
