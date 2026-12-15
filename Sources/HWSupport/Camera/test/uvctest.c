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

/* uvctest.c: c.uvcparse on the host.  A configuration descriptor built
 * here as the UVC 1.1 tables lay one out (a camera with MJPEG and YUY2, an
 * isochronous endpoint in three alternate settings), and payloads cut as
 * a camera's are: frames split across packets, FID toggles with and
 * without EOF, the error bit, bad headers, an overflow. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uvcparse.h"

static unsigned failures, checks;

#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static uint8_t  cd[1024];
static unsigned at;

static void put(const uint8_t *b, unsigned n) { memcpy(cd + at, b, n); at += n; }

static void frame_desc(uint8_t subtype, uint8_t index, unsigned w, unsigned h, uint32_t maxbuf)
{
  uint8_t f[34] = { 34, 0x24, subtype, index, 0, (uint8_t)w, (uint8_t)(w >> 8), (uint8_t)h,
                    (uint8_t)(h >> 8) };
  uint32_t i30 = 333333u, i15 = 666666u;
  memcpy(f + 17, &maxbuf, 4);
  memcpy(f + 21, &i30, 4);
  f[25] = 2;
  memcpy(f + 26, &i30, 4);
  memcpy(f + 30, &i15, 4);
  put(f, sizeof f);
}

static void build(void)
{
  static const uint8_t conf[9] = { 9, 2, 0, 0, 2, 1, 0, 0x80, 250 };
  static const uint8_t iad[8] = { 8, 11, 0, 2, 14, 3, 0, 0 };
  static const uint8_t vc[9] = { 9, 4, 0, 0, 1, 14, 1, 0, 0 };
  static const uint8_t hdr[13] = { 13, 0x24, 1, 0x10, 0x01, 0x4D, 0, 0, 0x6C, 0xDC, 0x02, 1, 1 };
  static const uint8_t it[18] = { 18, 0x24, 2, 1, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0x0E, 0, 0 };
  static const uint8_t pu[11] = { 11, 0x24, 5, 2, 1, 0, 0, 2, 0x7F, 0x17, 0 };
  static const uint8_t ot[9] = { 9, 0x24, 3, 3, 0x01, 0x01, 0, 2, 0 };
  static const uint8_t ep_int[7] = { 7, 5, 0x83, 3, 16, 0, 6 };
  static const uint8_t vs0[9] = { 9, 4, 1, 0, 0, 14, 2, 0, 0 };
  static const uint8_t ih[15] = { 15, 0x24, 1, 2, 0, 0, 0x81, 0, 3, 2, 0, 0, 0, 1, 0 };
  static const uint8_t mjf[11] = { 11, 0x24, 6, 1, 2, 1, 1, 0, 0, 0, 0 };
  uint8_t uf[27] = { 27, 0x24, 4, 2, 1, 'Y', 'U', 'Y', '2', 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0,
                     0x38, 0x9B, 0x71, 16, 1, 0, 0, 0, 0 };
  uint8_t vsa[9] = { 9, 4, 1, 1, 1, 14, 2, 0, 0 };
  uint8_t epi[7] = { 7, 5, 0x81, 5, 0x80, 0x00, 1 };

  at = 0;
  put(conf, 9);
  put(iad, 8);
  put(vc, 9);
  put(hdr, 13);
  put(it, 18);
  put(pu, 11);
  put(ot, 9);
  put(ep_int, 7);
  put(vs0, 9);
  put(ih, 15);
  put(mjf, 11);
  frame_desc(7, 1, 1280, 720, 1843200);
  frame_desc(7, 2, 640, 480, 614400);
  put(uf, 27);
  frame_desc(5, 1, 640, 480, 614400);
  /* Settings 1, 2 and 3: 128 bytes, 1024, and 3 x 1024 (high bandwidth). */
  put(vsa, 9);
  put(epi, 7);
  vsa[3] = 2;
  epi[4] = 0x00; epi[5] = 0x04;
  put(vsa, 9);
  put(epi, 7);
  vsa[3] = 3;
  epi[4] = 0x00; epi[5] = 0x14;
  put(vsa, 9);
  put(epi, 7);
  cd[2] = (uint8_t)at;
  cd[3] = (uint8_t)(at >> 8);
}

static uvc_desc_t d;

static void parse_tests(void)
{
  const uvc_mode_t *m;
  const uvc_alt_t  *a;
  uint8_t           probe[48];

  build();
  CHECK(uvc_parse(cd, at, 0, &d));
  CHECK(d.bcd_uvc == 0x0110);
  CHECK(d.vs_interface == 1);
  CHECK(d.ct_id == 1 && d.ct_controls == 0x0E);
  CHECK(d.pu_id == 2 && d.pu_controls == 0x177F);
  CHECK(d.vs_endpoint == 0x81);
  CHECK(d.modes == 3);
  CHECK(d.mode[0].fourcc == UVC_FOURCC_MJPG && d.mode[0].width == 1280 && d.mode[0].height == 720);
  CHECK(d.mode[0].format_index == 1 && d.mode[0].frame_index == 1);
  CHECK(d.mode[0].intervals == 2 && d.mode[0].interval[0] == 333333u && d.mode[0].interval[1] == 666666u);
  CHECK(d.mode[2].fourcc == UVC_FOURCC_YUYV && d.mode[2].format_index == 2 && d.mode[2].width == 640);
  CHECK(d.alts == 3 && d.alt[2].bandwidth == 3072u && d.alt[1].bandwidth == 1024u);
  CHECK(!d.bulk);
  m = uvc_pick(&d, UVC_FOURCC_YUYV, 0, 0);
  CHECK(m == &d.mode[2]);
  m = uvc_pick(&d, UVC_FOURCC_MJPG, 600, 400);
  CHECK(m == &d.mode[1]);
  m = uvc_pick(&d, 0, 0, 0);
  CHECK(m == &d.mode[0]);
  /* Any format, two of one size: the faster; the first if as fast. */
  m = uvc_pick(&d, 0, 640, 480);
  CHECK(m == &d.mode[1]);
  {
    uvc_desc_t slow = d;
    for (unsigned i = 0; i < slow.mode[1].intervals; i++)
      slow.mode[1].interval[i] = 2000000u;
    slow.mode[1].default_interval = 2000000u;
    m = uvc_pick(&slow, 0, 640, 480);
    CHECK(m == &slow.mode[2]);
    m = uvc_pick(&slow, UVC_FOURCC_MJPG, 640, 480);
    CHECK(m == &slow.mode[1]);
  }
  a = uvc_pick_alt(&d, 800);
  CHECK(a != NULL && a->alternate == 2);
  a = uvc_pick_alt(&d, 5000);
  CHECK(a != NULL && a->alternate == 3);
  CHECK(uvc_probe_length(0x0100) == 26 && uvc_probe_length(0x0110) == 34 && uvc_probe_length(0x0150) == 48);
  uvc_probe_fill(probe, 34, &d.mode[1], 0);
  CHECK(probe[0] == 1 && probe[2] == 1 && probe[3] == 2 && uvc_probe_interval(probe) == 333333u);
  CHECK(!uvc_parse(cd, 40, 0, &d));     /* cut short: no streaming interface */
}

/* --- payloads --- */

static uint8_t  slots[3][4096];
static unsigned next_slot, got_frames;
static uint32_t got_bytes[16];
static uint8_t  got_first[16];

static uint8_t *done(void *priv, uint8_t *frame, uint32_t bytes)
{
  (void)priv;
  if (got_frames < 16) {
    got_bytes[got_frames] = bytes;
    got_first[got_frames] = frame[0];
  }
  got_frames++;
  next_slot = (next_slot + 1) % 3;
  return slots[next_slot];
}

static void pkt(uvc_asm_t *a, unsigned info, const uint8_t *data, unsigned n, bool err)
{
  uint8_t p[1100];
  p[0] = 12;
  p[1] = (uint8_t)(0x80 | info);
  memset(p + 2, 0, 10);
  memcpy(p + 12, data, n);
  uvc_asm_packet(a, p, 12 + n, err);
}

static void asm_tests(void)
{
  uvc_asm_t a;
  uint8_t   data[1024];

  for (unsigned i = 0; i < sizeof data; i++)
    data[i] = (uint8_t)i;
  /* YUYV 32x16: 1024 bytes a frame, in packets of 300. */
  uvc_asm_init(&a, slots[0], sizeof slots[0], 1024, false, done, NULL);
  got_frames = 0;
  for (unsigned f = 0; f < 3; f++) {
    unsigned fid = f & 1;
    for (unsigned off = 0; off < 1024; off += 300) {
      unsigned n = 1024 - off < 300 ? 1024 - off : 300;
      pkt(&a, fid | (off + n == 1024 ? 2u : 0u), data + off, n, false);
    }
    pkt(&a, fid, data, 0, false);       /* a header-only packet after EOF */
  }
  CHECK(got_frames == 3 && got_bytes[0] == 1024 && a.dropped == 0);

  /* No EOF: the FID toggle ends the frame. */
  got_frames = 0;
  pkt(&a, 0, data, 512, false);
  pkt(&a, 0, data + 512, 512, false);
  pkt(&a, 1, data, 512, false);
  CHECK(got_frames == 1 && got_bytes[0] == 1024);
  pkt(&a, 1, data + 512, 512, false);
  pkt(&a, 0, data, 100, false);         /* the toggle again */
  CHECK(got_frames == 2);

  /* A short frame (a lost packet) is dropped. */
  got_frames = 0;
  {
    unsigned long dropped = a.dropped;
    pkt(&a, 0x2, data + 100, 200, false);   /* ends the frame begun above: 300 bytes, short */
    CHECK(got_frames == 0 && a.dropped == dropped + 1);
  }

  /* The error bit, and a bus error, spoil the frame. */
  pkt(&a, 1, data, 512, false);
  pkt(&a, 1 | 0x40 | 2, data + 512, 512, false);
  CHECK(got_frames == 0 && a.errors == 1);
  pkt(&a, 0, data, 512, true);
  pkt(&a, 2, data + 512, 512, false);
  CHECK(got_frames == 0 && a.errors == 2);
  pkt(&a, 1, data, 512, false);
  pkt(&a, 3, data + 512, 512, false);
  CHECK(got_frames == 1);

  /* A bad header length. */
  {
    uint8_t bad[4] = { 9, 0x80, 0, 0 };
    uvc_asm_packet(&a, bad, 4, false);
    CHECK(a.bad_headers == 1);
  }

  /* MJPEG: any size, must start FF D8; an overflow is dropped. */
  uvc_asm_init(&a, slots[0], 2048, 0, true, done, NULL);
  got_frames = 0;
  {
    uint8_t j[700];
    memset(j, 0x55, sizeof j);
    j[0] = 0xFF; j[1] = 0xD8;
    pkt(&a, 0, j, 700, false);
    pkt(&a, 2, j, 100, false);
    CHECK(got_frames == 1 && got_bytes[0] == 800 && got_first[0] == 0xFF);
    j[0] = 0;
    pkt(&a, 3, j, 700, false);          /* not a JPEG */
    CHECK(got_frames == 1);
    j[0] = 0xFF;
    pkt(&a, 0, j, 700, false);
    pkt(&a, 0, j, 700, false);
    pkt(&a, 0, j, 700, false);
    pkt(&a, 2, j, 700, false);          /* 2800 > 2048 */
    CHECK(got_frames == 1 && a.overflows >= 1 && a.dropped >= 1);
    pkt(&a, 1, j, 700, false);
    pkt(&a, 3, j, 10, false);
    CHECK(got_frames == 2 && got_bytes[1] == 710);
  }
  /* A packet lost on the bus (usbdi hands it on empty, with an error)
   * spoils the frame it falls in, and only that one. */
  {
    unsigned long dropped = a.dropped;
    uint8_t s[700];
    memset(s, 0x55, sizeof s);
    s[0] = 0xFF; s[1] = 0xD8;
    pkt(&a, 0, s, 700, false);
    uvc_asm_packet(&a, s, 0, true);
    pkt(&a, 2, s + 2, 100, false);
    CHECK(got_frames == 2 && a.lost == 1 && a.dropped == dropped + 1);
    uvc_asm_packet(&a, s, 0, true);     /* between frames: nothing to spoil */
    pkt(&a, 1, s, 700, false);
    pkt(&a, 3, s + 2, 100, false);
    CHECK(got_frames == 3 && a.lost == 2 && a.dropped == dropped + 1);
  }
  /* Empty microframes are nothing. */
  uvc_asm_packet(&a, data, 0, false);
  CHECK(a.bad_headers == 0);
}

int main(void)
{
  parse_tests();
  asm_tests();
  printf("uvctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
