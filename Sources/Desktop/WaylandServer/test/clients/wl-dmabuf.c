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

/* wl-dmabuf: zwp_linux_dmabuf_v1 with V3D buffer objects (Doc.Plans.Wayland
 * 11.7).  Two 256 by 256 BOs from the V3D driver (V3D_CreateBO, mapped with
 * V3D_MapBO: contiguous, uncached, the scaler can read them), each given a
 * global name (V3D_ExportBO) and passed to the compositor as the "dmabuf":
 * a memfd holding the record "V3DB", 1, the name, the size.  Each frame
 * draws moving diagonal stripes into the BO released longest ago and
 * commits it.  With *WimpPlanes Surfaces On the window's buffer is a plane
 * of its own (*WimpPlanes says how many surface buffers were given).
 * Stops after -t <seconds>, or when closed. */

#include "wl-common.h"

#include "kernel.h"
#include "swis.h"

#define W 256
#define H 256
#define V3D_CreateBO 0x81C81
#define V3D_MapBO    0x81C82
#define V3D_FreeBO   0x81C83
#define V3D_ExportBO 0x81C8A
#define DRM_FORMAT_XRGB8888 0x34325258u

typedef struct {
  struct wl_buffer *buffer;
  uint32_t         *pixels;
  long              handle;
  bool              busy;
} bo_t;

static bo_t bos[2];
static bool frame_due = true;

static void bo_release(void *data, struct wl_buffer *b)
{
  (void)b;
  ((bo_t *)data)->busy = false;
}

static const struct wl_buffer_listener bo_listener = { bo_release };

static void frame_done(void *data, struct wl_callback *cb, uint32_t t)
{
  (void)data;
  (void)t;
  wl_callback_destroy(cb);
  frame_due = true;
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void bo_make(bo_t *bo)
{
  _kernel_oserror           *e;
  long                       at = 0, bus = 0, name = 0;
  uint32_t                   record[4];
  int                        fd;
  struct zwp_linux_buffer_params_v1 *params;

  if ((e = _swix(V3D_CreateBO, _INR(0, 1) | _OUT(0), 0L, (long)(W * H * 4), &bo->handle)) != NULL ||
      (e = _swix(V3D_MapBO, _INR(0, 1) | _OUTR(0, 1), 0L, bo->handle, &at, &bus)) != NULL ||
      (e = _swix(V3D_ExportBO, _INR(0, 1) | _OUT(0), 0L, bo->handle, &name)) != NULL) {
    fprintf(stderr, "wl-dmabuf: the V3D: %s\n", e->errmess);
    exit(1);
  }
  bo->pixels = (uint32_t *)(uintptr_t)at;
  printf("wl-dmabuf: BO %ld at &%lX (bus &%08lX), global name &%lX\n", bo->handle,
         (unsigned long)at, (unsigned long)bus, (unsigned long)name);
  record[0] = 0x42443356u;                /* "V3DB" */
  record[1] = 1;
  record[2] = (uint32_t)name;
  record[3] = W * H * 4;
  fd = memfd_create("wl-dmabuf", MFD_CLOEXEC);
  if (fd < 0 || write(fd, record, sizeof record) != (ssize_t)sizeof record)
    wl_die("no memfd for the BO's record");
  params = zwp_linux_dmabuf_v1_create_params(wl.dmabuf);
  zwp_linux_buffer_params_v1_add(params, fd, 0, 0, W * 4, 0, 0);
  bo->buffer = zwp_linux_buffer_params_v1_create_immed(params, W, H, DRM_FORMAT_XRGB8888, 0);
  zwp_linux_buffer_params_v1_destroy(params);
  close(fd);
  wl_buffer_add_listener(bo->buffer, &bo_listener, bo);
}

static void draw(uint32_t *p, unsigned n)
{
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      unsigned s = (unsigned)(x + y + (int)n * 3) / 16u;

      p[y * W + x] = s & 1u ? 0xFF2060C0u : 0xFFE0E040u;
    }
}

int main(int argc, char *argv[])
{
  unsigned n = 0;
  uint64_t start, limit = 0;

  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    limit = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-dmabuf", "wl-dmabuf: V3D buffer objects");
  if (wl.dmabuf == NULL)
    wl_die("the compositor has no zwp_linux_dmabuf_v1 (no V3D driver?)");
  bo_make(&bos[0]);
  bo_make(&bos[1]);
  wl_display_roundtrip(wl.display);       /* a refused buffer is a protocol error here */
  fflush(stdout);
  start = now_ns();
  while (!wl.closed && (limit == 0 || now_ns() - start < limit)) {
    if (frame_due) {
      bo_t *b = !bos[0].busy ? &bos[0] : !bos[1].busy ? &bos[1] : NULL;

      if (b != NULL) {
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
  printf("wl-dmabuf: %u frames\n", n);
  for (unsigned i = 0; i < 2; i++) {
    wl_buffer_destroy(bos[i].buffer);
    (void)_swix(V3D_FreeBO, _INR(0, 1), 0L, bos[i].handle);
  }
  wl_display_roundtrip(wl.display);
  return 0;
}
