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

/* The Pi 5 display driver's host test (Doc.Plans.Pi5Display 10.1):
 * c.dispcalc's arithmetic against values worked by hand from Linux's
 * formulas and against the words RISC OS One read back from a running
 * CM5; then c.disp6's sequences against a register model seeded with the
 * firmware's 1080p60 boot state, for both HVS steppings. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disp6.h"

static int failures, checks;

#define CHECK(cond, ...)                                     \
  do {                                                       \
    checks++;                                                \
    if (!(cond)) {                                           \
      failures++;                                            \
      printf("FAIL %s:%d: ", __FILE__, __LINE__);            \
      printf(__VA_ARGS__);                                   \
      printf("\n");                                          \
    }                                                        \
  } while (0)
#define EQ(a, b) CHECK((uint64_t)(a) == (uint64_t)(b), "%s = &%llX, want &%llX", #a, \
                       (unsigned long long)(a), (unsigned long long)(b))

/* --- modes used ---------------------------------------------------------------- */

/* CTA-861 VIC 16, 4 and 97 (Linux drm_edid.c edid_cea_modes_1). */
static const disp_mode_t m1080 = { 148500, 1920, 2008, 2052, 2200, 1080, 1084, 1089, 1125,
                                   true, true, 0, 0 };
static const disp_mode_t m720 = { 74250, 1280, 1390, 1430, 1650, 720, 725, 730, 750,
                                  true, true, 0, 0 };
static const disp_mode_t m2160p60 = { 594000, 3840, 4016, 4104, 4400, 2160, 2168, 2178, 2250,
                                      true, true, 0, 0 };

/* --- c.dispcalc ------------------------------------------------------------------ */

static void test_pll(void)
{
  static const struct { uint32_t khz, div, rm; } t[] = {
    /* worked from vc6_phy_get_vco_freq and phy_get_rm_offset */
    { 25175, 39, 0x16BA38E3u }, { 74250, 13, 0x16580000u }, { 148500, 7, 0x18100000u },
    { 241500, 4, 0x165C71C7u }, { 297000, 3, 0x14A00000u }, { 594000, 2, 0x1B800000u } };
  uint32_t div, rm, lanes[4];

  for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
    CHECK(disp_pll(t[i].khz, &div, &rm), "pll %u", t[i].khz);
    EQ(div, t[i].div);
    EQ(rm, t[i].rm);
    EQ(disp_pll_khz(div, rm), t[i].khz);
  }
  /* The firmware's own divider is accepted when it is in the window. */
  CHECK(disp_pll_div(148500, 6, &rm), "div 6 at 148.5");
  CHECK(!disp_pll_div(148500, 9, &rm), "div 9 at 148.5 is above 12 GHz");
  CHECK(!disp_pll(0, &div, &rm), "0 kHz");
  /* RISC OS One's lane words, read back from the firmware's mode. */
  disp_phy_lanes(148500, lanes);
  EQ(lanes[0], 0x80828700u); EQ(lanes[3], 0x80828700u);
  disp_phy_lanes(297000, lanes);
  EQ(lanes[0], 0xC0870000u); EQ(lanes[3], 0xC0870800u);
  disp_phy_lanes(594000, lanes);
  EQ(lanes[1], 0x848F8700u); EQ(lanes[3], 0x849F8F00u);
  EQ(disp_hsm_min_hz(74250), 120000000u);
  EQ(disp_hsm_min_hz(594000), 599940000u);
  EQ(disp_bvb_min_hz(148500), 75000000u);
  EQ(disp_bvb_min_hz(148501), 150000000u);
  EQ(disp_bvb_min_hz(594000), 300000000u);
}

static void test_timing(void)
{
  disp_hdmi_timing_t ht;
  disp_pv_timing_t   pt;
  disp_mode_t        m = m1080, bad;
  disp_vidc_t        v = { 148500, 44, 148, 0, 1920, 0, 88, 5, 36, 0, 1080, 0, 4, 0 };

  CHECK(disp_hdmi_timing(&m, &ht), "1080p hdmi");
  EQ(ht.horza, 0x0058C780u);
  EQ(ht.horzb, 0x0094002Cu);
  EQ(ht.verta, 0x05040438u);
  EQ(ht.vertb0, 0x24u);
  EQ(ht.vertb1, 0x044C0024u);
  CHECK(disp_pv_timing(&m, &pt), "1080p pv");
  EQ(pt.horza, 0x0094002Cu);
  EQ(pt.horzb, 0x00580780u);
  EQ(pt.verta, 0x00240005u);
  EQ(pt.vertb, 0x00040438u);
  EQ(disp_mode_centihz(&m), 6000u);
  m = m720;
  CHECK(disp_hdmi_timing(&m, &ht) && disp_pv_timing(&m, &pt), "720p");
  EQ(ht.horza, 0x006EC500u); EQ(ht.horzb, 0x00DC0028u); EQ(ht.verta, 0x050502D0u);
  EQ(ht.vertb1, 0x03390014u);
  EQ(pt.horza, 0x00DC0028u); EQ(pt.horzb, 0x006E0500u); EQ(pt.verta, 0x00140005u);
  EQ(pt.vertb, 0x000502D0u);
  /* Negative syncs clear HORZA's polarity bits. */
  m.hsync_pos = m.vsync_pos = false;
  CHECK(disp_hdmi_timing(&m, &ht), "720p negative");
  EQ(ht.horza & 0xC000u, 0);

  /* From a VIDC list, and the CTA code found. */
  CHECK(disp_mode_from_vidc(&v, &m), "from vidc");
  EQ(m.hsync_start, 2008); EQ(m.hsync_end, 2052); EQ(m.htotal, 2200);
  EQ(m.vsync_start, 1084); EQ(m.vsync_end, 1089); EQ(m.vtotal, 1125);
  CHECK(m.hsync_pos && m.vsync_pos, "positive");
  EQ(disp_mode_cea(&m), 16);
  EQ(m.aspect, 2);
  m.khz = 148352;                         /* 59.94 Hz */
  EQ(disp_mode_cea(&m), 16);
  v.sync_pol = 3;
  CHECK(disp_mode_from_vidc(&v, &m) && !m.hsync_pos && !m.vsync_pos, "negative from vidc");
  EQ(disp_mode_cea(&m), 0);
  v.sync_pol = 8;
  CHECK(!disp_mode_from_vidc(&v, &m), "interlaced refused");
  m = m720;
  EQ(disp_mode_cea(&m), 4);

  /* Refusals. */
  EQ(disp_mode_check(&m1080, 0, false, 0), DISP_MODE_OK);
  EQ(disp_mode_check(&m2160p60, 340000, false, 0), DISP_MODE_SCDC);
  EQ(disp_mode_check(&m2160p60, 600000, true, 0), DISP_MODE_OK);
  EQ(disp_mode_check(&m2160p60, 600000, true, 60u << 20), DISP_MODE_MEMORY);
  EQ(disp_mode_check(&m2160p60, 600000, true, 66u << 20), DISP_MODE_OK);
  bad = m1080; bad.hdisplay = 1919; bad.hsync_start = 2007;
  EQ(disp_mode_check(&bad, 0, false, 0), DISP_MODE_ODD_WIDTH);
  bad = m1080; bad.vsync_start = 1080 + 128; bad.vsync_end = bad.vsync_start + 5;
  bad.vtotal = bad.vsync_end + 36;
  EQ(disp_mode_check(&bad, 0, false, 0), DISP_MODE_FIELDS);     /* VFP is seven bits */
  bad = m1080; bad.vsync_end = bad.vsync_start + 32; bad.vtotal = bad.vsync_end + 36;
  EQ(disp_mode_check(&bad, 0, false, 0), DISP_MODE_FIELDS);     /* VSP five */
  bad = m1080; bad.hdisplay = 4352;
  EQ(disp_mode_check(&bad, 0, false, 0), DISP_MODE_EMPTY);
  bad = m1080; bad.khz = 700000;
  EQ(disp_mode_check(&bad, 700000, true, 0), DISP_MODE_CLOCK);
}

static void test_colour(void)
{
  uint32_t c[6], avi[9];
  disp_mode_t m = m1080;

  disp_csc_words(false, c);
  EQ(c[0], 0x00002000u); EQ(c[1], 0); EQ(c[2], 0x20000000u); EQ(c[3], 0); EQ(c[4], 0);
  EQ(c[5], 0x00002000u);
  disp_csc_words(true, c);                /* RISC OS One's csc_limited */
  EQ(c[0], 0x00001B80u); EQ(c[1], 0x04000000u); EQ(c[2], 0x1B800000u);
  EQ(c[3], 0x04000000u); EQ(c[4], 0); EQ(c[5], 0x04001B80u);
  m.vic = 16; m.aspect = 2;
  CHECK(disp_mode_limited(&m), "VIC 16 limited");
  m.vic = 1;
  CHECK(!disp_mode_limited(&m), "VIC 1 full");
  m.vic = 16;
  disp_avi_words(&m, true, false, avi);
  EQ(avi[0], 0x000D0282u);
  EQ(avi[1], 0x00281225u);                /* checksum &25, RGB + AFD, 16:9, Q not said */
  EQ(avi[2], 0x10u);
  disp_avi_words(&m, true, true, avi);
  EQ(avi[1], 0x04281221u);                /* Q = limited */
}

/* Scaled and YCbCr entries (Pi5Display 12.2), worked by hand from the
 * fields and formulas of vc6_plane_mode_set, vc4_write_ppf, vc4_write_tpz
 * and __vc6_lbm_size [LX]. */
static void test_scaled(void)
{
  uint32_t       w[DISP_PLANE_WORDS_MOST], k[DISP_KERNEL_WORDS], lbm;
  disp_plane_t   p;
  disp_decoded_t d;

  /* NV12 640 by 360 shown 960 by 540 at 200, 150, BT.709 limited. */
  p = (disp_plane_t){ .addr = 0x10000000ull, .pitch = 640, .width = 960, .height = 540,
                      .x = 200, .y = 150, .format = DISP_FMT_YUV420_2,
                      .order = DISP_ORDER_XYCBCR, .src_w = 640, .src_h = 360,
                      .addr1 = 0x10040000ull, .pitch1 = 640, .upm = 0x00100000u,
                      .upm1 = 0x00200400u, .lbm = 512, .kernel = 0x4F0, .csc = 1 };
  EQ(disp_plane_words_lbm(DISP_HVS_D0, &p, 1920, 1080, w, &lbm), 23);
  EQ(w[0], 0x570C0009u);                  /* 23 words, D0 fixed alpha, PPF both, NV12 */
  EQ(w[1], 0x009600C8u);
  EQ(w[2], 0x2018FFF0u);                  /* CSC on, CFC 1 (BT.709 limited) */
  EQ(w[3], 0x021B03BFu);                  /* POS1: 960 by 540 */
  EQ(w[4], 0x0167027Fu);                  /* POS2: 640 by 360 */
  EQ(w[5], 0xC0C0C0C0u);
  EQ(w[6], 0x00100000u);
  EQ(w[7], 0x10000000u);
  EQ(w[8], 640u);
  EQ(w[9], 0x00200400u);
  EQ(w[10], 0x10040000u);
  EQ(w[12], 512u);                        /* LBM */
  EQ(w[13], 0x40555570u);                 /* chroma H-PPF: 0.333, phase -16 */
  EQ(w[14], 0x40555570u);                 /* chroma V-PPF */
  EQ(w[15], 0xC0C0C0C0u);
  EQ(w[16], 0x40AAAA60u);                 /* luma H-PPF: 0.667, phase -32 */
  EQ(w[17], 0x40AAAA60u);
  EQ(w[18], 0xC0C0C0C0u);
  EQ(w[19], 0x4F0u);
  EQ(w[22], 0x4F0u);
  EQ(lbm, 40u);                           /* chroma: 320 x 4 x 2 / 64 */
  CHECK(disp_plane_decode(w, 23, &d), "decode NV12");
  EQ(d.words, 23);
  EQ(d.width, 960);
  EQ(d.height, 540);
  EQ(d.src_width, 640);
  EQ(d.src_height, 360);
  EQ(d.planes, 2);
  EQ(d.addr[1], 0x10040000ull);
  EQ(d.x, 200);
  /* C0 puts the conversion elsewhere. */
  EQ(disp_plane_words_lbm(DISP_HVS_C0, &p, 1920, 1080, w, &lbm), 23);
  EQ(w[2] & 0x02FF0000u, 0x02010000u);

  /* RGB 1920 by 1080 down to 640 by 360: TPZ both ways, no kernel. */
  p = (disp_plane_t){ .addr = 0x20000000ull, .pitch = 7680, .width = 640, .height = 360,
                      .format = DISP_FMT_RGBA8888, .order = DISP_ORDER_ARGB, .src_w = 1920,
                      .src_h = 1080, .lbm = 7 };
  EQ(disp_plane_words_lbm(DISP_HVS_C0, &p, 1920, 1080, w, &lbm), 15);
  EQ(w[0], 0x4F004367u);
  EQ(w[2], 0x4000FFF0u);
  EQ(w[9], 7u);
  EQ(w[10], 0x03000000u);                 /* scale 3.0 */
  EQ(w[11], 0x5555u);
  EQ(w[14], 0xC0C0C0C0u);
  EQ(lbm, 40u);                           /* 640 x 2 x 4 / 128 */

  /* Scaled 2x and half off the left: the source cut in proportion. */
  p = (disp_plane_t){ .addr = 0x30000000ull, .pitch = 400, .width = 200, .height = 200,
                      .x = -50, .format = DISP_FMT_RGBA8888, .order = DISP_ORDER_ARGB,
                      .src_w = 100, .src_h = 100 };
  CHECK(disp_plane_words_lbm(DISP_HVS_D0, &p, 1920, 1080, w, &lbm) > 8, "clipped scaled");
  EQ(w[1], 0);
  EQ(w[3], 0x00C70095u);                  /* 150 by 200 shown */
  EQ(w[4], 0x0063004Au);                  /* from 75 by 100 */
  EQ(w[7], 0x30000064u);                  /* 25 pixels in */
  /* Wholly off: nothing. */
  p.x = 1920;
  EQ(disp_plane_words_lbm(DISP_HVS_D0, &p, 1920, 1080, w, &lbm), 0);

  disp_ppf_kernel(k);
  EQ(k[0], 0x07EBFC00u);
  EQ(k[5], 0x0001C6E3u);
  EQ(k[6], k[4]);
  EQ(k[10], k[0]);

  {
    uint32_t from, to;

    CHECK(disp_upm_pool(262144u, &from, &to), "UPM pool");
    EQ(from, 66048u);
    EQ(to, 128000u);
    CHECK(!disp_upm_pool(65536u, &from, &to), "no pool in a small arena");
  }
}

static void test_planes(void)
{
  disp_plane_t p = { .addr = 0x123456000ull, .pitch = 7680, .width = 1920, .height = 1080,
                     .format = DISP_FMT_RGBA8888, .order = DISP_ORDER_ARGB };
  uint32_t     w[DISP_PLANE_WORDS], arena = disp_upm_arena(0x400);
  uint32_t     ctl0, ctl2;

  EQ(arena, 262144u);
  EQ(disp_upm_arena(0), 262144u);
  EQ(disp_upm_arena(0x80000), 0x80000u);
  EQ(disp_upm_slice(16384), 33024u);
  EQ(disp_upm_slice(7680), 15616u);
  /* RISC OS One's desktop slice: the third from the top, handle 30. */
  EQ(disp_upm_desktop(arena, 0), 0x027D7400u);
  EQ(disp_upm_pointer(arena, 0) & 0x7C00u, 28u << 10);
  CHECK(disp_upm_pointer(arena, 0) >> 16 < disp_upm_desktop(arena, 1) >> 16, "pointer below");
  EQ(disp_upm_ptr0(arena, 0, 1), 0);
  EQ(disp_upm_ptr0(arena, 4096, 33), 0);
  p.upm = disp_upm_desktop(arena, 0);
  EQ(disp_plane_words(DISP_HVS_D0, &p, 1920, 1080, w), 8);
  EQ(w[0], 0x480CC007u);                  /* VALID, 8 words, D0 fixed alpha, UNITY, ARGB, 7 */
  EQ(w[1], 0);
  EQ(w[2], 0x2000FFF0u);                  /* premultiplied, opaque */
  EQ(w[3], 0x0437077Fu);
  EQ(w[4], 0xC0C0C0C0u);
  EQ(w[5], 0x027D7401u);
  EQ(w[6], 0x23456000u);
  EQ(w[7], 7680u);
  EQ(disp_plane_words(DISP_HVS_C0, &p, 1920, 1080, w), 8);
  EQ(w[0], 0x4800C007u);
  EQ(w[2], 0x4000FFF0u);                  /* C0 fixed alpha */
  EQ(disp_plane_words(0x52, &p, 1920, 1080, w), 0);
  /* The pointer, half off the top left: the start moves, the size shrinks. */
  p = (disp_plane_t){ .addr = 0x40000000ull, .pitch = 128, .width = 32, .height = 32,
                      .x = -8, .y = -4, .format = DISP_FMT_RGBA8888, .order = DISP_ORDER_ARGB,
                      .per_pixel_alpha = true };
  EQ(disp_plane_words(DISP_HVS_D0, &p, 1920, 1080, w), 8);
  EQ(w[0] & (3u << 18), 0);               /* per-pixel alpha */
  EQ(w[2], 0x0000FFF0u);                  /* pipeline alpha, not premultiplied */
  EQ(w[1], 0);
  EQ(w[3], (27u << 16) | 23u);
  EQ(w[6], 0x40000000u + 4u * 128u + 8u * 4u);
  /* Off the bottom right, and wholly off. */
  p.x = 1910; p.y = 1070;
  EQ(disp_plane_words(DISP_HVS_D0, &p, 1920, 1080, w), 8);
  EQ(w[3], (9u << 16) | 9u);
  p.x = 1920;
  EQ(disp_plane_words(DISP_HVS_D0, &p, 1920, 1080, w), 0);
  /* Opaque the firmware's entry [RONE bcm2712_gate_opaque]. */
  ctl0 = 0x480CC007u & ~(3u << 18);
  ctl2 = 0x0000FFF0u;
  CHECK(disp_plane_opaque(DISP_HVS_D0, &ctl0, &ctl2), "opaque D0");
  EQ(ctl0, 0x480CC007u); EQ(ctl2, 0x2000FFF0u);
  /* Channel registers by stepping. */
  EQ(disp_hvs_ch(false, 0, DISP_CH_LPTRS), 0x110u);
  EQ(disp_hvs_ch(false, 1, DISP_CH_DL), 0x15Cu);
  EQ(disp_hvs_ch(true, 0, DISP_CH_LPTRS), 0x3Cu);
  EQ(disp_hvs_ch(true, 1, DISP_CH_STATUS), 0x64u);
}

/* A monitor's EDID: a base block and a CTA extension with an HF-VSDB
 * (600 MHz, SCDC) and a video capability block (QS). */
static uint8_t edid[256];

static void make_edid(void)
{
  static const uint8_t head[8] = { 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0 };
  static const uint8_t dbs[] = { 0x67, 0xD8, 0x5D, 0xC4, 0x01, 0x78, 0x80, 0x00,
                                 0xE2, 0x00, 0x40 };
  uint8_t sum = 0;

  memset(edid, 0, sizeof edid);
  memcpy(edid, head, 8);
  edid[126] = 1;
  for (unsigned i = 0; i < 127; i++)
    sum += edid[i];
  edid[127] = (uint8_t)(0x100u - sum);
  edid[128] = 0x02;
  edid[129] = 0x03;
  edid[130] = (uint8_t)(4 + sizeof dbs);
  memcpy(edid + 132, dbs, sizeof dbs);
}

static void test_edid_parse(void)
{
  uint32_t max;
  bool     scdc, qs;

  make_edid();
  CHECK(disp_edid_hdmi(edid, 256, &max, &scdc, &qs), "HF-VSDB found");
  EQ(max, 600000u);
  CHECK(scdc && qs, "SCDC and QS");
  CHECK(!disp_edid_hdmi(edid, 128, &max, &scdc, &qs), "base block alone");
  EQ(max, 0);
}

/* The preferred mode's size from block 0's first detailed timing, and
 * which timed modes may then be set (a desktop scale's larger or slower
 * made-up timings never; tdrag2, 14/12/2026). */
static void test_preferred(void)
{
  uint8_t  e[128] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00 };
  uint32_t w, h;

  CHECK(!disp_edid_preferred(e, 128, &w, &h), "no detailed timing");
  /* 1920x1080 at 148.5 MHz: clock 14850 (&3A02), H active &780, V &438. */
  e[54] = 0x02; e[55] = 0x3A; e[56] = 0x80; e[58] = 0x70; e[59] = 0x38; e[61] = 0x40;
  CHECK(disp_edid_preferred(e, 128, &w, &h), "a detailed timing");
  EQ(w, 1920u); EQ(h, 1080u);
  CHECK(!disp_edid_preferred(e, 64, &w, &h), "too short");
  CHECK(disp_timed_mode_allowed(1920, 1080, 6000, 1920, 1080), "the preferred mode");
  CHECK(disp_timed_mode_allowed(1280, 720, 6000, 1920, 1080), "smaller at 60 Hz");
  CHECK(!disp_timed_mode_allowed(3072, 1728, 2625, 1920, 1080), "125%% made-up mode");
  CHECK(!disp_timed_mode_allowed(2560, 1440, 3635, 1920, 1080), "150%% made-up mode");
  CHECK(!disp_timed_mode_allowed(2560, 1440, 6000, 1920, 1080), "larger at 60 Hz");
  CHECK(!disp_timed_mode_allowed(1280, 720, 3000, 1920, 1080), "smaller and slow");
  CHECK(disp_timed_mode_allowed(3840, 2160, 3000, 3840, 2160), "a 4K TV's own 30 Hz");
  CHECK(disp_timed_mode_allowed(3072, 1728, 2625, 0, 0), "nothing known: as before");
}

/* --- the register model ----------------------------------------------------------- */

#define REGS 8192u
typedef struct { uint64_t pa; uint32_t v; } reg_t;
typedef struct { uint64_t pa; uint32_t v; } wlog_t;

static struct {
  reg_t    r[REGS];
  unsigned n;
  wlog_t   log[20000];
  unsigned logn;
  uint64_t now_us;
  bool     c0;
  bool     stall_720;         /* frames stop when the PV is at 720p */
  bool     never_latch;
  bool     ddc_absent;        /* nothing answers on the DDC (no monitor) */
  /* the DDC slave */
  uint8_t  ddc_addr, ddc_ptr, segment;
  uint32_t clocks[2][4];
  unsigned nclocks;
} M;

static const disp_port_t *P0 = &disp_ports[0];

static reg_t *slot_of(uint64_t pa, bool make)
{
  for (unsigned i = 0; i < M.n; i++)
    if (M.r[i].pa == pa)
      return &M.r[i];
  if (!make || M.n == REGS)
    return NULL;
  M.r[M.n].pa = pa;
  M.r[M.n].v = 0;
  return &M.r[M.n++];
}

static uint32_t peek(uint64_t pa)
{
  reg_t *r = slot_of(pa, false);

  return r != NULL ? r->v : 0;
}

static void poke(uint64_t pa, uint32_t v)
{
  slot_of(pa, true)->v = v;
}

static uint64_t chreg(unsigned c, disp_ch_reg_t r)
{
  return DISP_HVS + disp_hvs_ch(M.c0, c, r);
}

static bool frames_move(void)
{
  if ((peek(P0->pv + 0) & 1u) == 0 || (peek(P0->pv + 4) & 1u) == 0)
    return false;
  if (M.stall_720 && (peek(P0->pv + 0x10) & 0xFFFFu) == 1280u)
    return false;
  return (peek(chreg(0, DISP_CH_CTRL0)) & (1u << 31)) != 0;
}

static uint32_t m_frames;

static uint32_t m_rd(void *ctx, uint64_t pa)
{
  (void)ctx;
  if (pa == P0->hd + P0->frame_count)
    return m_frames;
  if (pa == chreg(0, DISP_CH_STATUS)) {
    uint32_t mode = (peek(chreg(0, DISP_CH_CTRL0)) & (1u << 31)) != 0 ? 2u : 0u;

    return (m_frames & 63u) << 16 | mode << 13;
  }
  if (pa == chreg(0, DISP_CH_DL))
    return M.never_latch ? 0x7FFu : peek(chreg(0, DISP_CH_LPTRS));
  if (pa == P0->core + 0x7C)
    return peek(pa) | (1u << 14);                  /* RECENTER_DONE */
  if (pa == P0->ddc + 0x2C)
    return M.ddc_absent ? 0x06u : 0x02u;           /* done; acknowledged, or not */
  return peek(pa);
}

static void ddc_go(uint64_t b)
{
  uint32_t addr = peek(b + 0x00), cnt = peek(b + 0x24);
  uint8_t  slave = (uint8_t)(addr >> 1);

  if ((addr & 1u) == 0) {
    uint8_t first = (uint8_t)peek(b + 0x04);

    if (slave == 0x30)
      M.segment = first;
    else if (slave == 0x50)
      M.ddc_ptr = first;
    return;
  }
  for (uint32_t i = 0; i < cnt; i += 4) {
    uint32_t w = 0;

    for (uint32_t k = 0; k < 4 && i + k < cnt; k++)
      w |= (uint32_t)edid[(M.segment * 256u + (uint8_t)(M.ddc_ptr + i + k)) % 256u] << (8 * k);
    poke(b + 0x30 + i, w);
  }
  M.ddc_ptr = (uint8_t)(M.ddc_ptr + cnt);
}

static void m_wr(void *ctx, uint64_t pa, uint32_t v)
{
  (void)ctx;
  if (M.logn < sizeof M.log / sizeof M.log[0])
    M.log[M.logn++] = (wlog_t){ pa, v };
  if (pa == P0->pv + 0x28) {                       /* PV_INTSTAT: write 1 to clear */
    poke(pa, peek(pa) & ~v);
    return;
  }
  poke(pa, v);
  if (pa == P0->ddc + 0x2C && (v & 1u) != 0)
    ddc_go(P0->ddc);
}

static void m_delay(void *ctx, uint32_t us)
{
  uint64_t before = M.now_us / 16667u;

  (void)ctx;
  M.now_us += us;
  if (frames_move())
    m_frames += (uint32_t)(M.now_us / 16667u - before);
}

static bool m_clock(void *ctx, uint32_t id, uint32_t hz)
{
  (void)ctx;
  if (M.nclocks < 2) {
    M.clocks[M.nclocks][0] = id;
    M.clocks[M.nclocks][1] = hz;
  }
  M.nclocks++;
  return true;
}

static const disp_io_t io = { m_rd, m_wr, m_delay, m_clock, NULL, NULL };

static const uint32_t pv_boot[7] = {
  0x0000C001u | (32u << 15),      /* EN, CLR_AT_START, TRIGGER_UNDERFLOW, a FIFO level */
  0x00000003u,                    /* VIDEN, CONTINUOUS: two pixels a clock */
  0,
  74u << 16 | 22u, 44u << 16 | 960u, 36u << 16 | 5u, 4u << 16 | 1080u };

/* The firmware's 1080p60 on HDMI 0, as the CM5 showed it [RONE capture]. */
static void seed(bool c0)
{
  memset(&M, 0, sizeof M);
  m_frames = 100;
  M.c0 = c0;
  poke(DISP_HVS + 0x00, c0 ? 0x53u : 0x54u);
  poke(DISP_HVS + 0xFC, DISP_HVS_ID_MAGIC);
  poke(DISP_HVS + 0x0C, 0x400u);
  for (unsigned i = 0; i < 7; i++)
    poke(P0->pv + 4u * i, pv_boot[i]);
  poke(P0->core + 0xEC, 0x0058C780u);
  poke(P0->core + 0xF0, 0x0094002Cu);
  poke(P0->core + 0xF4, 0x05040438u);
  poke(P0->core + 0xF8, 0x24u);
  poke(P0->core + 0x100, 0x05040438u);
  poke(P0->core + 0x104, 0x044C0024u);
  poke(P0->core + 0x1C8, 1u);
  poke(P0->hd + P0->vid_ctl, 0x80000000u);
  poke(chreg(0, DISP_CH_CTRL0), 0x80000000u | 1919u << 16 | 1079u);
  poke(chreg(0, DISP_CH_LPTRS), 0x10u);
  {
    uint32_t plane[8] = { 0x480CC007u, 0, 0x2000FFF0u, 1079u << 16 | 1919u, 0xC0C0C0C0u,
                          0x00007400u, 0x3E000000u, 7680u };

    for (unsigned i = 0; i < 8; i++)
      poke(DISP_HVS + 0x4000 + 4u * (0x10u + i), plane[i]);
    poke(DISP_HVS + 0x4000 + 4u * 0x18u, DISP_CTL0_END);
  }
  for (uint32_t w = DISP_LIST_FROM; w < DISP_LIST_TO; w++)
    poke(DISP_HVS + 0x4000 + 4u * w, DISP_LIST_FREE);
  for (unsigned i = 0; i < 4; i++)
    poke(P0->phy + 0x08 + 4u * i, 0x80828700u);
  for (unsigned i = 0; i < 9; i++)
    poke(P0->phy + 0x60 + 4u * i, disp_phy_misc[i]);
  poke(P0->phy + 0x2C, 1u << 10 | 7u);
  poke(P0->rm + 0x18, 0x80000000u | 0x18100000u);
  poke(P0->csc + 0, 7);
  poke(P0->dvp + 0xF4, 0x00354021u);
  poke(P0->core + 0xC4, 1u << 2);
}

static unsigned find_write(unsigned from, uint64_t pa, uint32_t v, bool any_v)
{
  for (unsigned i = from; i < M.logn; i++)
    if (M.log[i].pa == pa && (any_v || M.log[i].v == v))
      return i;
  return ~0u;
}

static uint32_t list_at(uint32_t word)
{
  return peek(DISP_HVS + 0x4000 + 4u * word);
}

static void test_sequences(bool c0)
{
  disp_head_t *h = calloc(1, sizeof *h);
  disp_mode_t  m = m720;
  uint32_t     lp, at;
  unsigned     a, b;

  printf("  sequences, HVS %s\n", c0 ? "C0" : "D0");
  seed(c0);
  CHECK(disp_capture(h, P0, &io), "capture: %s (facts &%X)", h->why, h->facts);
  EQ(h->facts & DISP_F_NEED, DISP_F_NEED);
  CHECK((h->facts & DISP_F_OWN) == 0, "not ours");
  EQ(h->boot.khz, 148500u);
  EQ(h->boot.width, 1920u); EQ(h->boot.height, 1080u);
  EQ(h->boot.htotal, 2200u); EQ(h->boot.vtotal, 1125u);
  EQ(h->boot.fb, 0x3E000000u); EQ(h->boot.fb_pitch, 7680u);
  EQ(M.logn, 0);                                     /* capture writes nothing */

  /* Take: our list from &500, the desktop opaque in our UPM slice, END. */
  CHECK(disp_take(h, &io), "take: %s", h->why);
  lp = peek(chreg(0, DISP_CH_LPTRS));
  CHECK(lp >= DISP_LIST_FROM && lp < DISP_LIST_TO, "list at &%X", lp);
  EQ(list_at(lp + 0), c0 ? 0x4800C007u : 0x480CC007u);
  EQ(list_at(lp + 2), c0 ? 0x4000FFF0u : 0x2000FFF0u);
  EQ(list_at(lp + 3), 1079u << 16 | 1919u);
  EQ(list_at(lp + 5), 0x027D7400u);
  EQ(list_at(lp + 6), 0x3E000000u);
  EQ(list_at(lp + 8), DISP_CTL0_END);
  /* Every word a head claimed reads taken, so a second head's claim
   * cannot land inside it (HDMI 1 on the board, 13/12/2026). */
  {
    unsigned free_in = 0;

    for (uint32_t w = h->slot[0]; w < h->slot[DISP_SLOTS - 1] + h->slot_words; w++)
      if (list_at(w) == DISP_LIST_FREE)
        free_in++;
    EQ(free_in, 0u);
  }
  CHECK(find_write(0, P0->pv + 0, 0, true) == ~0u, "take does not touch the pixel valve");
  CHECK(find_write(0, P0->phy + 0x2C, 0, true) == ~0u, "nor the PHY");

  /* The pointer: a second plane, clipped at the top left. */
  CHECK(disp_pointer_shape(h, &io, 0x40000000ull, 32, 32, 2, 3), "shape");
  CHECK(disp_pointer_at(h, &io, 0, 0, true), "at");
  lp = peek(chreg(0, DISP_CH_LPTRS));
  EQ(list_at(lp + 8) & (1u << 30), 1u << 30);
  EQ(list_at(lp + 9), 0);
  EQ(list_at(lp + 11), (28u << 16) | 29u);
  EQ(list_at(lp + 14), 0x40000000u + 3u * 128u + 2u * 4u);
  EQ(list_at(lp + 16), DISP_CTL0_END);
  /* Moves one after another: written into the list in force, in place
   * (POS0, POS2, PTR0, PTR1 only), never a list swapped for each (the
   * display jumped on the 13/12/2026 trial). */
  for (int i = 0; i < 10; i++) {
    uint32_t shown = peek(chreg(0, DISP_CH_LPTRS)), before = h->in_place;

    m_delay(NULL, 16667);
    CHECK(disp_pointer_at(h, &io, 100 + i, 100, true), "move %d", i);
    CHECK(peek(chreg(0, DISP_CH_LPTRS)) == shown, "move %d kept the list", i);
    EQ(h->in_place, before + 1u);
    EQ(list_at(shown + 9), (uint32_t)(97 << 16 | (98 + i)));   /* hot spot 2, 3 */
    EQ(list_at(shown + 11), (31u << 16) | 31u);
    EQ(list_at(shown + 14), 0x40000000u);
  }
  /* A new shape of another width is not a move: a new list. */
  {
    uint32_t shown = peek(chreg(0, DISP_CH_LPTRS));

    m_delay(NULL, 16667);
    CHECK(disp_pointer_shape(h, &io, 0x40001000ull, 16, 32, 2, 3), "narrower shape");
    CHECK(peek(chreg(0, DISP_CH_LPTRS)) != shown, "narrower shape: another list");
    m_delay(NULL, 16667);
    CHECK(disp_pointer_shape(h, &io, 0x40000000ull, 32, 32, 2, 3), "shape back");
    m_delay(NULL, 16667);
  }

  /* A flip: the next list has the new bank. */
  CHECK(disp_flip(h, &io, 0x3E000000ull + 7680u * 1080u), "flip");
  lp = peek(chreg(0, DISP_CH_LPTRS));
  EQ(list_at(lp + 6), 0x3E000000u + 7680u * 1080u);

  /* Planes between (Pi5Display 12.2): a window under the video, the
   * video scaled NV12, then the pointer; the kernel in list RAM. */
  {
    disp_plane_t   pl[DISP_EXTRA_MAX];
    uint32_t       w[DISP_SLOT_WORDS_BIG], gen = 0, gen2 = 0, live, where;
    unsigned       n, i, ents;
    disp_decoded_t d;

    EQ(h->slot_words, DISP_SLOT_WORDS_BIG);
    CHECK(h->kernel != 0, "kernel placed");
    EQ(list_at(h->kernel), 0x07EBFC00u);
    pl[0] = (disp_plane_t){ .addr = 0x31000000ull, .pitch = 3200, .width = 800, .height = 600,
                            .x = 100, .y = 80, .format = DISP_FMT_RGBA8888,
                            .order = DISP_ORDER_ABGR };
    pl[1] = (disp_plane_t){ .addr = 0x32000000ull, .pitch = 640, .width = 960, .height = 540,
                            .x = 200, .y = 150, .format = DISP_FMT_YUV420_2,
                            .src_w = 640, .src_h = 360, .addr1 = 0x32040000ull,
                            .pitch1 = 640, .csc = 1 };
    CHECK(disp_planes_set(h, &io, pl, 2, 0, &gen), "planes: %s", h->why);
    EQ(gen, 1u);
    EQ(h->handles_used, 3u);
    EQ(h->lbm_used, 40u);
    lp = peek(chreg(0, DISP_CH_LPTRS));
    EQ(list_at(lp + 6), 0x3E000000u + 7680u * 1080u);          /* the desktop first */
    EQ(list_at(lp + 8) & 0x3F00601Fu, 0x08006007u);              /* the window: 8, ABGR */
    EQ(list_at(lp + 9), 80u << 16 | 100u);
    EQ(list_at(lp + 13) >> 10 & 0x1Fu, DISP_UPM_POOL_FIRST - 1u);
    EQ(list_at(lp + 13) >> 16 & 0x1FFFu, 66048u / 256u);
    EQ(list_at(lp + 16) & 0x3F00001Fu, 0x17000009u);             /* the video: 23, NV12 */
    EQ(list_at(lp + 16 + 19), h->kernel);                        /* its kernel words */
    EQ(list_at(lp + 39) & 0x1Fu, DISP_FMT_RGBA8888);             /* the pointer last */
    EQ(list_at(lp + 47), DISP_CTL0_END);
    /* Read back entry by entry as the HVS has it, once it takes it. */
    m_delay(NULL, 40000);
    live = disp_live_gen(h, &io);
    EQ(live, gen);
    n = disp_list_read(h, &io, w, DISP_SLOT_WORDS_BIG, &where);
    EQ(n, 48u);
    EQ(where, lp);
    for (i = 0, ents = 0; i < n && (w[i] & DISP_CTL0_END) == 0; i += d.words, ents++)
      CHECK(disp_plane_decode(w + i, n - i, &d), "decode entry %u", ents);
    EQ(ents, 4u);
    /* Too many for the handles: refused, nothing changed. */
    for (i = 0; i < 23u; i++)
      pl[i] = (disp_plane_t){ .addr = 0x33000000ull, .pitch = 256, .width = 64, .height = 64,
                              .x = (int32_t)i * 70, .format = DISP_FMT_RGBA8888,
                              .order = DISP_ORDER_ABGR };
    CHECK(!disp_planes_set(h, &io, pl, 23, 0, &gen2), "23 planes refused");
    EQ(h->extras, 2u);
    CHECK(disp_planes_set(h, &io, pl, 22, 0, &gen2), "22 planes: %s", h->why);
    /* An overlay under the desktop comes before it. */
    CHECK(disp_planes_set(h, &io, pl, 1, 1, &gen2), "under: %s", h->why);
    lp = peek(chreg(0, DISP_CH_LPTRS));
    EQ(list_at(lp + 6), 0x33000000u);
    EQ(list_at(lp + 14), 0x3E000000u + 7680u * 1080u);
    /* None: back to the desktop and the pointer. */
    CHECK(disp_planes_set(h, &io, NULL, 0, 0, &gen2), "none");
    lp = peek(chreg(0, DISP_CH_LPTRS));
    EQ(list_at(lp + 16), DISP_CTL0_END);
  }

  /* Blank: END alone. */
  CHECK(disp_blank(h, &io, true), "blank");
  EQ(list_at(peek(chreg(0, DISP_CH_LPTRS))), DISP_CTL0_END);
  CHECK(disp_blank(h, &io, false), "unblank");

  /* The vertical blank interrupt, and a change it makes. */
  disp_vblank_enable(h, &io, true);
  EQ(peek(P0->pv + 0x24) & 0x80u, 0x80u);
  CHECK(!disp_vblank(h, &io), "no vblank pending");
  poke(P0->pv + 0x28, 0x80u);
  CHECK(disp_vblank(h, &io), "vblank");
  EQ(peek(P0->pv + 0x28), 0);
  /* While it is served a change that needs a new list waits for it: one
   * list a frame, given in the blanking. */
  {
    uint32_t shown, lists;

    m_delay(NULL, 40000);
    (void)disp_vblank(h, &io);
    shown = peek(chreg(0, DISP_CH_LPTRS));
    lists = h->lists;
    CHECK(disp_blank(h, &io, true), "blank at the vblank");
    CHECK(h->dirty && h->lists == lists, "blank waits for the vblank");
    poke(P0->pv + 0x28, 0x80u);
    CHECK(disp_vblank(h, &io), "vblank makes it");
    CHECK(!h->dirty && h->lists == lists + 1u, "made, one list");
    CHECK(peek(chreg(0, DISP_CH_LPTRS)) != shown, "in another slot");
    EQ(list_at(peek(chreg(0, DISP_CH_LPTRS))), DISP_CTL0_END);
    /* Undone before the next: the list in force is already it. */
    m_delay(NULL, 40000);
    (void)disp_vblank(h, &io);
    lists = h->lists;
    CHECK(disp_blank(h, &io, false), "unblank at the vblank");
    CHECK(disp_blank(h, &io, true), "blank again");
    poke(P0->pv + 0x28, 0x80u);
    CHECK(disp_vblank(h, &io), "vblank");
    CHECK(!h->dirty && h->lists == lists, "nothing new written");
    CHECK(disp_blank(h, &io, false), "unblank");
    poke(P0->pv + 0x28, 0x80u);
    CHECK(disp_vblank(h, &io), "vblank");
  }
  disp_vblank_enable(h, &io, false);

  /* Vet and refuse. */
  h->max_tmds_khz = 0;
  h->scdc = false;
  CHECK(disp_set_mode(h, &io, &m720, 0, 5120, 32, true, 66u << 20), "vet 720p");
  CHECK(!disp_set_mode(h, &io, &m2160p60, 0, 15360, 32, true, 66u << 20), "vet 4K60 no SCDC");

  /* A mode set to 720p60: the order of Pi5Display 4.6. */
  M.logn = 0;
  M.nclocks = 0;
  disp_mode_cea(&m);
  CHECK(disp_set_mode(h, &io, &m, 0x50000000ull, 5120, 32, false, 66u << 20), "720p: %s",
        h->why);
  a = find_write(0, P0->pv + 4, 0x2u, false);                  /* VIDEN off */
  b = find_write(0, chreg(0, DISP_CH_CTRL0), 0, true);
  CHECK(a != ~0u && b != ~0u && a < b, "the PV stops before the channel");
  at = find_write(0, chreg(0, DISP_CH_CTRL0), 0x80000000u | 1279u << 16 | 719u, false);
  CHECK(at != ~0u, "channel at 1280x720");
  a = find_write(0, P0->phy + 0x2C, 1u << 10 | 13u, false);
  CHECK(a != ~0u && a > at, "VCO divider 13 after the channel");
  CHECK(find_write(0, P0->rm + 0x18, 0x80000000u | 0x16580000u, false) != ~0u, "RM offset");
  CHECK(find_write(0, P0->phy + 0x08, 0x80828700u, false) != ~0u, "low band lanes");
  b = find_write(0, P0->core + 0xEC, 0x006EC500u, false);
  CHECK(b != ~0u && b > a, "HDMI HORZA after the PHY");
  CHECK(find_write(0, P0->core + 0x104, 0x03390014u, false) != ~0u, "VERTB1");
  CHECK(find_write(0, P0->csc + 4, 0x00001B80u, false) != ~0u, "limited CSC for VIC 4");
  CHECK(find_write(0, P0->packet + 0x48 + 4, 0, true) != ~0u, "AVI written");
  a = find_write(0, P0->pv + 0x10, 0x006E0500u, false);
  CHECK(a != ~0u && a > b, "PV HORZB after HDMI");
  b = find_write(a, P0->pv + 4, 0x20000003u, false);
  CHECK(b != ~0u, "PV V_CONTROL last with ODD_TIMING");
  EQ(M.nclocks, 2);
  EQ(M.clocks[0][0], 13); EQ(M.clocks[0][1], 120000000u);
  EQ(M.clocks[1][0], 14); EQ(M.clocks[1][1], 75000000u);
  lp = peek(chreg(0, DISP_CH_LPTRS));
  EQ(list_at(lp + 3), 719u << 16 | 1279u);
  EQ(list_at(lp + 6), 0x50000000u);
  EQ(list_at(lp + 7), 5120u);
  EQ(disp_tmds_khz(h), 74250u);

  /* A smaller framestore at the same mode, centred. */
  CHECK(disp_set_framestore(h, &io, 0x51000000ull, 2560, 640, 480, 32), "640x480 centred");
  lp = peek(chreg(0, DISP_CH_LPTRS));
  EQ(list_at(lp + 1), (120u << 16) | 320u);
  /* Larger: a fractional desktop scale's framestore, scaled down by the
   * HVS to the mode, its shape kept (Doc.Plans.SVGTheme 2.2): 1920 by
   * 1080 on 1280 by 720 fills it; POS0 at 0,0, POS1 the shown size, POS2
   * the source's; no planes over it meanwhile. */
  CHECK(h->kernel != 0, "head 0 has the PPF kernel");
  CHECK(disp_set_framestore(h, &io, 0x51000000ull, 7680, 1920, 1080, 32), "1080 on 720: %s",
        h->why);
  CHECK(h->desk_scaled && h->desk_w == 1280u && h->desk_h == 720u, "scaled to fill");
  lp = peek(chreg(0, DISP_CH_LPTRS));
  CHECK((list_at(lp) & (1u << 15)) == 0, "not UNITY");
  EQ(list_at(lp + 1), 0u);
  EQ(list_at(lp + 3), 719u << 16 | 1279u);
  EQ(list_at(lp + 4), 1079u << 16 | 1919u);
  {
    disp_plane_t one = { .addr = 0x52000000ull, .pitch = 256, .width = 64, .height = 64,
                         .format = DISP_FMT_RGBA8888 };
    uint32_t     g = 0;

    CHECK(!disp_planes_set(h, &io, &one, 1, 0, &g), "no planes over a scaled desktop");
  }
  CHECK(!disp_set_framestore(h, &io, 0x51000000ull, 10400, 2600, 1440, 32), "over twice refused");
  CHECK(!disp_set_framestore(h, &io, 0x51000000ull, 16400, 4100, 1440, 32), "over 4096 refused");
  CHECK(disp_set_framestore(h, &io, 0x51000000ull, 2560, 640, 480, 32), "back to unscaled");
  CHECK(!h->desk_scaled, "unscaled again");
  lp = peek(chreg(0, DISP_CH_LPTRS));
  EQ(list_at(lp + 1), (120u << 16) | 320u);

  /* A mode set that fails (the frames stop at 1280x720): 1080p comes
   * back from 720p... first go to 1080p ours, then fail a 720p. */
  CHECK(disp_set_mode(h, &io, &m1080, 0x50000000ull, 7680, 32, false, 66u << 20), "1080p");
  M.stall_720 = true;
  M.logn = 0;
  CHECK(!disp_set_mode(h, &io, &m720, 0x50000000ull, 5120, 32, false, 66u << 20),
        "720p must fail");
  EQ(h->mode_fails, 1);
  EQ(h->mode.hdisplay, 1920u);
  EQ(peek(P0->pv + 0x10), 0x00580780u);             /* 1080p at one clock, ours */
  EQ(peek(P0->core + 0xEC), 0x0058C780u);
  EQ(peek(P0->phy + 0x2C), 1u << 10 | 7u);
  CHECK(h->ours && h->mode_ours, "still ours");

  /* From the firmware's mode, a failure goes back to the firmware's
   * words exactly. */
  seed(c0);
  M.stall_720 = true;
  CHECK(disp_capture(h, P0, &io) && disp_take(h, &io), "again");
  CHECK(!disp_set_mode(h, &io, &m720, 0x50000000ull, 5120, 32, false, 66u << 20), "fails");
  for (unsigned i = 0; i < 7; i++)
    EQ(peek(P0->pv + 4u * i), pv_boot[i]);
  EQ(peek(P0->core + 0xF0), 0x0094002Cu);
  EQ(peek(P0->phy + 0x2C), 1u << 10 | 7u);
  EQ(peek(P0->rm + 0x18), 0x80000000u | 0x18100000u);
  CHECK(!h->mode_ours && h->ours, "the firmware's mode under our list");
  EQ(list_at(peek(chreg(0, DISP_CH_LPTRS)) + 6), 0x3E000000u);

  /* A list never taken: the firmware's is put back. */
  seed(c0);
  CHECK(disp_capture(h, P0, &io), "capture");
  M.never_latch = true;
  CHECK(!disp_take(h, &io), "take must fail");
  EQ(peek(chreg(0, DISP_CH_LPTRS)), 0x10u);

  /* Facts missing. */
  seed(c0);
  poke(P0->pv + 4, 0x13u);                           /* interlaced */
  CHECK(!disp_capture(h, P0, &io) && (h->facts & DISP_F_PROGRESSIVE) == 0, "F1");
  seed(c0);
  poke(P0->phy + 0x60 + 8, 0);
  CHECK(!disp_capture(h, P0, &io) && (h->facts & DISP_F_MISC) == 0, "F5: %s", h->why);
  seed(c0);
  poke(P0->rm + 0x18, 0x80000000u | 0x18100001u);
  CHECK(!disp_capture(h, P0, &io) && (h->facts & DISP_F_PLL) == 0, "F4");
  seed(c0);
  poke(chreg(0, DISP_CH_CTRL0), 0x80000000u | 1279u << 16 | 719u);
  CHECK(!disp_capture(h, P0, &io) && (h->facts & DISP_F_SIZE) == 0, "F3");
  seed(c0);
  poke(P0->pv + 0, 0);                               /* not running */
  CHECK(!disp_capture(h, P0, &io), "F1/F2");
  seed(c0);
  poke(DISP_HVS + 0, 0x52u);
  CHECK(!disp_capture(h, P0, &io) && h->facts == 0, "F6");

  /* Hotplug. */
  seed(c0);
  CHECK(disp_capture(h, P0, &io), "capture");
  CHECK(disp_hotplug(h, &io), "connected");
  poke(P0->core + 0x1C8, 0);
  CHECK(!disp_hotplug(h, &io), "not connected");
  free(h);
}

static void test_ddc(void)
{
  uint8_t  block[128];
  uint32_t ctl_before;

  seed(false);
  make_edid();
  poke(P0->ddc + 0x28, 0x1234u);                     /* the firmware's set-up */
  ctl_before = peek(P0->ddc + 0x28);
  CHECK(disp_edid_block(&io, P0->ddc, 0, block), "block 0");
  CHECK(memcmp(block, edid, 128) == 0, "block 0 bytes");
  CHECK(disp_edid_block(&io, P0->ddc, 1, block), "block 1");
  CHECK(memcmp(block, edid + 128, 128) == 0, "block 1 bytes");
  EQ(peek(P0->ddc + 0x28), ctl_before);              /* put back */
  /* The read went in four parts: NO_STOP, NO_START|NO_STOP x2, NO_START. */
  {
    unsigned starts = 0, last = 0;

    for (unsigned i = 0; i < M.logn; i++)
      if (M.log[i].pa == P0->ddc + 0x2C && (M.log[i].v & 1u) != 0) {
        starts++;
        last = M.log[i].v;
      }
    EQ(starts, 10u);                                 /* (offset + 4 parts) x 2 */
    EQ(last, 0x21u);
  }
}

/* The firmware's list need not hold the desktop first nor unity
 * (13/12/2026, F3 on the board): a 64 by 64 plane at 100, 100 before it,
 * and the desktop as a nine-word entry with POS1. */
static void test_capture_walk(void)
{
  disp_head_t *h = calloc(1, sizeof *h);
  uint32_t     other[8] = { 0x480CC007u, 100u << 16 | 100u, 0x2000FFF0u, 63u << 16 | 63u,
                            0xC0C0C0C0u, 0, 0x3F000000u, 256u };
  uint32_t     desk[9] = { 0x49084007u, 0, 0x2000FFF0u, 1079u << 16 | 1919u,
                           1079u << 16 | 1919u, 0xC0C0C0C0u, 0x00007400u, 0x3E100000u, 7680u };
  unsigned     w = 0x10u;

  printf("  capture walks the firmware's list\n");
  seed(false);
  for (unsigned i = 0; i < 8; i++)
    poke(DISP_HVS + 0x4000 + 4u * (w++), other[i]);
  for (unsigned i = 0; i < 9; i++)
    poke(DISP_HVS + 0x4000 + 4u * (w++), desk[i]);
  poke(DISP_HVS + 0x4000 + 4u * w, DISP_CTL0_END);
  CHECK(disp_capture(h, P0, &io), "capture: %s (facts &%X)", h->why, h->facts);
  EQ(h->boot.fb, 0x3E100000u);
  EQ(h->boot.fb_pitch, 7680u);
  EQ(h->boot.entry_at, 0x18u);
  /* And a list with no desktop at all is still declined (F3). */
  seed(false);
  poke(DISP_HVS + 0x4000 + 4u * 0x10u, DISP_CTL0_END);
  CHECK(!disp_capture(h, P0, &io) && (h->facts & DISP_F_SIZE) == 0, "no desktop: declined");
  free(h);
}


/* --- a port the firmware lit without a desktop (Pi5Display 12.7) ----------------- */

/* The monitor on the Pi 5 on 22/12/2026, as the firmware's own log gave
 * its EDID (HDMI 1, "best-mode 2 ... 1920x1080 60 Hz"): block 0 and its
 * CTA extension, byte for byte. */
static const char *const edid_2212[16] = {
  "00ffffffffffff004a8b601511111111", "2a20010380231578fe6435a5544f9e27",
  "125054210800818081c001019500a9c0", "0101d1c08100023a801871382d403020",
  "450062c71000001a000000fc00485331", "353650450a2020202020000000ff000a",
  "202020202020202020202020000000fd", "00303d30c814010a2020202020200112",
  "020340f146011f020400102309070783", "01000067030c001000384467d85dc401",
  "448001681a00000109303de6e50f0000", "0600e305c000e200ffe6060501595949",
  "f71b001851d02d20582c250062c71000", "001a1627001851002d40582c250062c7",
  "1000001aa429401861842d30582c2500", "62c71000001a00000000000000000013" };

static void load_edid_2212(uint8_t *out)
{
  for (unsigned l = 0; l < 16; l++)
    for (unsigned i = 0; i < 16; i++) {
      unsigned v;

      sscanf(edid_2212[l] + 2 * i, "%2x", &v);
      out[16 * l + i] = (uint8_t)v;
    }
}

static void test_start_mode(void)
{
  uint8_t     e[256];
  disp_mode_t m;
  bool        from_edid;
  uint8_t     sum = 0;

  load_edid_2212(e);
  for (unsigned i = 0; i < 128; i++)
    sum = (uint8_t)(sum + e[i]);
  EQ(sum, 0);                                        /* the log's bytes are whole */
  /* Its preferred timing: 1920 by 1080, 148.5 MHz, totals 2200 by 1125,
   * but a front porch of 48 and sync of 32 (not CTA 16's 88 and 44), H
   * positive, V negative: no VIC. */
  CHECK(disp_edid_mode(e, 256, &m), "the monitor's preferred mode");
  EQ(m.khz, 148500u);
  EQ(m.hdisplay, 1920u); EQ(m.hsync_start, 1968u); EQ(m.hsync_end, 2000u); EQ(m.htotal, 2200u);
  EQ(m.vdisplay, 1080u); EQ(m.vsync_start, 1084u); EQ(m.vsync_end, 1089u); EQ(m.vtotal, 1125u);
  CHECK(m.hsync_pos && !m.vsync_pos, "sync polarities");
  EQ(m.vic, 0u);
  EQ(disp_mode_centihz(&m), 6000u);
  CHECK(disp_start_mode(e, 256, 0, false, 64u << 20, &m, &from_edid) && from_edid,
        "started in the monitor's mode");
  EQ(m.htotal, 2200u); EQ(m.hsync_start, 1968u);
  /* No EDID: CTA 16, 1920 by 1080 at 60 Hz. */
  CHECK(disp_start_mode(NULL, 0, 0, false, 64u << 20, &m, &from_edid) && !from_edid,
        "no EDID: the fallback");
  EQ(m.khz, 148500u); EQ(m.hdisplay, 1920u); EQ(m.vdisplay, 1080u);
  EQ(m.hsync_start, 2008u); EQ(m.htotal, 2200u); EQ(m.vtotal, 1125u);
  EQ(m.vic, 16u); EQ(m.aspect, 2u);
  CHECK(m.hsync_pos && m.vsync_pos, "CTA 16's syncs are positive");
  /* A preferred mode the encoder cannot send (4K60, 594 MHz, with no
   * SCDC said), or an interlaced one: the fallback. */
  {
    uint8_t k[128];

    memcpy(k, e, 128);
    k[54] = 0x08; k[55] = 0xE8;                      /* 594.00 MHz */
    k[56] = 0x00; k[57] = 0x30; k[58] = 0xF2;        /* 3840 active, &230 blank */
    k[59] = 0x70; k[60] = 0x5A; k[61] = 0x80;        /* 2160 active, 90 blank */
    CHECK(disp_edid_mode(k, 128, &m), "a 4K60 preferred mode parses");
    EQ(m.hdisplay, 3840u); EQ(m.vdisplay, 2160u); EQ(m.khz, 594000u);
    CHECK(disp_start_mode(k, 128, 0, false, 64u << 20, &m, &from_edid) && !from_edid,
          "4K60 without SCDC: the fallback");
    EQ(m.vic, 16u);
    memcpy(k, e, 128);
    k[71] |= 0x80;                                   /* interlaced */
    CHECK(!disp_edid_mode(k, 128, &m), "interlaced is not a mode here");
    CHECK(disp_start_mode(k, 128, 0, false, 64u << 20, &m, &from_edid) && !from_edid && m.vic == 16u,
          "interlaced: the fallback");
  }
  CHECK(disp_mode_vic(4, &m) && m.hdisplay == 1280u && m.vic == 4u, "VIC 4");
  CHECK(!disp_mode_vic(5, &m), "VIC 5 is interlaced");
  CHECK(!disp_mode_vic(0, &m) && !disp_mode_vic(200, &m), "no VIC 0 or 200");
}

static void test_choose_port(void)
{
  disp_found_t f[2];
  bool         own;
  const uint64_t fw = 0x3F400000u;
  const uint32_t all = DISP_F_NEED, no_plane = DISP_F_NEED & ~DISP_F_SIZE;

  /* 22/12/2026: nothing on HDMI 0 (forced lit at 640 by 480, empty list,
   * facts &3B), the monitor and the firmware's framestore on HDMI 1. */
  f[0] = (disp_found_t){ true, false, no_plane, 0 };
  f[1] = (disp_found_t){ true, true, all, fw };
  EQ(disp_choose_port(f, fw, &own), 1); CHECK(!own, "HDMI 1 taken as it is");
  /* 19/12/2026: a monitor on each, the framestore on HDMI 0. */
  f[0] = (disp_found_t){ true, true, all, fw };
  f[1] = (disp_found_t){ true, true, all, 0x3EC00000u };
  EQ(disp_choose_port(f, fw, &own), 0); CHECK(!own, "HDMI 0 as before");
  /* A monitor on HDMI 0 whose EDID the firmware could not read: lit,
   * no plane, hotplug high; HDMI 1 dark.  We start HDMI 0 ourselves. */
  f[0] = (disp_found_t){ true, true, no_plane, 0 };
  f[1] = (disp_found_t){ false, false, 0, 0 };
  EQ(disp_choose_port(f, fw, &own), 0); CHECK(own, "HDMI 0 started by us");
  /* The same with nothing on HDMI 0 (hotplug low): never started. */
  f[0].hotplug = false;
  EQ(disp_choose_port(f, fw, &own), -1); CHECK(!own, "a phantom port is not started");
  /* Every fact on both but neither shows the firmware's framestore: the
   * one with a monitor. */
  f[0] = (disp_found_t){ true, false, all, 0x30000000u };
  f[1] = (disp_found_t){ true, true, all, 0x31000000u };
  EQ(disp_choose_port(f, fw, &own), 1);
  /* A port with the firmware's desktop wins over starting one. */
  f[0] = (disp_found_t){ true, true, no_plane, 0 };
  f[1] = (disp_found_t){ true, false, all, fw };
  EQ(disp_choose_port(f, fw, &own), 1); CHECK(!own, "the firmware's desktop first");
  /* A port not running (F2 missing) is not started. */
  f[0] = (disp_found_t){ true, true, no_plane & ~DISP_F_RUNNING, 0 };
  f[1] = (disp_found_t){ false, false, 0, 0 };
  EQ(disp_choose_port(f, fw, &own), -1);
}

/* HDMI 0 as the firmware leaves it with hdmi_force_hotplug=1 when it
 * cannot read an EDID: 640 by 480 at 25.2 MHz, two pixels a clock, the
 * channel at 640 by 480 and its list empty (the board's words, 22/12/2026:
 * CTRL0 &827F01DF, the list at &20 "20000000 B0B0B0B0 ..."). */
static void seed_no_plane(bool c0, bool monitor)
{
  uint32_t div, rm, lanes[4];

  seed(c0);
  poke(P0->pv + 0x0C, 24u << 16 | 48u);              /* hbp 48, hsync 96 in clocks of two */
  poke(P0->pv + 0x10, 8u << 16 | 320u);              /* hfp 16, 640 */
  poke(P0->pv + 0x14, 33u << 16 | 2u);
  poke(P0->pv + 0x18, 10u << 16 | 480u);
  poke(chreg(0, DISP_CH_CTRL0), 0x827F01DFu);
  poke(chreg(0, DISP_CH_LPTRS), 0x20u);
  for (unsigned i = 0x10; i < 0x40; i++)
    poke(DISP_HVS + 0x4000 + 4u * i, DISP_LIST_FREE);
  poke(DISP_HVS + 0x4000 + 4u * 0x20u, 0x20000000u);
  poke(DISP_HVS + 0x4000 + 4u * 0x40u, DISP_CTL0_END);
  (void)disp_pll(25200, &div, &rm);
  poke(P0->phy + 0x2C, 1u << 10 | div);
  poke(P0->rm + 0x18, 0x80000000u | rm);
  disp_phy_lanes(25200, lanes);
  for (unsigned i = 0; i < 4; i++)
    poke(P0->phy + 0x08 + 4u * i, lanes[i]);
  poke(P0->core + 0x1C8, monitor ? 1u : 0u);
  M.ddc_absent = !monitor;
}

static void test_start_own(bool c0)
{
  disp_head_t *h = calloc(1, sizeof *h);
  disp_found_t f[2];
  disp_mode_t  m;
  uint8_t      e[256], block[128];
  bool         own, from_edid;
  uint32_t     lp;
  unsigned     a, b;

  printf("  a running port with no desktop plane, HVS %s\n", c0 ? "C0" : "D0");

  /* 1. The firmware's EDID failed, ours answers: the monitor's mode. */
  seed_no_plane(c0, true);
  load_edid_2212(e);
  memcpy(edid, e, sizeof edid);
  CHECK(!disp_capture(h, P0, &io), "no plane: not every fact");
  EQ(h->facts & DISP_F_NEED, DISP_F_NEED & ~DISP_F_SIZE);
  CHECK(strstr(h->why, "F3") != NULL, "why: %s", h->why);
  EQ(h->boot.width, 640u); EQ(h->boot.height, 480u); EQ(h->boot.khz, 25200u);
  EQ(h->boot.fb, 0);
  f[0] = (disp_found_t){ disp_port_lit(P0, &io), disp_port_hotplug(P0, &io), h->facts, 0 };
  f[1] = (disp_found_t){ false, false, 0, 0 };
  EQ(disp_choose_port(f, 0x3F400000u, &own), 0); CHECK(own, "started by us");
  CHECK(disp_edid_block(&io, P0->ddc, 0, block), "our DDC read");
  CHECK(disp_start_mode(block, 128, 0, false, 64u << 20, &m, &from_edid) && from_edid,
        "the monitor's mode");
  M.logn = 0;
  M.nclocks = 0;
  CHECK(disp_take_start(h, &io, &m, 0x30000000ull, 7680u, 64u << 20), "start: %s", h->why);
  CHECK(h->ours && h->mode_ours, "ours, in our mode");
  EQ(h->width, 1920u); EQ(h->height, 1080u);
  EQ(h->slot_words, DISP_SLOT_WORDS_BIG);          /* the desktop's head: planes possible */
  /* A blank list of ours before anything else is touched. */
  a = find_write(0, chreg(0, DISP_CH_LPTRS), 0, true);
  b = find_write(0, P0->pv + 0x04, 0, true);
  CHECK(a != ~0u && b != ~0u && a < b, "our list (blank) first: LPTRS at %u, the PV at %u", a, b);
  EQ(M.log[a].v, h->slot[0]);
  {
    bool valid_before = false;

    for (unsigned i = 0; i < a; i++)
      if (M.log[i].pa >= DISP_HVS + 0x4000 && M.log[i].pa < DISP_HVS + 0x8000 &&
          (M.log[i].v & 0xC0000000u) == 0x40000000u && ((M.log[i].v >> 24) & 0x3Fu) != 0)
        valid_before = true;
    CHECK(!valid_before, "no plane written before the blank list was given");
  }
  /* 4.6's sequence at 148.5 MHz: clocks, the PHY, the PV at one pixel a
   * clock with the monitor's porches. */
  EQ(M.nclocks, 2u);
  EQ(M.clocks[0][0], DISP_CLOCK_HSM);
  EQ(peek(P0->phy + 0x2C), 1u << 10 | 7u);
  EQ(peek(P0->pv + 0x10), 48u << 16 | 1920u);
  EQ(peek(P0->pv + 0x04) & (1u << 29), 1u << 29);
  EQ(peek(chreg(0, DISP_CH_CTRL0)) & 0x1FFF1FFFu, 1919u << 16 | 1079u);
  lp = peek(chreg(0, DISP_CH_LPTRS));
  CHECK(lp >= DISP_LIST_FROM, "our list at &%X", lp);
  EQ(list_at(lp + 0) & 0x4000001Fu, 0x40000007u);   /* VALID, RGBA8888 */
  EQ((list_at(lp + 0) >> 13) & 3u, DISP_ORDER_OWN);
  EQ(list_at(lp + 3), 1079u << 16 | 1919u);
  EQ(list_at(lp + 6), 0x30000000u);
  EQ(list_at(lp + 7), 7680u);
  EQ(list_at(lp + 8), DISP_CTL0_END);
  EQ(disp_tmds_khz(h), 148500u);

  /* 2. No monitor answers our DDC either: the fallback, CTA 16. */
  seed_no_plane(c0, true);
  M.ddc_absent = true;
  CHECK(!disp_capture(h, P0, &io), "no plane");
  CHECK(!disp_edid_block(&io, P0->ddc, 0, block), "no EDID");
  CHECK(disp_start_mode(NULL, 0, 0, false, 64u << 20, &m, &from_edid) && !from_edid,
        "the fallback");
  CHECK(disp_take_start(h, &io, &m, 0x30000000ull, 7680u, 64u << 20), "start: %s", h->why);
  EQ(h->mode.vic, 16u);
  EQ(peek(P0->pv + 0x10), 88u << 16 | 1920u);       /* CTA 16's front porch */
  EQ(peek(P0->pv + 0x0C), 148u << 16 | 44u);

  /* 3. The mode does not run (the frames stop at 1280 by 720): the
   * firmware's 640 by 480 and its own list come back, our slots are free
   * again, and the head is not ours. */
  seed_no_plane(c0, true);
  M.stall_720 = true;
  CHECK(!disp_capture(h, P0, &io), "no plane");
  M.logn = 0;
  CHECK(!disp_take_start(h, &io, &m720, 0x30000000ull, 5120u, 64u << 20), "720p stalls");
  /* One plane entry written in all, the 720p desktop's: the firmware's
   * mode put back shows our blank list, never a plane at address 0. */
  {
    unsigned planes = 0;

    for (unsigned i = 0; i < M.logn; i++)
      if (M.log[i].pa >= DISP_HVS + 0x4000 && M.log[i].pa < DISP_HVS + 0x8000 &&
          (M.log[i].v & 0xC0000000u) == 0x40000000u && ((M.log[i].v >> 24) & 0x3Fu) != 0)
        planes++;
    EQ(planes, 1u);
  }
  CHECK(!h->ours, "not ours");
  CHECK(strstr(h->why, "firmware's mode is back") != NULL, "why: %s", h->why);
  EQ(peek(chreg(0, DISP_CH_LPTRS)), 0x20u);
  EQ(peek(P0->pv + 0x10), 8u << 16 | 320u);
  EQ(peek(P0->pv + 0x04) & (1u << 29), 0);
  EQ(peek(chreg(0, DISP_CH_CTRL0)), 0x827F01DFu);
  {
    unsigned taken = 0;

    for (uint32_t w = DISP_LIST_FROM; w < DISP_LIST_TO; w++)
      if (list_at(w) != DISP_LIST_FREE)
        taken++;
    EQ(taken, 0u);
  }

  /* 4. Our blank list never taken: nothing else is touched. */
  seed_no_plane(c0, true);
  M.never_latch = true;
  CHECK(!disp_capture(h, P0, &io), "no plane");
  M.logn = 0;
  CHECK(!disp_take_start(h, &io, &m, 0x30000000ull, 7680u, 64u << 20), "never latched");
  CHECK(find_write(0, P0->pv + 0x04, 0, true) == ~0u, "the PV untouched");
  CHECK(find_write(0, P0->phy + 0x2C, 0, true) == ~0u, "the PHY untouched");
  EQ(peek(chreg(0, DISP_CH_LPTRS)), 0x20u);

  /* 5. A port with the firmware's desktop is taken, not started. */
  seed(c0);
  CHECK(disp_capture(h, P0, &io), "the firmware's desktop");
  CHECK(!disp_take_start(h, &io, &m, 0x30000000ull, 7680u, 64u << 20), "not started");
  CHECK(strstr(h->why, "take it instead") != NULL, "why: %s", h->why);

  /* 6. The desktop's head on HDMI 1's channel gets the big slots; a
   * further head on channel 0 does not. */
  seed(c0);
  CHECK(disp_capture(h, P0, &io), "capture");
  disp_set_primary(h, false);
  CHECK(disp_take(h, &io), "take as a further head");
  EQ(h->slot_words, DISP_SLOT_WORDS);
  free(h);
}

int main(void)
{
  printf("disptest: the Pi 5 display driver on the host\n");
  test_pll();
  test_timing();
  test_colour();
  test_planes();
  test_scaled();
  test_preferred();
  test_edid_parse();
  test_capture_walk();
  test_sequences(false);
  test_sequences(true);
  test_ddc();
  test_start_mode();
  test_choose_port();
  test_start_own(false);
  test_start_own(true);
  printf("disptest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
