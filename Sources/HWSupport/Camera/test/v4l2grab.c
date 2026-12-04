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

/* v4l2grab.c: /dev/video0 driven as a Linux program drives a camera
 * (V4L2's published capture interface: QUERYCAP, ENUM_FMT,
 * ENUM_FRAMESIZES, S_FMT, S_PARM, REQBUFS, mmap, QBUF, STREAMON, poll,
 * DQBUF), built on CLib like any port.  It takes frames for a while, says
 * how many came and how fast, and writes the last to a file.
 *
 *   v4l2grab [-f MJPG|YUYV] [-s WxH] [-n frames] [-o file] [-d device]
 *
 * The structures are written out here as videodev2.h lays them out on an
 * LP64 machine (the SDK has no Linux headers). */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define VIDIOC_QUERYCAP        0x80685600u
#define VIDIOC_ENUM_FMT        0xC0405602u
#define VIDIOC_S_FMT           0xC0D05605u
#define VIDIOC_REQBUFS         0xC0145608u
#define VIDIOC_QUERYBUF        0xC0585609u
#define VIDIOC_QBUF            0xC058560Fu
#define VIDIOC_DQBUF           0xC0585611u
#define VIDIOC_STREAMON        0x40045612u
#define VIDIOC_STREAMOFF       0x40045613u
#define VIDIOC_S_PARM          0xC0CC5616u
#define VIDIOC_ENUM_FRAMESIZES 0xC02C564Au
#define VIDIOC_QUERYCTRL       0xC0445624u

typedef struct { char driver[16], card[32], bus_info[32]; uint32_t version, capabilities, device_caps, reserved[3]; } cap_t;
typedef struct { uint32_t index, type, flags; char description[32]; uint32_t pixelformat, mbus_code, reserved[3]; } fmtdesc_t;
typedef struct { uint32_t width, height, pixelformat, field, bytesperline, sizeimage, colorspace, priv, flags, ycbcr, quant, xfer; } pix_t;
typedef struct { uint32_t type, pad; union { pix_t pix; uint8_t raw[200]; } fmt; } format_t;
typedef struct { uint32_t count, type, memory, capabilities; uint8_t flags, reserved[3]; } reqbufs_t;
typedef struct {
  uint32_t index, type, bytesused, flags, field, pad;
  int64_t  tv_sec, tv_usec;
  uint32_t timecode[4];
  uint32_t sequence, memory;
  union { uint32_t offset; uint64_t userptr; int32_t fd; } m;
  uint32_t length, reserved2, request_fd, pad2;
} buffer_t;
typedef struct { uint32_t index, pixel_format, type; uint32_t v[6]; uint32_t reserved[2]; } frmsize_t;
typedef struct { uint32_t type, capability, capturemode, num, den, extendedmode, readbuffers, reserved[4]; uint8_t pad[160]; } parm_t;
typedef struct { uint32_t id, type; char name[32]; int32_t minimum, maximum, step, def; uint32_t flags, reserved[2]; } queryctrl_t;

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + t.tv_nsec / 1e9;
}

static double cpu(void)
{
  struct timespec t;
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return (double)t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char *argv[])
{
  const char *dev = "/dev/video0", *out = NULL;
  uint32_t    want = 0x47504A4Du;        /* MJPG */
  unsigned    w = 640, h = 480, frames = 60, n;
  int         fd;
  cap_t       cap;
  format_t    f;
  reqbufs_t   rb;
  void       *map[8];
  uint32_t    len[8];
  double      t0, c0, first = 0;
  uint32_t    last_bytes = 0;
  int         last = -1;

  for (int i = 1; i + 1 < argc; i += 2) {
    if (strcmp(argv[i], "-f") == 0)
      memcpy(&want, argv[i + 1], 4);
    else if (strcmp(argv[i], "-s") == 0)
      sscanf(argv[i + 1], "%ux%u", &w, &h);
    else if (strcmp(argv[i], "-n") == 0)
      frames = (unsigned)atoi(argv[i + 1]);
    else if (strcmp(argv[i], "-o") == 0)
      out = argv[i + 1];
    else if (strcmp(argv[i], "-d") == 0)
      dev = argv[i + 1];
  }
  if ((fd = open(dev, O_RDWR)) < 0) {
    printf("open %s: %s\n", dev, strerror(errno));
    return 1;
  }
  memset(&cap, 0, sizeof cap);
  if (ioctl(fd, VIDIOC_QUERYCAP, &cap) < 0) {
    printf("QUERYCAP: %s\n", strerror(errno));
    return 1;
  }
  printf("%s: driver %s, card %s, bus %s, caps &%08X\n", dev, cap.driver, cap.card, cap.bus_info,
         cap.device_caps);
  for (uint32_t i = 0;; i++) {
    fmtdesc_t d;
    memset(&d, 0, sizeof d);
    d.index = i;
    d.type = 1;
    if (ioctl(fd, VIDIOC_ENUM_FMT, &d) < 0)
      break;
    printf("  format %u: %.4s %s:", i, (char *)&d.pixelformat, d.description);
    for (uint32_t k = 0;; k++) {
      frmsize_t s;
      memset(&s, 0, sizeof s);
      s.index = k;
      s.pixel_format = d.pixelformat;
      if (ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &s) < 0)
        break;
      printf(" %ux%u", s.v[0], s.v[1]);
    }
    printf("\n");
  }
  for (uint32_t id = 0x80000000u;;) {
    queryctrl_t q;
    memset(&q, 0, sizeof q);
    q.id = id;
    if (ioctl(fd, VIDIOC_QUERYCTRL, &q) < 0)
      break;
    printf("  control &%08X %s: %d to %d, default %d\n", q.id, q.name, q.minimum, q.maximum, q.def);
    id = q.id | 0x80000000u;
  }
  memset(&f, 0, sizeof f);
  f.type = 1;
  f.fmt.pix.width = w;
  f.fmt.pix.height = h;
  f.fmt.pix.pixelformat = want;
  if (ioctl(fd, VIDIOC_S_FMT, &f) < 0) {
    printf("S_FMT: %s\n", strerror(errno));
    return 1;
  }
  printf("format set: %.4s %ux%u, %u bytes an image\n", (char *)&f.fmt.pix.pixelformat,
         f.fmt.pix.width, f.fmt.pix.height, f.fmt.pix.sizeimage);
  {
    parm_t p;
    memset(&p, 0, sizeof p);
    p.type = 1;
    p.num = 1;
    p.den = 30;
    if (ioctl(fd, VIDIOC_S_PARM, &p) == 0)
      printf("frame interval %u/%u\n", p.num, p.den);
  }
  memset(&rb, 0, sizeof rb);
  rb.count = 4;
  rb.type = 1;
  rb.memory = 1;
  if (ioctl(fd, VIDIOC_REQBUFS, &rb) < 0) {
    printf("REQBUFS: %s\n", strerror(errno));
    return 1;
  }
  for (unsigned i = 0; i < rb.count && i < 8; i++) {
    buffer_t b;
    memset(&b, 0, sizeof b);
    b.index = i;
    b.type = 1;
    b.memory = 1;
    if (ioctl(fd, VIDIOC_QUERYBUF, &b) < 0) {
      printf("QUERYBUF: %s\n", strerror(errno));
      return 1;
    }
    len[i] = b.length;
    map[i] = mmap(NULL, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, b.m.offset);
    if (map[i] == MAP_FAILED) {
      printf("mmap: %s\n", strerror(errno));
      return 1;
    }
    if (ioctl(fd, VIDIOC_QBUF, &b) < 0) {
      printf("QBUF: %s\n", strerror(errno));
      return 1;
    }
  }
  {
    int type = 1;
    t0 = now();
    c0 = cpu();
    if (ioctl(fd, VIDIOC_STREAMON, &type) < 0) {
      printf("STREAMON: %s\n", strerror(errno));
      return 1;
    }
  }
  for (n = 0; n < frames; n++) {
    struct pollfd p = { fd, POLLIN, 0 };
    buffer_t      b;
    (void)poll(&p, 1, 3000);
    memset(&b, 0, sizeof b);
    b.type = 1;
    b.memory = 1;
    if (ioctl(fd, VIDIOC_DQBUF, &b) < 0) {
      printf("DQBUF: %s after %u frames\n", strerror(errno), n);
      break;
    }
    if (n == 0)
      first = now() - t0;
    last = (int)b.index;
    last_bytes = b.bytesused;
    if (n + 1 < frames && ioctl(fd, VIDIOC_QBUF, &b) < 0) {
      printf("QBUF: %s\n", strerror(errno));
      break;
    }
  }
  {
    double t = now() - t0, c = cpu() - c0;
    printf("%u frames in %.2f s (first after %.2f s): %.1f frames a second after the first; "
           "process CPU %.2f s (%.0f%% of one core)\n", n, t, first,
           n > 1 ? (n - 1) / (t - first) : 0.0, c, 100.0 * c / t);
  }
  if (out != NULL && last >= 0) {
    FILE *o = fopen(out, "wb");
    if (o != NULL) {
      fwrite(map[last], 1, last_bytes, o);
      fclose(o);
      printf("last frame, %u bytes, written to %s\n", last_bytes, out);
    }
  }
  {
    int type = 1;
    (void)ioctl(fd, VIDIOC_STREAMOFF, &type);
  }
  for (unsigned i = 0; i < rb.count && i < 8; i++)
    munmap(map[i], len[i]);
  close(fd);
  return 0;
}
