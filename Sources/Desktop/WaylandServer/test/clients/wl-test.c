/* wl-test: the server's window features, one client (Doc.Plans.Wayland 8,
 * test 4; section 10 step 4).
 *
 *   wl-test            a window to try by hand:
 *                        - Wimp furniture (it asks xdg-decoration for
 *                          server side, and says what it was given);
 *                        - a sub-surface: the small square moving inside
 *                          it is a window of its own, a child of the
 *                          window (Doc.Plans.Wayland 7.3);
 *                        - Menu (middle) or Adjust (right) opens a popup
 *                          at the pointer; Select in its top half opens a
 *                          second popup beside it (nested), in its bottom
 *                          half closes them; a click outside closes them
 *                          (the Wimp's menu rule) and it says popup_done;
 *                        - the scroll wheel and the keys are printed.
 *   wl-test --test     the same made and taken down by itself, checked,
 *                      for the host test (test/host) and the board: exit
 *                      0 if everything it asked for came.
 *
 * Built for RiscOS-64 with the SDK (the server's Clients) and for Linux by
 * the host test. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"

#define BTN_LEFT   0x110
#define BTN_RIGHT  0x111
#define BTN_MIDDLE 0x112

static struct wl_display                  *display;
static struct wl_compositor               *compositor;
static struct wl_subcompositor            *subcompositor;
static struct wl_shm                      *shm;
static struct wl_seat                     *seat;
static struct xdg_wm_base                 *wm;
static struct zxdg_decoration_manager_v1  *decoman;
static bool                                testing;

/* What came, for --test. */
static int  decoration_mode, popups_configured, popups_done, axis_events, enters;
static bool toplevel_configured;

static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void say(const char *format, ...)
{
  va_list ap;

  va_start(ap, format);
  fputs("wl-test: ", stdout);
  vprintf(format, ap);
  fputc('\n', stdout);
  va_end(ap);
  fflush(stdout);
}

/* --- buffers ---------------------------------------------------------------- */

typedef struct {
  struct wl_buffer *buffer;
  uint32_t         *pixels;
  int               w, h;
} buf_t;

static bool buf_make(buf_t *b, int w, int h, uint32_t colour)
{
  int                 fd = memfd_create("wl-test", MFD_CLOEXEC);
  struct wl_shm_pool *pool;

  if (fd < 0 || ftruncate(fd, w * h * 4) != 0)
    return false;
  b->pixels = mmap(NULL, (size_t)(w * h * 4), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (b->pixels == MAP_FAILED)
    return false;
  pool = wl_shm_create_pool(shm, fd, w * h * 4);
  b->buffer = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_XRGB8888);
  wl_shm_pool_destroy(pool);
  close(fd);
  b->w = w;
  b->h = h;
  for (int i = 0; i < w * h; i++)
    b->pixels[i] = colour;
  return true;
}

static void buf_free(buf_t *b)
{
  if (b->buffer != NULL)
    wl_buffer_destroy(b->buffer);
  if (b->pixels != NULL)
    munmap(b->pixels, (size_t)(b->w * b->h * 4));
  memset(b, 0, sizeof *b);
}

/* A frame round the edge, so the size can be seen. */
static void buf_border(buf_t *b, uint32_t colour)
{
  for (int x = 0; x < b->w; x++)
    b->pixels[x] = b->pixels[(b->h - 1) * b->w + x] = colour;
  for (int y = 0; y < b->h; y++)
    b->pixels[y * b->w] = b->pixels[y * b->w + b->w - 1] = colour;
}

/* --- the window ------------------------------------------------------------- */

static struct wl_surface   *main_surface, *sub_surface;
static struct xdg_surface  *main_xs;
static struct xdg_toplevel *toplevel;
static struct wl_subsurface *subsurface;
static buf_t                main_buf, sub_buf;
static int                  main_w = 320, main_h = 200, sub_x = 20, sub_y = 20, sub_dx = 2;
static bool                 running = true;

static void draw_main(void);

static void frame_done(void *data, struct wl_callback *cb, uint32_t time)
{
  (void)data;
  (void)time;
  wl_callback_destroy(cb);
  /* The square moves: its place is the parent's state, applied when the
   * parent commits. */
  sub_x += sub_dx;
  if (sub_x <= 0 || sub_x + sub_buf.w >= main_w)
    sub_dx = -sub_dx;
  if (subsurface != NULL)
    wl_subsurface_set_position(subsurface, sub_x, sub_y);
  if (!testing)
    draw_main();
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void draw_main(void)
{
  if (main_buf.w != main_w || main_buf.h != main_h) {
    buf_free(&main_buf);
    if (!buf_make(&main_buf, main_w, main_h, 0xFF3060A0u))
      return;
    buf_border(&main_buf, 0xFFFFFFFFu);
  }
  wl_surface_attach(main_surface, main_buf.buffer, 0, 0);
  wl_surface_damage(main_surface, 0, 0, main_w, main_h);
  wl_callback_add_listener(wl_surface_frame(main_surface), &frame_listener, NULL);
  wl_surface_commit(main_surface);
}

static void main_xs_configure(void *data, struct xdg_surface *xs, uint32_t serial)
{
  (void)data;
  xdg_surface_ack_configure(xs, serial);
  toplevel_configured = true;
  draw_main();
}

static const struct xdg_surface_listener main_xs_listener = { main_xs_configure };

static void top_configure(void *data, struct xdg_toplevel *t, int32_t w, int32_t h,
                          struct wl_array *states)
{
  (void)data;
  (void)t;
  (void)states;
  if (w > 0 && h > 0) {
    main_w = w;
    main_h = h;
  }
}

static void top_close(void *data, struct xdg_toplevel *t)
{
  (void)data;
  (void)t;
  say("closed by the Wimp's close icon");
  running = false;
}

static void top_bounds(void *data, struct xdg_toplevel *t, int32_t w, int32_t h)
{
  (void)data;
  (void)t;
  (void)w;
  (void)h;
}

static void top_caps(void *data, struct xdg_toplevel *t, struct wl_array *caps)
{
  (void)data;
  (void)t;
  (void)caps;
}

static const struct xdg_toplevel_listener top_listener = {
  top_configure, top_close, top_bounds, top_caps
};

static void deco_configure(void *data, struct zxdg_toplevel_decoration_v1 *d, uint32_t mode)
{
  (void)data;
  (void)d;
  decoration_mode = (int)mode;
  say("decoration: %s", mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE
                           ? "server side (the Wimp's furniture)" : "client side");
}

static const struct zxdg_toplevel_decoration_v1_listener deco_listener = { deco_configure };

/* --- popups ------------------------------------------------------------------- */

typedef struct popup {
  struct wl_surface  *surface;
  struct xdg_surface *xs;
  struct xdg_popup   *popup;
  buf_t               buf;
  int                 depth;
  bool                configured;
} popup_t;

static popup_t popups[2];
static int     popup_count;

static void popups_close(void)
{
  while (popup_count > 0) {
    popup_t *p = &popups[--popup_count];

    xdg_popup_destroy(p->popup);
    xdg_surface_destroy(p->xs);
    wl_surface_destroy(p->surface);
    buf_free(&p->buf);
  }
}

static void popup_xs_configure(void *data, struct xdg_surface *xs, uint32_t serial)
{
  popup_t *p = data;

  xdg_surface_ack_configure(xs, serial);
  if (!p->configured) {
    p->configured = true;
    popups_configured++;
    wl_surface_attach(p->surface, p->buf.buffer, 0, 0);
    wl_surface_damage(p->surface, 0, 0, p->buf.w, p->buf.h);
  }
  wl_surface_commit(p->surface);
}

static const struct xdg_surface_listener popup_xs_listener = { popup_xs_configure };

static void popup_configure(void *data, struct xdg_popup *x, int32_t px, int32_t py, int32_t w,
                            int32_t h)
{
  popup_t *p = data;

  (void)x;
  say("popup %d: at %d,%d from its parent, %d by %d", p->depth, px, py, w, h);
}

static void popup_done(void *data, struct xdg_popup *x)
{
  popup_t *p = data;

  (void)x;
  say("popup %d: popup_done (taken away)", p->depth);
  popups_done++;
  /* The whole chain goes: the Wimp took the menu tree away. */
  if (p->depth == 0)
    popups_close();
}

static void popup_repositioned(void *data, struct xdg_popup *x, uint32_t token)
{
  (void)data;
  (void)x;
  say("popup repositioned, token %u", token);
}

static const struct xdg_popup_listener popup_listener = {
  popup_configure, popup_done, popup_repositioned
};

/* A popup at x, y of the parent (the toplevel, or the last popup). */
static void popup_open(int x, int y, int w, int h, uint32_t serial)
{
  popup_t                *p;
  struct xdg_positioner *pos;
  struct xdg_surface     *parent = popup_count == 0 ? main_xs : popups[popup_count - 1].xs;

  if (popup_count == 2)
    return;
  p = &popups[popup_count];
  memset(p, 0, sizeof *p);
  p->depth = popup_count;
  if (!buf_make(&p->buf, w, h, p->depth == 0 ? 0xFFE0E0E0u : 0xFFE0C080u))
    return;
  buf_border(&p->buf, 0xFF000000u);
  for (int i = 0; i < w; i++)                /* the line between the halves */
    p->buf.pixels[(h / 2) * w + i] = 0xFF808080u;
  pos = xdg_wm_base_create_positioner(wm);
  xdg_positioner_set_size(pos, w, h);
  xdg_positioner_set_anchor_rect(pos, x, y, 1, 1);
  xdg_positioner_set_anchor(pos, XDG_POSITIONER_ANCHOR_BOTTOM_RIGHT);
  xdg_positioner_set_gravity(pos, XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
  xdg_positioner_set_constraint_adjustment(pos, XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_X |
                                                XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y |
                                                XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X |
                                                XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y);
  p->surface = wl_compositor_create_surface(compositor);
  p->xs = xdg_wm_base_get_xdg_surface(wm, p->surface);
  xdg_surface_add_listener(p->xs, &popup_xs_listener, p);
  p->popup = xdg_surface_get_popup(p->xs, parent, pos);
  xdg_popup_add_listener(p->popup, &popup_listener, p);
  xdg_popup_grab(p->popup, seat, serial);
  xdg_positioner_destroy(pos);
  wl_surface_commit(p->surface);
  popup_count++;
}

/* --- the seat ------------------------------------------------------------------- */

static struct wl_surface *pointer_on;
static wl_fixed_t         pointer_x, pointer_y;

static void p_enter(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *s,
                    wl_fixed_t x, wl_fixed_t y)
{
  (void)data;
  (void)p;
  (void)serial;
  pointer_on = s;
  pointer_x = x;
  pointer_y = y;
  enters++;
  say("pointer enters the %s", s == main_surface ? "window" : s == sub_surface ? "sub-surface"
                               : "popup");
}

static void p_leave(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *s)
{
  (void)data;
  (void)p;
  (void)serial;
  (void)s;
  pointer_on = NULL;
}

static void p_motion(void *data, struct wl_pointer *p, uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
  (void)data;
  (void)p;
  (void)time;
  pointer_x = x;
  pointer_y = y;
}

static void p_button(void *data, struct wl_pointer *p, uint32_t serial, uint32_t time,
                     uint32_t button, uint32_t state)
{
  int x = wl_fixed_to_int(pointer_x), y = wl_fixed_to_int(pointer_y);

  (void)data;
  (void)p;
  (void)time;
  if (state != WL_POINTER_BUTTON_STATE_PRESSED)
    return;
  if (pointer_on == main_surface && (button == BTN_MIDDLE || button == BTN_RIGHT)) {
    popups_close();
    popup_open(x, y, 140, 100, serial);
  } else if (popup_count > 0 && pointer_on == popups[popup_count - 1].surface &&
             button == BTN_LEFT) {
    if (y < popups[popup_count - 1].buf.h / 2)
      popup_open(popups[popup_count - 1].buf.w, 0, 120, 80, serial);
    else
      popups_close();
  }
}

static void p_axis(void *data, struct wl_pointer *p, uint32_t time, uint32_t axis, wl_fixed_t v)
{
  (void)data;
  (void)p;
  (void)time;
  axis_events++;
  say("axis: %s %.2f", axis == WL_POINTER_AXIS_VERTICAL_SCROLL ? "vertical" : "horizontal",
      wl_fixed_to_double(v));
}

static void p_frame(void *data, struct wl_pointer *p) { (void)data; (void)p; }

static void p_axis_source(void *data, struct wl_pointer *p, uint32_t source)
{
  (void)data;
  (void)p;
  say("axis source: %s", source == WL_POINTER_AXIS_SOURCE_WHEEL ? "wheel" : "other");
}

static void p_axis_stop(void *data, struct wl_pointer *p, uint32_t time, uint32_t axis)
{
  (void)data;
  (void)p;
  (void)time;
  (void)axis;
}

static void p_axis_discrete(void *data, struct wl_pointer *p, uint32_t axis, int32_t steps)
{
  (void)data;
  (void)p;
  say("axis discrete: %s %d", axis == WL_POINTER_AXIS_VERTICAL_SCROLL ? "vertical" : "horizontal",
      steps);
}

static const struct wl_pointer_listener pointer_listener = {
  p_enter, p_leave, p_motion, p_button, p_axis, p_frame, p_axis_source, p_axis_stop,
  p_axis_discrete, NULL, NULL
};

static void k_keymap(void *data, struct wl_keyboard *k, uint32_t format, int32_t fd, uint32_t size)
{
  (void)data;
  (void)k;
  (void)format;
  say("keymap: %u bytes", size);
  close(fd);
}

static void k_enter(void *data, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s,
                    struct wl_array *keys)
{
  (void)data;
  (void)k;
  (void)serial;
  (void)s;
  (void)keys;
  say("keyboard: focus in");
}

static void k_leave(void *data, struct wl_keyboard *k, uint32_t serial, struct wl_surface *s)
{
  (void)data;
  (void)k;
  (void)serial;
  (void)s;
  say("keyboard: focus out");
}

static void k_key(void *data, struct wl_keyboard *k, uint32_t serial, uint32_t time, uint32_t key,
                  uint32_t state)
{
  (void)data;
  (void)k;
  (void)serial;
  (void)time;
  say("key %u %s", key, state == WL_KEYBOARD_KEY_STATE_PRESSED ? "down" : "up");
}

static void k_mods(void *data, struct wl_keyboard *k, uint32_t serial, uint32_t d, uint32_t l,
                   uint32_t lk, uint32_t g)
{
  (void)data;
  (void)k;
  (void)serial;
  (void)d;
  (void)l;
  (void)lk;
  (void)g;
}

static void k_repeat(void *data, struct wl_keyboard *k, int32_t rate, int32_t delay)
{
  (void)data;
  (void)k;
  (void)rate;
  (void)delay;
}

static const struct wl_keyboard_listener keyboard_listener = {
  k_keymap, k_enter, k_leave, k_key, k_mods, k_repeat
};

/* --- the registry ------------------------------------------------------------------- */

static void wm_ping(void *data, struct xdg_wm_base *b, uint32_t serial)
{
  (void)data;
  xdg_wm_base_pong(b, serial);
}

static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void global(void *data, struct wl_registry *r, uint32_t name, const char *interface,
                   uint32_t version)
{
  (void)data;
  if (strcmp(interface, "wl_compositor") == 0)
    compositor = wl_registry_bind(r, name, &wl_compositor_interface, 4);
  else if (strcmp(interface, "wl_subcompositor") == 0)
    subcompositor = wl_registry_bind(r, name, &wl_subcompositor_interface, 1);
  else if (strcmp(interface, "wl_shm") == 0)
    shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
  else if (strcmp(interface, "wl_seat") == 0)
    seat = wl_registry_bind(r, name, &wl_seat_interface, version < 7 ? version : 7);
  else if (strcmp(interface, "xdg_wm_base") == 0)
    wm = wl_registry_bind(r, name, &xdg_wm_base_interface, version < 3 ? version : 3);
  else if (strcmp(interface, "zxdg_decoration_manager_v1") == 0)
    decoman = wl_registry_bind(r, name, &zxdg_decoration_manager_v1_interface, 1);
}

static void global_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data;
  (void)r;
  (void)name;
}

static const struct wl_registry_listener registry_listener = { global, global_remove };

/* Dispatches until cond is true or about two seconds pass. */
static bool wait_for(bool (*cond)(void))
{
  for (int i = 0; i < 40 && !cond(); i++) {
    struct pollfd p = { wl_display_get_fd(display), POLLIN, 0 };

    wl_display_flush(display);
    if (wl_display_prepare_read(display) != 0) {
      if (wl_display_dispatch_pending(display) < 0)
        return false;
      continue;
    }
    if (poll(&p, 1, 50) == 1) {
      if (wl_display_read_events(display) < 0)
        return false;
    } else {
      wl_display_cancel_read(display);
    }
    if (wl_display_dispatch_pending(display) < 0)
      return false;
  }
  return cond();
}

static bool c_top(void) { return toplevel_configured && decoration_mode != 0; }
static bool c_popup1(void) { return popups_configured >= 1; }
static bool c_popup2(void) { return popups_configured >= 2; }
static bool c_axis(void) { return axis_events > 0; }

int main(int argc, char *argv[])
{
  struct wl_registry *registry;
  struct zxdg_toplevel_decoration_v1 *deco = NULL;
  int failures = 0;

  testing = argc > 1 && strcmp(argv[1], "--test") == 0;
  if ((display = wl_display_connect(NULL)) == NULL) {
    fprintf(stderr, "wl-test: can't connect to the Wayland server (WAYLAND_DISPLAY %s): "
            "is it running? (*WaylandServer Status)\n",
            getenv("WAYLAND_DISPLAY") ? getenv("WAYLAND_DISPLAY") : "unset");
    return 1;
  }
  registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &registry_listener, NULL);
  wl_display_roundtrip(display);
  if (compositor == NULL || shm == NULL || wm == NULL || seat == NULL) {
    fprintf(stderr, "wl-test: the server lacks wl_compositor, wl_shm, wl_seat or xdg_wm_base\n");
    return 1;
  }
  xdg_wm_base_add_listener(wm, &wm_listener, NULL);
  wl_pointer_add_listener(wl_seat_get_pointer(seat), &pointer_listener, NULL);
  wl_keyboard_add_listener(wl_seat_get_keyboard(seat), &keyboard_listener, NULL);

  main_surface = wl_compositor_create_surface(compositor);
  main_xs = xdg_wm_base_get_xdg_surface(wm, main_surface);
  xdg_surface_add_listener(main_xs, &main_xs_listener, NULL);
  toplevel = xdg_surface_get_toplevel(main_xs);
  xdg_toplevel_add_listener(toplevel, &top_listener, NULL);
  xdg_toplevel_set_title(toplevel, "wl-test: Menu for a popup");
  xdg_toplevel_set_app_id(toplevel, "wl-test");
  if (decoman != NULL) {
    deco = zxdg_decoration_manager_v1_get_toplevel_decoration(decoman, toplevel);
    zxdg_toplevel_decoration_v1_add_listener(deco, &deco_listener, NULL);
    zxdg_toplevel_decoration_v1_set_mode(deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
  } else {
    say("no xdg-decoration: the furniture is the server's anyway");
  }
  if (subcompositor != NULL && buf_make(&sub_buf, 64, 48, 0xFFE04040u)) {
    buf_border(&sub_buf, 0xFFFFFF00u);
    sub_surface = wl_compositor_create_surface(compositor);
    subsurface = wl_subcompositor_get_subsurface(subcompositor, sub_surface, main_surface);
    wl_subsurface_set_position(subsurface, sub_x, sub_y);
    wl_subsurface_set_desync(subsurface);
    wl_surface_attach(sub_surface, sub_buf.buffer, 0, 0);
    wl_surface_damage(sub_surface, 0, 0, sub_buf.w, sub_buf.h);
    wl_surface_commit(sub_surface);
  } else {
    say("no wl_subcompositor");
  }
  wl_surface_commit(main_surface);

  if (!testing) {
    say("Menu or Adjust in the window for a popup; the wheel and keys are printed; "
        "close the window to end");
    while (running && wl_display_dispatch(display) >= 0)
      ;
    return 0;
  }

  /* --test */
  if (!wait_for(c_top)) {
    say("FAILED: the toplevel's configure or the decoration mode did not come");
    failures++;
  } else if (decoration_mode != ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE) {
    say("FAILED: the decoration is not server side");
    failures++;
  }
  popup_open(30, 30, 140, 100, 0);
  if (!wait_for(c_popup1)) {
    say("FAILED: no configure for the popup");
    failures++;
  }
  popup_open(140, 0, 120, 80, 0);
  if (!wait_for(c_popup2)) {
    say("FAILED: no configure for the nested popup");
    failures++;
  }
  wl_display_roundtrip(display);
  popups_close();
  /* The sub-surface moved, and taken away and made again. */
  wl_subsurface_set_position(subsurface, 40, 30);
  draw_main();
  wl_display_roundtrip(display);
  wl_subsurface_destroy(subsurface);
  subsurface = wl_subcompositor_get_subsurface(subcompositor, sub_surface, main_surface);
  wl_subsurface_place_above(subsurface, main_surface);
  wl_surface_attach(sub_surface, sub_buf.buffer, 0, 0);
  wl_surface_commit(sub_surface);
  draw_main();
  wl_display_roundtrip(display);
  if (getenv("WL_TEST_AXIS") != NULL && !wait_for(c_axis)) {
    say("FAILED: no axis event");
    failures++;
  }
  if (deco != NULL)
    zxdg_toplevel_decoration_v1_destroy(deco);
  wl_subsurface_destroy(subsurface);
  subsurface = NULL;
  wl_surface_destroy(sub_surface);
  xdg_toplevel_destroy(toplevel);
  xdg_surface_destroy(main_xs);
  wl_surface_destroy(main_surface);
  wl_display_roundtrip(display);
  say("%s: decoration %d, popups configured %d, axis events %d", failures ? "FAILED" : "passed",
      decoration_mode, popups_configured, axis_events);
  wl_display_disconnect(display);
  return failures ? 1 : 0;
}
