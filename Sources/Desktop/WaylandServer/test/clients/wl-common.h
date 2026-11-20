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

/* wl-common.h: what the step 5 test clients (Doc.Plans.Wayland 12.9) share:
 * the connection, the globals, one xdg toplevel and wl_shm buffers.  Each
 * client is one .c file that includes this once.  Plain libwayland-client;
 * they would build and run against any compositor. */

#ifndef wl_common_h
#define wl_common_h

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "presentation-time-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"

static struct {
  const char                               *name;
  struct wl_display                        *display;
  struct wl_registry                       *registry;
  struct wl_compositor                     *compositor;
  struct wl_shm                            *shm;
  struct xdg_wm_base                       *wm;
  struct wp_viewporter                     *viewporter;
  struct wp_fractional_scale_manager_v1    *fractions;
  struct wp_presentation                   *presentation;
  struct zwp_linux_dmabuf_v1               *dmabuf;
  uint32_t                                  clock_id;
  struct wl_surface                        *surface;
  struct xdg_surface                       *xsurface;
  struct xdg_toplevel                      *toplevel;
  bool                                      configured, closed;
  int32_t                                   config_w, config_h;
} wl;

static void wl_die(const char *what)
{
  fprintf(stderr, "%s: %s\n", wl.name, what);
  exit(1);
}

static void wm_ping(void *data, struct xdg_wm_base *wm, uint32_t serial)
{
  (void)data;
  xdg_wm_base_pong(wm, serial);
}

static const struct xdg_wm_base_listener wm_listener = { .ping = wm_ping };

static void presentation_clock(void *data, struct wp_presentation *p, uint32_t id)
{
  (void)data;
  (void)p;
  wl.clock_id = id;
}

static const struct wp_presentation_listener presentation_listener = {
  .clock_id = presentation_clock
};

static void global_add(void *data, struct wl_registry *r, uint32_t name, const char *iface,
                       uint32_t version)
{
  (void)data;
  if (strcmp(iface, wl_compositor_interface.name) == 0)
    wl.compositor = wl_registry_bind(r, name, &wl_compositor_interface, version < 4 ? version : 4);
  else if (strcmp(iface, wl_shm_interface.name) == 0)
    wl.shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
  else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
    wl.wm = wl_registry_bind(r, name, &xdg_wm_base_interface, 1);
    xdg_wm_base_add_listener(wl.wm, &wm_listener, NULL);
  } else if (strcmp(iface, wp_viewporter_interface.name) == 0)
    wl.viewporter = wl_registry_bind(r, name, &wp_viewporter_interface, 1);
  else if (strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0)
    wl.fractions = wl_registry_bind(r, name, &wp_fractional_scale_manager_v1_interface, 1);
  else if (strcmp(iface, wp_presentation_interface.name) == 0) {
    wl.presentation = wl_registry_bind(r, name, &wp_presentation_interface, 1);
    wp_presentation_add_listener(wl.presentation, &presentation_listener, NULL);
  } else if (strcmp(iface, zwp_linux_dmabuf_v1_interface.name) == 0 && version >= 3)
    wl.dmabuf = wl_registry_bind(r, name, &zwp_linux_dmabuf_v1_interface, 3);
}

static void global_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data;
  (void)r;
  (void)name;
}

static const struct wl_registry_listener registry_listener = { global_add, global_remove };

static void xsurface_configure(void *data, struct xdg_surface *x, uint32_t serial)
{
  (void)data;
  xdg_surface_ack_configure(x, serial);
  wl.configured = true;
}

static const struct xdg_surface_listener xsurface_listener = { xsurface_configure };

static void toplevel_configure(void *data, struct xdg_toplevel *t, int32_t w, int32_t h,
                               struct wl_array *states)
{
  (void)data;
  (void)t;
  (void)states;
  wl.config_w = w;
  wl.config_h = h;
}

static void toplevel_close(void *data, struct xdg_toplevel *t)
{
  (void)data;
  (void)t;
  wl.closed = true;
}

static const struct xdg_toplevel_listener toplevel_listener = {
  .configure = toplevel_configure, .close = toplevel_close
};

/* -t <seconds>: stop after that long; --test (the host test, test/host/run):
 * a short run that exits 0 only if what the client checks worked. */
static bool wl_testing;

static inline uint64_t wl_limit(int argc, char *argv[], uint64_t otherwise)
{
  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    return (uint64_t)atoi(argv[2]) * 1000000000u;
  if (argc > 1 && strcmp(argv[1], "--test") == 0) {
    wl_testing = true;
    return 2000000000u;
  }
  return otherwise;
}

/* Connected, the globals bound, one toplevel with this title made and
 * configured (no buffer yet). */
static inline void wl_start(const char *name, const char *title)
{
  wl.name = name;
  if ((wl.display = wl_display_connect(NULL)) == NULL)
    wl_die("no Wayland display (is WAYLAND_DISPLAY set? *WaylandServer Start)");
  wl.registry = wl_display_get_registry(wl.display);
  wl_registry_add_listener(wl.registry, &registry_listener, NULL);
  wl_display_roundtrip(wl.display);
  wl_display_roundtrip(wl.display);       /* the globals' first events */
  if (wl.compositor == NULL || wl.shm == NULL || wl.wm == NULL)
    wl_die("the compositor has no wl_compositor, wl_shm or xdg_wm_base");
  wl.surface = wl_compositor_create_surface(wl.compositor);
  wl.xsurface = xdg_wm_base_get_xdg_surface(wl.wm, wl.surface);
  xdg_surface_add_listener(wl.xsurface, &xsurface_listener, NULL);
  wl.toplevel = xdg_surface_get_toplevel(wl.xsurface);
  xdg_toplevel_add_listener(wl.toplevel, &toplevel_listener, NULL);
  xdg_toplevel_set_title(wl.toplevel, title);
  xdg_toplevel_set_app_id(wl.toplevel, name);
  wl_surface_commit(wl.surface);
  while (!wl.configured)
    if (wl_display_dispatch(wl.display) < 0)
      wl_die("the connection ended before the first configure");
}

/* A wl_shm buffer of w by h, its pixels mapped. */
typedef struct {
  struct wl_buffer *buffer;
  uint32_t         *pixels;
  int32_t           w, h;
  bool              busy;
} shm_buffer_t;

static void buffer_release(void *data, struct wl_buffer *b)
{
  (void)b;
  ((shm_buffer_t *)data)->busy = false;
}

static const struct wl_buffer_listener buffer_listener = { buffer_release };

static inline void shm_buffer(shm_buffer_t *sb, int32_t w, int32_t h, uint32_t format)
{
  size_t              size = (size_t)w * (size_t)h * 4u;
  int                 fd = memfd_create(wl.name, MFD_CLOEXEC);
  struct wl_shm_pool *pool;

  if (fd < 0 || ftruncate(fd, (off_t)size) != 0)
    wl_die("no shared memory for a buffer");
  sb->pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (sb->pixels == MAP_FAILED)
    wl_die("the buffer could not be mapped");
  pool = wl_shm_create_pool(wl.shm, fd, (int32_t)size);
  sb->buffer = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, format);
  wl_buffer_add_listener(sb->buffer, &buffer_listener, sb);
  wl_shm_pool_destroy(pool);
  close(fd);
  sb->w = w;
  sb->h = h;
  sb->busy = false;
}

/* Events dispatched, waiting up to ms for some; negative if the
 * connection has ended. */
static inline int wl_wait(int ms)
{
  struct pollfd p;
  int           r;

  while (wl_display_prepare_read(wl.display) != 0)
    if (wl_display_dispatch_pending(wl.display) < 0)
      return -1;
  if (wl_display_flush(wl.display) < 0 && errno != EAGAIN) {
    wl_display_cancel_read(wl.display);
    return -1;
  }
  p.fd = wl_display_get_fd(wl.display);
  p.events = POLLIN;
  p.revents = 0;
  r = poll(&p, 1, ms);
  if (r > 0) {
    if (wl_display_read_events(wl.display) < 0)
      return -1;
  } else {
    wl_display_cancel_read(wl.display);
  }
  return wl_display_dispatch_pending(wl.display);
}

static inline uint64_t now_ns(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

#endif
