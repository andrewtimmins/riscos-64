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

/* ext-test.c: c.ext's protocols on the host (gmake hosttest), against the
 * host's libwayland: a server thread with c.ext's globals and a stand-in
 * wl_compositor whose commit calls c.ext as c.server does, and a client in
 * the main thread speaking the real protocol.  The Wimp and the GPU are
 * the test's _swix: ImportBO gives handle 7, every commit is Presented at
 * once with known times except every third, which is Discarded.
 *
 *   ext-test          scale 120: viewports, fractional scale, presentation,
 *                     linux-dmabuf, the viewport's errors
 *   ext-test 180      WaylandServer$Scale 180: the destination in screen
 *                     pixels is the logical one times 1.5
 */

#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>
#include <wayland-server.h>
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "presentation-time-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"

#include "kernel.h"
#include "swis.h"
#include "ext.h"

static struct wl_resource *last_res;
static unsigned checks, failures;

static void check(bool ok, const char *fmt, ...)
{
  va_list ap;

  checks++;
  if (!ok)
    failures++;
  printf("ext-test: %s: ", ok ? "ok" : "FAILED");
  va_start(ap, fmt);
  vprintf(fmt, ap);
  va_end(ap);
  printf("\n");
}

/* --- the Wimp and the kernel, as the test's ------------------------------------- */

static const char *scale_text;

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror none = { 0x1E4, "Variable not found" };
  va_list ap;

  (void)mask;
  va_start(ap, mask);
  if (swi == OS_ReadVarVal) {
    const char *name = va_arg(ap, const char *);
    char       *buf = va_arg(ap, char *);
    long        size = va_arg(ap, long);
    long       *len;

    (void)va_arg(ap, long);
    (void)va_arg(ap, long);
    len = va_arg(ap, long *);
    va_end(ap);
    if (scale_text == NULL || strcmp(name, "WaylandServer$Scale") != 0)
      return &none;
    snprintf(buf, (size_t)size, "%s", scale_text);
    *len = (long)strlen(buf);
    return NULL;
  }
  if (swi == OS_Descriptor) {             /* the kernel's list of devices */
    static _kernel_oserror not_source = { 0x4EC, "That descriptor is not a module's handle" };
    long reason = va_arg(ap, long);

    if (reason == 43) {                   /* DeviceSources: one GPU */
      long  index = va_arg(ap, long);
      char *name = va_arg(ap, char *);
      long  size = va_arg(ap, long);
      long *chunk = va_arg(ap, long *), *next = va_arg(ap, long *);

      if (index == 0) {
        snprintf(name, (size_t)size, "dri/renderD128");
        *chunk = 0x81C80;
        *next = 1;
      } else {
        *chunk = -1;
        *next = 16;
      }
      va_end(ap);
      return NULL;
    }
    va_end(ap);                           /* 26, Handle: a memfd is no module's */
    return &not_source;
  }
  if (swi == Wimp_Extend) {
    long *out, reason;

    (void)va_arg(ap, long);               /* 65 */
    reason = va_arg(ap, long);
    if (reason == 0) {                    /* 65, 0: R3 flags, no YUV here */
      out = va_arg(ap, long *);
      *out = 0;
      va_end(ap);
      return NULL;
    }
    for (int i = 2; i < 9; i++)           /* 65, 10: ImportBO, R2-R8 */
      (void)va_arg(ap, long);
    out = va_arg(ap, long *);
    *out = 7;
    va_end(ap);
    return NULL;
  }
  va_end(ap);
  return &none;
}

/* --- c.server, as the test's --------------------------------------------------------- */

struct client {
  int unused;
};
static struct client the_client;

bool server_call(client_t *c, void (*job)(client_t *, void *), void *arg)
{
  job(c, arg);
  return true;
}

typedef struct {
  int32_t wimp, w, h;
} test_buffer_t;

static void test_buffer_destroy(struct wl_client *client, struct wl_resource *res)
{
  (void)client;
  wl_resource_destroy(res);
}

static const struct wl_buffer_interface test_buffer_impl = { .destroy = test_buffer_destroy };

static void test_buffer_gone(struct wl_resource *res)
{
  free(wl_resource_get_user_data(res));
}

bool server_buffer_adopt(client_t *c, struct wl_resource *res, int32_t wimp, int32_t width,
                         int32_t height, uint32_t shm_format)
{
  test_buffer_t *b = calloc(1, sizeof *b);

  (void)c;
  (void)shm_format;
  if (b == NULL)
    return false;
  b->wimp = wimp;
  b->w = width;
  b->h = height;
  wl_resource_set_implementation(res, &test_buffer_impl, b, test_buffer_gone);
  return true;
}

client_t *server_client_of(struct wl_client *client)
{
  (void)client;
  return &the_client;
}

const char *server_client_name(const client_t *c)
{
  (void)c;
  return "ext-test";
}

void server_log(const char *format, ...)
{
  va_list ap;

  va_start(ap, format);
  printf("ext-test: server: ");
  vprintf(format, ap);
  printf("\n");
  va_end(ap);
}

/* --- a stand-in wl_compositor, committing as c.server does ------------------------------- */

static struct {
  int32_t  vp[6];
  bool     vp_set, present;
  int32_t  shown_w, shown_h;
  bool     shown;
  uint32_t serial;
  int32_t  buf_w, buf_h;
} last;

typedef struct {
  struct wl_resource *res;
  struct wl_resource *pending;
  bool                attached;
  int32_t             buf_w, buf_h;
  uint32_t            serial;
} test_surface_t;

static void s_destroy(struct wl_client *c, struct wl_resource *r) { (void)c; wl_resource_destroy(r); }
static void s_attach(struct wl_client *c, struct wl_resource *r, struct wl_resource *b, int32_t x,
                     int32_t y)
{
  test_surface_t *s = wl_resource_get_user_data(r);

  (void)c;
  (void)x;
  (void)y;
  s->pending = b;
  s->attached = true;
}
static void s_damage(struct wl_client *c, struct wl_resource *r, int32_t x, int32_t y, int32_t w,
                     int32_t h) { (void)c; (void)r; (void)x; (void)y; (void)w; (void)h; }
static void s_frame(struct wl_client *c, struct wl_resource *r, uint32_t id) { (void)c; (void)r; (void)id; }
static void s_region(struct wl_client *c, struct wl_resource *r, struct wl_resource *g) { (void)c; (void)r; (void)g; }
static void s_transform(struct wl_client *c, struct wl_resource *r, int32_t t) { (void)c; (void)r; (void)t; }
static void s_scale(struct wl_client *c, struct wl_resource *r, int32_t t) { (void)c; (void)r; (void)t; }
static void s_offset(struct wl_client *c, struct wl_resource *r, int32_t x, int32_t y) { (void)c; (void)r; (void)x; (void)y; }

static void s_commit(struct wl_client *c, struct wl_resource *r)
{
  test_surface_t *s = wl_resource_get_user_data(r);
  int32_t         block[8];

  (void)c;
  if (s->attached) {
    test_buffer_t *b = s->pending != NULL ? wl_resource_get_user_data(s->pending) : NULL;

    s->buf_w = b != NULL ? b->w : -1;
    s->buf_h = b != NULL ? b->h : -1;
    s->attached = false;
  }
  memset(&last, 0, sizeof last);
  last_res = r;
  last.buf_w = s->buf_w;
  last.buf_h = s->buf_h;
  if (!ext_commit(r, s->buf_w, s->buf_h, last.vp, &last.vp_set, &last.present))
    return;
  last.shown = ext_shown_size(r, &last.shown_w, &last.shown_h);
  last.serial = ++s->serial;
  ext_committed(r, last.serial);
  if (!last.present)
    return;
  /* The Wimp's answer: Presented at 5.000000123 s, vblank 1000 + serial,
   * refresh 16666666 ns, vsync | hw clock | hw completion; every third
   * commit Discarded. */
  memset(block, 0, sizeof block);
  block[1] = last.serial % 3u == 0 ? 10 : 9;
  block[2] = (int32_t)last.serial;
  block[3] = (int32_t)(1000u + last.serial);
  block[4] = (int32_t)(5000000123u & 0xFFFFFFFFu);
  block[5] = (int32_t)(5000000123u >> 32);
  block[6] = 16666666;
  block[7] = 7;
  ext_event(r, block);
}

static const struct wl_surface_interface surface_impl = {
  .destroy = s_destroy, .attach = s_attach, .damage = s_damage, .frame = s_frame,
  .set_opaque_region = s_region, .set_input_region = s_region, .commit = s_commit,
  .set_buffer_transform = s_transform, .set_buffer_scale = s_scale, .damage_buffer = s_damage,
  .offset = s_offset
};

static void surface_gone(struct wl_resource *r)
{
  free(wl_resource_get_user_data(r));
}

static void comp_create_surface(struct wl_client *c, struct wl_resource *r, uint32_t id)
{
  test_surface_t *s = calloc(1, sizeof *s);

  s->res = wl_resource_create(c, &wl_surface_interface, wl_resource_get_version(r), id);
  s->buf_w = s->buf_h = -1;
  wl_resource_set_implementation(s->res, &surface_impl, s, surface_gone);
}

static void comp_create_region(struct wl_client *c, struct wl_resource *r, uint32_t id)
{
  (void)c;
  (void)r;
  (void)id;
}

static const struct wl_compositor_interface comp_impl = { comp_create_surface, comp_create_region };

static void bind_comp(struct wl_client *c, void *data, uint32_t version, uint32_t id)
{
  struct wl_resource *r = wl_resource_create(c, &wl_compositor_interface, (int)version, id);

  (void)data;
  wl_resource_set_implementation(r, &comp_impl, NULL, NULL);
}

static struct wl_display *server;

static void *server_thread(void *arg)
{
  (void)arg;
  wl_display_run(server);
  return NULL;
}

/* --- the client ---------------------------------------------------------------------------- */

static struct {
  struct wl_compositor                  *comp;
  struct wp_viewporter                  *viewporter;
  struct wp_fractional_scale_manager_v1 *fractions;
  struct wp_presentation                *presentation;
  struct zwp_linux_dmabuf_v1            *dmabuf;
  uint32_t clock_id, scale, formats, modifiers, failed, presented, discarded;
  uint64_t pres_ns, pres_seq;
  uint32_t pres_refresh, pres_flags;
} cl;

static void reg_global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t v)
{
  (void)d;
  if (strcmp(iface, "wl_compositor") == 0)
    cl.comp = wl_registry_bind(r, name, &wl_compositor_interface, 4);
  else if (strcmp(iface, "wp_viewporter") == 0)
    cl.viewporter = wl_registry_bind(r, name, &wp_viewporter_interface, 1);
  else if (strcmp(iface, "wp_fractional_scale_manager_v1") == 0)
    cl.fractions = wl_registry_bind(r, name, &wp_fractional_scale_manager_v1_interface, 1);
  else if (strcmp(iface, "wp_presentation") == 0)
    cl.presentation = wl_registry_bind(r, name, &wp_presentation_interface, 1);
  else if (strcmp(iface, "zwp_linux_dmabuf_v1") == 0)
    cl.dmabuf = wl_registry_bind(r, name, &zwp_linux_dmabuf_v1_interface, v < 3 ? v : 3);
}
static void reg_remove(void *d, struct wl_registry *r, uint32_t n) { (void)d; (void)r; (void)n; }
static const struct wl_registry_listener reg_listener = { reg_global, reg_remove };

static void pres_clock(void *d, struct wp_presentation *p, uint32_t id) { (void)d; (void)p; cl.clock_id = id; }
static const struct wp_presentation_listener pres_listener = { pres_clock };

static void frac_scale(void *d, struct wp_fractional_scale_v1 *f, uint32_t s) { (void)d; (void)f; cl.scale = s; }
static const struct wp_fractional_scale_v1_listener frac_listener = { frac_scale };

static void dm_format(void *d, struct zwp_linux_dmabuf_v1 *z, uint32_t f) { (void)d; (void)z; (void)f; cl.formats++; }
static void dm_modifier(void *d, struct zwp_linux_dmabuf_v1 *z, uint32_t f, uint32_t hi, uint32_t lo)
{
  (void)d; (void)z; (void)f;
  if (hi == 0 && lo == 0)
    cl.modifiers++;
}
static const struct zwp_linux_dmabuf_v1_listener dm_listener = { dm_format, dm_modifier };

static void fb_sync(void *d, struct wp_presentation_feedback *f, struct wl_output *o) { (void)d; (void)f; (void)o; }
static void fb_presented(void *d, struct wp_presentation_feedback *f, uint32_t sh, uint32_t sl,
                         uint32_t ns, uint32_t refresh, uint32_t qh, uint32_t ql, uint32_t flags)
{
  (void)d;
  cl.presented++;
  cl.pres_ns = ((uint64_t)sh << 32 | sl) * 1000000000u + ns;
  cl.pres_seq = (uint64_t)qh << 32 | ql;
  cl.pres_refresh = refresh;
  cl.pres_flags = flags;
  wp_presentation_feedback_destroy(f);
}
static void fb_discarded(void *d, struct wp_presentation_feedback *f) { (void)d; cl.discarded++; wp_presentation_feedback_destroy(f); }
static const struct wp_presentation_feedback_listener fb_listener = { fb_sync, fb_presented, fb_discarded };

static void params_created(void *d, struct zwp_linux_buffer_params_v1 *p, struct wl_buffer *b) { (void)d; (void)p; (void)b; }
static void params_failed(void *d, struct zwp_linux_buffer_params_v1 *p) { (void)d; (void)p; cl.failed++; }
static const struct zwp_linux_buffer_params_v1_listener params_listener = { params_created, params_failed };

static int bo_record(uint32_t magic, uint32_t name, uint32_t size)
{
  uint32_t rec[4] = { magic, 1, name, size };
  int      fd = memfd_create("ext-test", 0);

  if (write(fd, rec, sizeof rec) != (ssize_t)sizeof rec)
    abort();
  return fd;
}

static struct wl_buffer *bo_buffer(struct wl_display *d, int32_t w, int32_t h)
{
  struct zwp_linux_buffer_params_v1 *p = zwp_linux_dmabuf_v1_create_params(cl.dmabuf);
  int                                fd = bo_record(0x42443356u, 0x1001, (uint32_t)(w * h * 4));
  struct wl_buffer                  *b;

  zwp_linux_buffer_params_v1_add(p, fd, 0, 0, (uint32_t)w * 4u, 0, 0);
  b = zwp_linux_buffer_params_v1_create_immed(p, w, h, 0x34325258u, 0);
  zwp_linux_buffer_params_v1_destroy(p);
  close(fd);
  wl_display_roundtrip(d);
  return b;
}

int main(int argc, char *argv[])
{
  int                  fds[2];
  pthread_t            thread;
  struct wl_display   *d;
  struct wl_registry  *reg;
  struct wl_surface   *s;
  struct wp_viewport  *v;
  struct wl_buffer    *b;
  int                  scale = argc > 1 ? atoi(argv[1]) : 120;

  if (argc > 1)
    scale_text = argv[1];
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0)
    return 2;
  server = wl_display_create();
  wl_global_create(server, &wl_compositor_interface, 5, NULL, bind_comp);
  ext_register(server);
  (void)wl_client_create(server, fds[0]);
  pthread_create(&thread, NULL, server_thread, NULL);
  d = wl_display_connect_to_fd(fds[1]);
  reg = wl_display_get_registry(d);
  wl_registry_add_listener(reg, &reg_listener, NULL);
  wl_display_roundtrip(d);
  check(cl.comp && cl.viewporter && cl.fractions && cl.presentation && cl.dmabuf,
        "the globals: wp_viewporter, wp_fractional_scale_manager_v1, wp_presentation, "
        "zwp_linux_dmabuf_v1 (v3)");
  wp_presentation_add_listener(cl.presentation, &pres_listener, NULL);
  zwp_linux_dmabuf_v1_add_listener(cl.dmabuf, &dm_listener, NULL);
  wl_display_roundtrip(d);
  check(cl.clock_id == CLOCK_MONOTONIC, "wp_presentation.clock_id %u (CLOCK_MONOTONIC %d)",
        cl.clock_id, CLOCK_MONOTONIC);
  check(cl.formats == 2 && cl.modifiers == 2, "linux-dmabuf: %u formats, %u LINEAR modifiers "
        "(want 2 and 2)", cl.formats, cl.modifiers);

  s = wl_compositor_create_surface(cl.comp);
  {
    struct wp_fractional_scale_v1 *f =
        wp_fractional_scale_manager_v1_get_fractional_scale(cl.fractions, s);

    wp_fractional_scale_v1_add_listener(f, &frac_listener, NULL);
    wl_display_roundtrip(d);
    check(cl.scale == (uint32_t)scale, "preferred_scale %u (want %d)", cl.scale, scale);
  }

  /* A GPU BO's record as the dmabuf; a bad one fails. */
  b = bo_buffer(d, 160, 120);
  {
    struct zwp_linux_buffer_params_v1 *p = zwp_linux_dmabuf_v1_create_params(cl.dmabuf);
    int                                fd = bo_record(0x12345678u, 1, 4096);

    zwp_linux_buffer_params_v1_add_listener(p, &params_listener, NULL);
    zwp_linux_buffer_params_v1_add(p, fd, 0, 0, 64, 0, 0);
    zwp_linux_buffer_params_v1_create(p, 16, 16, 0x34325258u, 0);
    close(fd);
    wl_display_roundtrip(d);
    check(cl.failed == 1, "a descriptor that is not a BO record: created failed (%u)", cl.failed);
    zwp_linux_buffer_params_v1_destroy(p);
  }

  /* No viewport: nothing for the Wimp at scale 120, the buffer's size. */
  wl_surface_attach(s, b, 0, 0);
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  if (scale == 120)
    check(!last.vp_set && last.buf_w == 160, "a buffer and no viewport: no viewport for the Wimp "
          "(set %d), buffer %dx%d", last.vp_set, (int)last.buf_w, (int)last.buf_h);
  else
    check(last.vp_set && last.vp[4] == 160 * scale / 120 && last.shown_w == 160 * scale / 120,
          "scale %d, no viewport: the buffer shown at %dx%d (want %d)", scale,
          (int)last.vp[4], (int)last.vp[5], 160 * scale / 120);

  /* A destination. */
  v = wp_viewporter_get_viewport(cl.viewporter, s);
  wp_viewport_set_destination(v, 480, 360);
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  check(last.vp_set && last.vp[2] == -1 && last.vp[4] == 480 * scale / 120 &&
        last.vp[5] == 360 * scale / 120 && last.shown_w == 480 * scale / 120,
        "set_destination 480x360: the Wimp's viewport src %d dst %dx%d, shown %dx%d",
        (int)last.vp[2], (int)last.vp[4], (int)last.vp[5], (int)last.shown_w, (int)last.shown_h);

  /* GTK 4 (15/12/2026): a destination, the surface's logical size, and a
   * window geometry inside it, its shadow margin outside: the geometry
   * shown, the buffer's part of it the Wimp's source.  As big as the
   * buffer, then twice it (a buffer at half the size). */
  wp_viewport_set_destination(v, 160, 120);
  ext_geometry(last_res, 20, 15, 120, 90);
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  check(last.vp_set && last.vp[0] == 20 * 256 && last.vp[1] == 15 * 256 && last.vp[2] == 120 * 256 &&
        last.vp[3] == 90 * 256 && last.vp[4] == 120 * scale / 120 && last.shown_w == 120 * scale / 120 &&
        last.shown_h == 90 * scale / 120,
        "destination 160x120, geometry 20,15 120x90: src %d,%d %dx%d (24.8), dst %dx%d, shown %dx%d",
        (int)last.vp[0], (int)last.vp[1], (int)last.vp[2], (int)last.vp[3], (int)last.vp[4],
        (int)last.vp[5], (int)last.shown_w, (int)last.shown_h);
  wp_viewport_set_destination(v, 320, 240);
  ext_geometry(last_res, 40, 30, 240, 180);
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  check(last.vp_set && last.vp[0] == 20 * 256 && last.vp[2] == 120 * 256 &&
        last.vp[4] == 240 * scale / 120 && last.shown_w == 240 * scale / 120,
        "destination 320x240, geometry 40,30 240x180: src %d,%d %dx%d (24.8), dst %dx%d",
        (int)last.vp[0], (int)last.vp[1], (int)last.vp[2], (int)last.vp[3], (int)last.vp[4],
        (int)last.vp[5]);
  ext_geometry(last_res, 0, 0, 0, 0);

  /* A crop with no destination: its size. */
  wp_viewport_set_destination(v, -1, -1);
  wp_viewport_set_source(v, 0, 0, wl_fixed_from_int(80), wl_fixed_from_int(60));
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  check(last.vp_set && last.vp[2] == 80 * 256 && last.vp[3] == 60 * 256 &&
        last.vp[4] == 80 * scale / 120 && last.shown_w == 80 * scale / 120,
        "set_source 0,0 80x60: src %dx%d (24.8), dst %dx%d", (int)last.vp[2], (int)last.vp[3],
        (int)last.vp[4], (int)last.vp[5]);

  /* Unchanged: not sent again. */
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  check(!last.vp_set, "a commit changing nothing sends no viewport");

  /* Presentation: presented with the Wimp's times, then the third commit
   * discarded. */
  {
    struct wp_presentation_feedback *f = wp_presentation_feedback(cl.presentation, s);

    wp_presentation_feedback_add_listener(f, &fb_listener, NULL);
    wl_surface_commit(s);
    wl_display_roundtrip(d);
    check(cl.presented == 1 && cl.pres_ns == 5000000123u && cl.pres_seq == 1000u + last.serial &&
          cl.pres_refresh == 16666666 && cl.pres_flags == 7,
          "presented: %u, at %llu ns, vblank %llu (want %u), refresh %u, flags %u", cl.presented,
          (unsigned long long)cl.pres_ns, (unsigned long long)cl.pres_seq, 1000u + last.serial,
          cl.pres_refresh, cl.pres_flags);
    while (last.serial % 3u != 2u) {      /* to just before a discarded one */
      wl_surface_commit(s);
      wl_display_roundtrip(d);
    }
    f = wp_presentation_feedback(cl.presentation, s);
    wp_presentation_feedback_add_listener(f, &fb_listener, NULL);
    wl_surface_commit(s);
    wl_display_roundtrip(d);
    check(cl.discarded == 1, "a commit the Wimp discarded: discarded (%u)", cl.discarded);
  }

  /* The viewport's rules: a source outside the buffer is out_of_buffer. */
  wp_viewport_set_source(v, wl_fixed_from_int(100), 0, wl_fixed_from_int(80), wl_fixed_from_int(60));
  wl_surface_commit(s);
  wl_display_roundtrip(d);
  {
    const struct wl_interface *iface = NULL;
    uint32_t                   id = 0;
    int                        code = wl_display_get_protocol_error(d, &iface, &id);

    check(iface == &wp_viewport_interface && code == WP_VIEWPORT_ERROR_OUT_OF_BUFFER,
          "a source past the buffer's edge: %s error %d (want wp_viewport %d)",
          iface ? iface->name : "no", code, WP_VIEWPORT_ERROR_OUT_OF_BUFFER);
  }
  printf("ext-test: scale %d: %u checks, %u failed\n", scale, checks, failures);
  return failures != 0;
}
