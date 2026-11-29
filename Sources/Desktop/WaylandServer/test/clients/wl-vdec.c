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

/* wl-vdec: decoded frames to the WaylandServer with no copy by the CPU
 * (Doc.Plans.VideoDisplay stage 2's decoder-fed test client).  An H.264
 * elementary stream (Annex B, with access unit delimiters, as VDecTest
 * takes) is decoded by /dev/video10; each CAPTURE buffer is exported once
 * (VIDIOC_EXPBUF) and made a zwp_linux_dmabuf_v1 buffer of the decoder's
 * format (YUV420 on the Pi, NV12 on the RK3399); the frames are shown in
 * order at the given rate, each buffer queued to the decoder again when
 * the server releases it, as a player does.
 *
 *   wl-vdec [-f] [-s <w>x<h>] [-r <fps>] [-n <frames>] [-l <loops>] <stream.h264>
 *
 * -f full screen (scaled to the screen with wp_viewport if the server
 * configures a size); -s shown at w by h (wp_viewport's destination: the
 * server scales).  Prints the decoder's format and colours, the frames
 * decoded and shown, the releases, the time and the frame rate reached;
 * exit 1 on any failure. */

#include "wl-common.h"

#include <sys/ioctl.h>

/* V4L2, as videodev2.h lays it out on AArch64 (VideoDecode's c.v4l2). */
#define VIDIOC_G_FMT       0xC0D05604u
#define VIDIOC_S_FMT       0xC0D05605u
#define VIDIOC_REQBUFS     0xC0145608u
#define VIDIOC_QUERYBUF    0xC0585609u
#define VIDIOC_QBUF        0xC058560Fu
#define VIDIOC_EXPBUF      0xC0405610u
#define VIDIOC_DQBUF       0xC0585611u
#define VIDIOC_STREAMON    0x40045612u
#define VIDIOC_G_SELECTION 0xC040565Eu
#define TYPE_CAPTURE       1u
#define TYPE_OUTPUT        2u
#define MEMORY_MMAP        1u
#define PIX_H264           0x34363248u
#define PIX_NV12           0x3231564Eu
#define PIX_YU12           0x32315559u
#define SEL_COMPOSE        0x0100u
#define DRM_NV12           0x3231564Eu
#define DRM_YUV420         0x32315559u

typedef struct {
  uint32_t width, height, pixelformat, field, bytesperline, sizeimage, colorspace, priv;
  uint32_t flags, ycbcr_enc, quantization, xfer_func;
} pix_t;
typedef struct { uint32_t type, pad; union { pix_t pix; uint8_t raw[200]; } fmt; } fmt_t;
typedef struct { uint32_t count, type, memory, capabilities; uint8_t flags, reserved[3]; } req_t;
typedef struct {
  uint32_t index, type, bytesused, flags, field, pad;
  int64_t  tv_sec, tv_usec;
  uint32_t timecode[4];
  uint32_t sequence, memory;
  union { uint32_t offset; uint64_t userptr; int32_t fd; } m;
  uint32_t length, reserved2, request_fd, pad2;
} vbuf_t;
typedef struct { uint32_t type, index, plane, flags; int32_t fd; uint32_t reserved[11]; } exp_t;
typedef struct { int32_t left, top; uint32_t width, height; } vrect_t;
typedef struct { uint32_t type, target, flags; vrect_t r; uint32_t reserved[9]; } sel_t;

_Static_assert(sizeof(fmt_t) == 208, "v4l2_format");
_Static_assert(sizeof(vbuf_t) == 88, "v4l2_buffer");
_Static_assert(sizeof(exp_t) == 64, "v4l2_exportbuffer");

#define OUTS 4
#define CAPS 24

static int      vfd = -1;
static uint8_t *out_map[OUTS];
static uint32_t out_len[OUTS];
static bool     out_busy[OUTS];
static struct {
  struct wl_buffer *wb;
  bool              with_server, ready;
  uint64_t          seq;
} cap[CAPS];
static unsigned ncap;
static uint64_t decoded, shown, released, next_seq;

static void fail(const char *what)
{
  fprintf(stderr, "wl-vdec: %s (errno %d)\n", what, errno);
  exit(1);
}

static int xioctl(unsigned long req, void *arg)
{
  int r;

  do
    r = ioctl(vfd, req, arg);
  while (r < 0 && errno == EINTR);
  return r;
}

static void cap_release(void *data, struct wl_buffer *b)
{
  unsigned i = (unsigned)(uintptr_t)data;
  vbuf_t   q;

  (void)b;
  cap[i].with_server = false;
  released++;
  memset(&q, 0, sizeof q);
  q.index = i;
  q.type = TYPE_CAPTURE;
  q.memory = MEMORY_MMAP;
  if (xioctl(VIDIOC_QBUF, &q) < 0)
    fail("QBUF CAPTURE after a release");
}

static const struct wl_buffer_listener cap_listener = { cap_release };

/* The next access unit of the stream: from one delimiter (NAL type 9) to
 * the next.  False at the end. */
static bool next_au(const uint8_t *d, size_t n, size_t *at, size_t *len)
{
  size_t s = *at, i;

  if (s + 4 >= n)
    return false;
  for (i = s + 4; i + 4 < n; i++)
    if (d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1 && (d[i + 3] & 0x1F) == 9) {
      if (i > 0 && d[i - 1] == 0)
        i--;                              /* the 4-byte start code's leading zero */
      break;
    }
  if (i + 4 >= n)
    i = n;
  *len = i - s;
  *at = i;
  return true;
}

int main(int argc, char *argv[])
{
  bool     full = false;
  int      dst_w = 0, dst_h = 0, vp_w = 0, vp_h = 0;
  struct wp_viewport *vp = NULL;
  double   fps = 25.0;
  long     limit = -1, loops = 1;
  int      a = 1;
  FILE    *f;
  uint8_t *data;
  size_t   size, at = 0, aulen;
  fmt_t    fmt;
  req_t    req;
  uint32_t width = 0, height = 0, bpl = 0, pixfmt = 0, crop_h, crop_w;
  uint64_t t0, next_show = 0, shown_at_end = 0;
  bool     eof = false, cap_on = false;
  int      out_free = OUTS;

  for (; a < argc && argv[a][0] == '-'; a++) {
    if (strcmp(argv[a], "-f") == 0)
      full = true;
    else if (strcmp(argv[a], "-s") == 0 && a + 1 < argc &&
             sscanf(argv[a + 1], "%dx%d", &dst_w, &dst_h) == 2 && dst_w > 0 && dst_h > 0)
      a++;
    else if (strcmp(argv[a], "-r") == 0 && a + 1 < argc)
      fps = atof(argv[++a]);
    else if (strcmp(argv[a], "-n") == 0 && a + 1 < argc)
      limit = atol(argv[++a]);
    else if (strcmp(argv[a], "-l") == 0 && a + 1 < argc)
      loops = atol(argv[++a]);
  }
  if (a >= argc)
    fail("usage: wl-vdec [-f] [-s <w>x<h>] [-r <fps>] [-n <frames>] [-l <loops>] <stream.h264>");
  if ((f = fopen(argv[a], "rb")) == NULL)
    fail("cannot open the stream");
  fseek(f, 0, SEEK_END);
  size = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  if ((data = malloc(size)) == NULL || fread(data, 1, size, f) != size)
    fail("cannot read the stream");
  fclose(f);

  wl_start("wl-vdec", "Decoded frames by name");
  if (wl.dmabuf == NULL)
    fail("the server has no zwp_linux_dmabuf_v1 v3");
  if (full)
    xdg_toplevel_set_fullscreen(wl.toplevel, NULL);
  if ((dst_w > 0 || full) && wl.viewporter != NULL)
    vp = wp_viewporter_get_viewport(wl.viewporter, wl.surface);
  if (vp != NULL && dst_w > 0)
    wp_viewport_set_destination(vp, dst_w, dst_h);

  if ((vfd = open("/dev/video10", O_RDWR | O_NONBLOCK)) < 0)
    fail("cannot open /dev/video10");
  memset(&fmt, 0, sizeof fmt);
  fmt.type = TYPE_OUTPUT;
  fmt.fmt.pix.pixelformat = PIX_H264;
  fmt.fmt.pix.width = 1280;
  fmt.fmt.pix.height = 720;
  fmt.fmt.pix.sizeimage = 1536 * 1024;
  if (xioctl(VIDIOC_S_FMT, &fmt) < 0)
    fail("S_FMT OUTPUT");
  memset(&req, 0, sizeof req);
  req.count = OUTS;
  req.type = TYPE_OUTPUT;
  req.memory = MEMORY_MMAP;
  if (xioctl(VIDIOC_REQBUFS, &req) < 0 || req.count < 1)
    fail("REQBUFS OUTPUT");
  out_free = (int)req.count;
  for (unsigned i = 0; i < req.count; i++) {
    vbuf_t q;

    memset(&q, 0, sizeof q);
    q.index = i;
    q.type = TYPE_OUTPUT;
    q.memory = MEMORY_MMAP;
    if (xioctl(VIDIOC_QUERYBUF, &q) < 0)
      fail("QUERYBUF OUTPUT");
    out_len[i] = q.length;
    out_map[i] = mmap(NULL, q.length, PROT_READ | PROT_WRITE, MAP_SHARED, vfd, q.m.offset);
    if (out_map[i] == MAP_FAILED)
      fail("mmap OUTPUT");
  }
  {
    uint32_t type = TYPE_OUTPUT;

    if (xioctl(VIDIOC_STREAMON, &type) < 0)
      fail("STREAMON OUTPUT");
  }

  t0 = now_ns();
  for (;;) {
    vbuf_t q;

    /* OUTPUT buffers back, then the next access units into them. */
    for (;;) {
      memset(&q, 0, sizeof q);
      q.type = TYPE_OUTPUT;
      q.memory = MEMORY_MMAP;
      if (xioctl(VIDIOC_DQBUF, &q) < 0)
        break;
      out_busy[q.index] = false;
      out_free++;
    }
    while (!eof && out_free > 0) {
      unsigned i = 0;

      while (out_busy[i])
        i++;
      if (!next_au(data, size, &at, &aulen)) {
        if (--loops > 0) {
          at = 0;
          continue;
        }
        eof = true;
        break;
      }
      if (aulen > out_len[i])
        fail("an access unit larger than an OUTPUT buffer");
      memcpy(out_map[i], data + at - aulen, aulen);
      memset(&q, 0, sizeof q);
      q.index = i;
      q.type = TYPE_OUTPUT;
      q.memory = MEMORY_MMAP;
      q.bytesused = (uint32_t)aulen;
      if (xioctl(VIDIOC_QBUF, &q) < 0)
        fail("QBUF OUTPUT");
      out_busy[i] = true;
      out_free--;
    }

    /* CAPTURE once the stream's size is known: each buffer exported once
     * and made a dmabuf wl_buffer. */
    if (!cap_on) {
      memset(&req, 0, sizeof req);
      req.count = CAPS;
      req.type = TYPE_CAPTURE;
      req.memory = MEMORY_MMAP;
      if (xioctl(VIDIOC_REQBUFS, &req) == 0) {
        sel_t sel;

        ncap = req.count < CAPS ? req.count : CAPS;
        memset(&fmt, 0, sizeof fmt);
        fmt.type = TYPE_CAPTURE;
        if (xioctl(VIDIOC_G_FMT, &fmt) < 0)
          fail("G_FMT CAPTURE");
        width = fmt.fmt.pix.width;
        height = fmt.fmt.pix.height;
        bpl = fmt.fmt.pix.bytesperline;
        pixfmt = fmt.fmt.pix.pixelformat;
        crop_w = width;
        crop_h = height;
        memset(&sel, 0, sizeof sel);
        sel.type = TYPE_CAPTURE;
        sel.target = SEL_COMPOSE;
        if (xioctl(VIDIOC_G_SELECTION, &sel) == 0 && sel.r.width > 0 && sel.r.height > 0) {
          crop_w = sel.r.width;
          crop_h = sel.r.height;
        } else if (height == 1088) {
          crop_h = 1080;
        }
        crop_w &= ~1u;
        crop_h &= ~1u;
        printf("decoder: %ux%u (shown %ux%u), %u bytes a line, %.4s, %u buffers; colours: "
               "colorspace %u, ycbcr_enc %u, quantization %u\n", width, height, crop_w, crop_h,
               bpl, (const char *)&pixfmt, ncap, fmt.fmt.pix.colorspace, fmt.fmt.pix.ycbcr_enc,
               fmt.fmt.pix.quantization);

        if (pixfmt != PIX_YU12 && pixfmt != PIX_NV12)
          fail("a CAPTURE format that is neither YU12 nor NV12");
        for (unsigned i = 0; i < ncap; i++) {
          exp_t                              x;
          struct zwp_linux_buffer_params_v1 *p;
          uint32_t                           luma = bpl * height;

          memset(&x, 0, sizeof x);
          x.type = TYPE_CAPTURE;
          x.index = i;
          x.flags = O_CLOEXEC;
          if (xioctl(VIDIOC_EXPBUF, &x) < 0)
            fail("EXPBUF (VideoDecode without frames by name?)");
          p = zwp_linux_dmabuf_v1_create_params(wl.dmabuf);
          zwp_linux_buffer_params_v1_add(p, x.fd, 0, 0, bpl, 0, 0);
          if (pixfmt == PIX_NV12) {
            zwp_linux_buffer_params_v1_add(p, x.fd, 1, luma, bpl, 0, 0);
          } else {
            zwp_linux_buffer_params_v1_add(p, x.fd, 1, luma, bpl / 2, 0, 0);
            zwp_linux_buffer_params_v1_add(p, x.fd, 2, luma + bpl / 2 * (height / 2), bpl / 2,
                                           0, 0);
          }
          cap[i].wb = zwp_linux_buffer_params_v1_create_immed(
              p, (int32_t)crop_w, (int32_t)crop_h, pixfmt == PIX_NV12 ? DRM_NV12 : DRM_YUV420, 0);
          zwp_linux_buffer_params_v1_destroy(p);
          close(x.fd);                    /* the wl_buffer (the Wimp's reference) holds it */
          wl_buffer_add_listener(cap[i].wb, &cap_listener, (void *)(uintptr_t)i);
          memset(&q, 0, sizeof q);
          q.index = i;
          q.type = TYPE_CAPTURE;
          q.memory = MEMORY_MMAP;
          if (xioctl(VIDIOC_QBUF, &q) < 0)
            fail("QBUF CAPTURE");
        }
        {
          uint32_t type = TYPE_CAPTURE;

          if (xioctl(VIDIOC_STREAMON, &type) < 0)
            fail("STREAMON CAPTURE");
        }
        if (wl_display_roundtrip(wl.display) < 0)
          fail("the server refused the buffers (see its log)");
        cap_on = true;
        next_show = now_ns();
      }
    }

    /* Decoded frames, in order. */
    while (cap_on) {
      memset(&q, 0, sizeof q);
      q.type = TYPE_CAPTURE;
      q.memory = MEMORY_MMAP;
      if (xioctl(VIDIOC_DQBUF, &q) < 0)
        break;
      if (q.bytesused == 0) {             /* the drain's empty last buffer */
        cap_release((void *)(uintptr_t)q.index, NULL);
        released--;
        continue;
      }
      cap[q.index].ready = true;
      cap[q.index].seq = next_seq++;
      decoded++;
    }

    /* The oldest decoded frame, at its time. */
    if (cap_on && now_ns() >= next_show) {
      int      best = -1;

      for (unsigned i = 0; i < ncap; i++)
        if (cap[i].ready && (best < 0 || cap[i].seq < cap[best].seq))
          best = (int)i;
      if (best >= 0) {
        cap[best].ready = false;
        cap[best].with_server = true;
        /* Full screen: the frame scaled to the size the server gave. */
        if (vp != NULL && full && dst_w == 0 && wl.config_w > 0 && wl.config_h > 0 &&
            (wl.config_w != vp_w || wl.config_h != vp_h)) {
          vp_w = wl.config_w;
          vp_h = wl.config_h;
          wp_viewport_set_destination(vp, vp_w, vp_h);
          printf("full screen: shown at %dx%d\n", vp_w, vp_h);
        }
        wl_surface_attach(wl.surface, cap[best].wb, 0, 0);
        wl_surface_damage(wl.surface, 0, 0, INT32_MAX, INT32_MAX);
        wl_surface_commit(wl.surface);
        shown++;
        next_show += (uint64_t)(1e9 / fps);
        if (now_ns() > next_show + 200000000u)
          next_show = now_ns();           /* far behind: not a burst to catch up */
      }
    }
    if (eof && shown_at_end == 0 && cap_on) {
      bool any = false;

      for (unsigned i = 0; i < ncap; i++)
        any = any || cap[i].ready;
      if (!any && out_free == (int)OUTS && now_ns() > next_show + 500000000u)
        break;                            /* everything decoded has been shown */
    }
    if ((limit >= 0 && (long)shown >= limit) || wl.closed)
      break;
    if (wl_wait(4) < 0)
      fail("the connection ended");
  }
  {
    double secs = (double)(now_ns() - t0) / 1e9;

    printf("decoded %llu, shown %llu, released %llu, %.2f s, %.2f frames a second\n",
           (unsigned long long)decoded, (unsigned long long)shown,
           (unsigned long long)released, secs, secs > 0 ? (double)shown / secs : 0.0);
  }
  wl_display_disconnect(wl.display);
  return 0;
}
