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

/* voptest: c.vop and c.video against a fake RK3399 peripheral area.
 *
 * The VOPs' registers are set as U-Boot's rk_vop leaves them on the
 * Pinebook Pro's panel (1920 x 1080; hact_st and vact_st as the panel's
 * timings give them), then the HAL takes the display over and changes
 * mode; each register write is checked. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "halapi.h"
#include "rk3399.h"
#include "video.h"
#include "vop.h"

uintptr_t rk_peripherals;

int HAL_VideoInfo(hal_video_t *v);
int HAL_VideoSetMode(uint32_t width, uint32_t height, uint32_t depth,
                     const hal_video_timing_t *timing, hal_video_t *v);
int HAL_VideoSetBlank(uint32_t blank, uint32_t dpms);
int HAL_VideoSetDAG(uint32_t dag, uint64_t physical);
int HAL_VideoFlybackDevice(void);

bool hal_initialised;
uint64_t init_physical(uintptr_t a);
uint64_t init_physical(uintptr_t a) { return (uint64_t)a; }
static unsigned failures, checks;
static char     lastlog[512];

void hlog(const char *format, ...)
{
  va_list a;
  va_start(a, format);
  vsnprintf(lastlog, sizeof lastlog, format, a);
  va_end(a);
  if (getenv("VOPTEST_LOG") != NULL)
    printf("  log: %s\n", lastlog);
}

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

static volatile uint32_t *vop(uint32_t base)
{
  return rk_reg(base);
}

static uint32_t R(uint32_t base, uint32_t off)
{
  return vop(base)[off / 4];
}

static void W(uint32_t base, uint32_t off, uint32_t v)
{
  vop(base)[off / 4] = v;
}

/* As U-Boot leaves a VOP driving the panel: 1920 x 1080, window 0 on,
 * ARGB8888, no swap, at fb. */
static void uboot_lit(uint32_t base, uint32_t fb)
{
  memset((void *)(uintptr_t)vop(base), 0, VOP_SIZE);
  W(base, VOP_VERSION_INFO, 0x03050000u);
  W(base, VOP_SYS_CTRL, 0x00000800u);                 /* eDP out on, not standby */
  W(base, VOP_DSP_HACT_ST_END, (80u << 16) | 2000u);  /* 1920 from 80 */
  W(base, VOP_DSP_VACT_ST_END, (21u << 16) | 1101u);  /* 1080 from 21 */
  W(base, VOP_WIN0_CTRL0, VOP_WIN_ENABLE | (VOP_FORMAT_ARGB8888 << 1));
  W(base, VOP_WIN0_VIR, 1920u);
  W(base, VOP_WIN0_YRGB_MST, fb);
  W(base, VOP_WIN0_ACT_INFO, (1919u) | (1079u << 16));
  W(base, VOP_WIN0_DSP_INFO, (1919u) | (1079u << 16));
  W(base, VOP_WIN0_DSP_ST, 80u | (21u << 16));
}

static void board_4g(board_t *b)
{
  memset(b, 0, sizeof *b);
  b->banks = 1;
  b->bank[0].start = 0;
  b->bank[0].end = 0xF8000000ull;
}

static void test_probe(void)
{
  vop_found_t f;

  uboot_lit(VOP_BIG, 0xF7800000u);
  vop_probe(vop(VOP_BIG), &f);
  check(f.showing, "probe: U-Boot's picture is seen");
  check(f.panel_width == 1920 && f.panel_height == 1080, "probe: panel 1920 x 1080");
  check(f.hact_start == 80 && f.vact_start == 21, "probe: active area start");
  check(f.fb == 0xF7800000u && f.fb_width == 1920 && f.fb_height == 1080, "probe: U-Boot's window");
  check(f.fb_format == VOP_FORMAT_ARGB8888 && f.fb_stride == 7680, "probe: format and stride");

  W(VOP_BIG, VOP_SYS_CTRL, R(VOP_BIG, VOP_SYS_CTRL) | VOP_SYS_STANDBY);
  vop_probe(vop(VOP_BIG), &f);
  check(!f.showing && f.why != NULL && strstr(f.why, "standby") != NULL, "probe: standby is not showing");

  uboot_lit(VOP_BIG, 0xF7800000u);
  W(VOP_BIG, VOP_WIN0_CTRL0, 0);
  vop_probe(vop(VOP_BIG), &f);
  check(!f.showing && strstr(f.why, "off") != NULL, "probe: window 0 off is not showing");

  uboot_lit(VOP_BIG, 0);
  vop_probe(vop(VOP_BIG), &f);
  check(!f.showing, "probe: no address is not showing");

  memset((void *)(uintptr_t)vop(VOP_BIG), 0, VOP_SIZE);
  vop_probe(vop(VOP_BIG), &f);
  check(!f.showing, "probe: reset values are not showing");

  /* All ones, as a bus with nothing behind it might read. */
  memset((void *)(uintptr_t)vop(VOP_BIG), 0xFF, VOP_SIZE);
  vop_probe(vop(VOP_BIG), &f);
  check(!f.showing, "probe: all ones (standby bit set) is not showing");
}

static void test_can_show(void)
{
  vop_found_t f;

  uboot_lit(VOP_BIG, 0xF7800000u);
  vop_probe(vop(VOP_BIG), &f);
  check(vop_can_show(&f, 1920, 1080, 32, 7680, 0xE8000000u), "can show: native 32");
  check(vop_can_show(&f, 1920, 1080, 16, 3840, 0xE8000000u), "can show: native 16");
  check(vop_can_show(&f, 1280, 720, 32, 5120, 0xE8000000u), "can show: smaller");
  check(vop_can_show(&f, 2560, 1440, 32, 10240, 0xE8000000u), "can show: larger, scaled down");
  check(!vop_can_show(&f, 3842, 1440, 32, 15368, 0xE8000000u), "can show: not over twice as wide");
  check(!vop_can_show(&f, 1920, 1080, 8, 1920, 0xE8000000u), "can show: not 8 bits directly");
  check(!vop_can_show(&f, 1920, 1080, 24, 5760, 0xE8000000u), "can show: not 24 bits");
  check(!vop_can_show(&f, 1920, 1080, 32, 7000, 0xE8000000u), "can show: pitch too short");
  check(!vop_can_show(&f, 1920, 1080, 32, 7682, 0xE8000000u), "can show: pitch not a word multiple");
  check(!vop_can_show(&f, 1920, 1080, 32, 7680, 0x1FFFFF000ull), "can show: not above 4 GB");
  check(!vop_can_show(&f, 1920, 1080, 32, 7680, 0), "can show: not address 0");
  check(!vop_can_show(&f, 0, 1080, 32, 7680, 0xE8000000u), "can show: not width 0");
}

static void test_show(void)
{
  vop_found_t f;
  uint32_t    ctrl;

  uboot_lit(VOP_BIG, 0xF7800000u);
  vop_probe(vop(VOP_BIG), &f);
  W(VOP_BIG, VOP_REG_CFG_DONE, 0);
  check(vop_show(vop(VOP_BIG), &f, 1920, 1080, 32, 7680, 0xE8000000u), "show: native 32");
  ctrl = R(VOP_BIG, VOP_WIN0_CTRL0);
  check((ctrl & VOP_WIN_ENABLE) != 0, "show: window on");
  check(((ctrl >> 1) & 7u) == VOP_FORMAT_ARGB8888, "show: ARGB8888");
  check((ctrl & VOP_WIN_RB_SWAP) != 0, "show: R/B swap on (the word is &BBGGRR, blue first)");
  check(R(VOP_BIG, VOP_WIN0_YRGB_MST) == 0xE8000000u, "show: address");
  check((R(VOP_BIG, VOP_WIN0_VIR) & 0x3FFFu) == 1920u, "show: VIR in words");
  check(R(VOP_BIG, VOP_WIN0_ACT_INFO) == (1919u | (1079u << 16)), "show: ACT_INFO");
  check(R(VOP_BIG, VOP_WIN0_DSP_INFO) == (1919u | (1079u << 16)), "show: DSP_INFO");
  check(R(VOP_BIG, VOP_WIN0_DSP_ST) == (80u | (21u << 16)), "show: DSP_ST full screen");
  check(R(VOP_BIG, VOP_REG_CFG_DONE) == 1u, "show: CFG_DONE");
  check(((ctrl >> 5) & 7u) == 4u, "show: line buffer LB_RGB_1920X5 for 1920");
  /* A VOP just set up from reset reads its reset WIN0_CTRL0 (line buffer
   * LB_RGB_3840X2): the mode is set by the width, not kept from the read. */
  W(VOP_BIG, VOP_WIN0_CTRL0, 0x3A000040u);
  check(vop_show(vop(VOP_BIG), &f, 1920, 1080, 32, 7680, 0xE8000000u), "show: over the reset value");
  check(((R(VOP_BIG, VOP_WIN0_CTRL0) >> 5) & 7u) == 4u, "show: line buffer set, not the reset value kept");

  check(vop_show(vop(VOP_BIG), &f, 1280, 720, 16, 2560, 0xE8000000u), "show: 1280 x 720 x 16");
  ctrl = R(VOP_BIG, VOP_WIN0_CTRL0);
  check(((ctrl >> 1) & 7u) == VOP_FORMAT_RGB565, "show: RGB565");
  check(((ctrl >> 5) & 7u) == 5u, "show: line buffer LB_RGB_1280X8 for 1280");
  check((R(VOP_BIG, VOP_WIN0_VIR) & 0x3FFFu) == 640u, "show: VIR 640 words");
  check(R(VOP_BIG, VOP_WIN0_ACT_INFO) == (1279u | (719u << 16)), "show: ACT_INFO 1280 x 720");
  check(R(VOP_BIG, VOP_WIN0_DSP_ST) == ((80u + 320u) | ((21u + 180u) << 16)), "show: centred");

  /* A fractional desktop scale (Doc.Plans.SVGTheme 2.2): 2560 x 1440
   * taken down to the panel by window 0's scaler. */
  check(vop_show(vop(VOP_BIG), &f, 2560, 1440, 32, 10240, 0xE8000000u), "show: 2560 x 1440 scaled");
  check(R(VOP_BIG, VOP_WIN0_ACT_INFO) == (2559u | (1439u << 16)), "show: scaled ACT_INFO");
  check(R(VOP_BIG, VOP_WIN0_DSP_INFO) == (1919u | (1079u << 16)), "show: scaled DSP_INFO the panel");
  check(R(VOP_BIG, VOP_WIN0_DSP_ST) == (80u | (21u << 16)), "show: scaled from the panel's corner");
  check(((R(VOP_BIG, VOP_WIN0_CTRL1) >> 16) & 0xFu) == (2u | 2u << 2), "show: scaled down both ways");
  check((R(VOP_BIG, VOP_WIN0_SCL_FACTOR) & 0xFFFFu) == ((2u * 2560u - 3u) << 11) / 1919u,
        "show: horizontal factor");
  check(!vop_plane_can(&f, 0xE8000000u, 4096, 100, 100, 0, 0), "show: no plane over a scaled window 0");
  check(vop_show(vop(VOP_BIG), &f, 1920, 1080, 32, 7680, 0xE8000000u), "show: back to the panel's size");
  check(((R(VOP_BIG, VOP_WIN0_CTRL1) >> 16) & 0xFFu) == 0u && R(VOP_BIG, VOP_WIN0_SCL_FACTOR) == 0x10001000u,
        "show: scaler off again");

  W(VOP_BIG, VOP_WIN0_YRGB_MST, 0x12345678u);
  check(!vop_show(vop(VOP_BIG), &f, 4096, 2160, 32, 16384, 0xE8000000u), "show: refuses larger");
  check(R(VOP_BIG, VOP_WIN0_YRGB_MST) == 0x12345678u, "show: refusing writes nothing");

  vop_blank(vop(VOP_BIG), true);
  check((R(VOP_BIG, VOP_SYS_CTRL) & VOP_SYS_STANDBY) != 0, "blank: standby on");
  check((R(VOP_BIG, VOP_SYS_CTRL) & 0x800u) != 0, "blank: other bits kept");
  vop_blank(vop(VOP_BIG), false);
  check((R(VOP_BIG, VOP_SYS_CTRL) & VOP_SYS_STANDBY) == 0, "blank: standby off");
}

/* The HAL's takeover and mode changes (c.video). */
static void test_take(void)
{
  board_t     b;
  hal_video_t v;
  uint64_t    block;

  /* VOP big off, VOP little lit (U-Boot's choice may be either). */
  memset((void *)(uintptr_t)vop(VOP_BIG), 0, VOP_SIZE);
  uboot_lit(VOP_LITTLE, 0xF7800000u);
  board_4g(&b);
  b.reserve[0].start = 0xE8000000ull;        /* in the way: the block steps down */
  b.reserve[0].end = 0xE8100000ull;
  b.reserved = 1;
  video_take(&b, 0x2A00000ull);
  check(HAL_VideoInfo(&v) == 1, "take: a display");
  block = v.base;
  check(block == 0xE6000000ull, "take: block 256 MB below the top, stepped past a reservation");
  check(b.reserved == 2 && b.reserve[1].start == block && b.reserve[1].end == block + 0x2000000ull,
        "take: block reserved");
  check(v.width == 1920 && v.height == 1080 && v.depth == 32 && v.pitch == 7680 &&
        v.order == 0 && v.size == 2u * 7680u * 1080u && v.shown_base == 0,
        "take: 1920 x 1080 x 32, blue first (order 0)");
  check(R(VOP_LITTLE, VOP_WIN0_YRGB_MST) == (uint32_t)block, "take: VOP little shows the block");
  check(R(VOP_BIG, VOP_WIN0_YRGB_MST) == 0, "take: VOP big untouched");

  check(HAL_VideoSetMode(1920, 1080, 16, NULL, &v) == 1, "mode: 16 bits");
  check(v.depth == 16 && v.pitch == 3840 && v.base == block, "mode: 16 bits described");
  check(((R(VOP_LITTLE, VOP_WIN0_CTRL0) >> 1) & 7u) == VOP_FORMAT_RGB565, "mode: VOP in RGB565");

  check(HAL_VideoSetMode(1024, 768, 8, NULL, &v) == 1, "mode: 8 bits");
  check(v.depth == 8 && v.base == block + 0x1800000ull && v.pitch == 1024 &&
        v.shown_base == block && v.shown_pitch == 4096 && v.shown_size == 4096u * 768u,
        "mode: 8 bits through a 32 bit picture");
  check(((R(VOP_LITTLE, VOP_WIN0_CTRL0) >> 1) & 7u) == VOP_FORMAT_ARGB8888 &&
        R(VOP_LITTLE, VOP_WIN0_ACT_INFO) == (1023u | (767u << 16)),
        "mode: VOP shows the 32 bit picture at 1024 x 768");
  check(HAL_VideoSetDAG(0, block) == 0, "dag: not for a mode shown through a picture");

  {
    hal_video_timing_t t = { 0 };
    t.flags = HAL_VIDEO_TIMING_VET;
    W(VOP_LITTLE, VOP_WIN0_YRGB_MST, 0xABCD0000u);
    check(HAL_VideoSetMode(1600, 900, 32, &t, &v) == 1, "vet: 1600 x 900 yes");
    check(R(VOP_LITTLE, VOP_WIN0_YRGB_MST) == 0xABCD0000u, "vet: changes nothing");
    check(HAL_VideoSetMode(2560, 1440, 32, &t, &v) == 1, "vet: 2560 x 1440 yes (scaled down)");
    check(HAL_VideoSetMode(4096, 2304, 32, &t, &v) == 0, "vet: 4096 x 2304 no");
    check(HAL_VideoSetMode(2560, 900, 32, &t, &v) == 0, "vet: wider but shorter no");
    check(HAL_VideoSetMode(1920, 1080, 4, &t, &v) == 0, "vet: 4 bits no");
  }
  check(HAL_VideoSetMode(1920, 1080, 32, NULL, &v) == 1, "mode: back to 32");
  check(HAL_VideoSetDAG(0, block) == 1, "dag: bank at the block");
  check(HAL_VideoSetDAG(0, block + 7680u * 1080u) == 1, "dag: the second bank, in the block");
  check(HAL_VideoSetDAG(0, block + 0x1900000ull) == 0, "dag: no bank running past the block");
  check(HAL_VideoFlybackDevice() == 32 + 119 && (R(VOP_LITTLE, VOP_INTR_EN) & VOP_INTR_FS) != 0,
        "flyback: VOP little's SPI 119, frame start on");
  video_flyback_clear(32 + 119);
  check((R(VOP_LITTLE, VOP_INTR_CLEAR) & (VOP_INTR_FS << 16 | VOP_INTR_FS)) ==
        (VOP_INTR_FS << 16 | VOP_INTR_FS), "flyback: cleared at the VOP with its write-enable");
  check(HAL_VideoSetDAG(1, block) == 0, "dag: only VInit");
  check(HAL_VideoSetBlank(1, 0) == 1 &&
        (R(VOP_LITTLE, VOP_SYS_CTRL) & VOP_SYS_STANDBY) != 0, "blank via the HAL");
  check(HAL_VideoSetBlank(0, 0) == 1 &&
        (R(VOP_LITTLE, VOP_SYS_CTRL) & VOP_SYS_STANDBY) == 0, "unblank via the HAL");
}

/* The hardware pointer on window 2 (vop_cursor). */
static void test_cursor(void)
{
  vop_found_t f;
  uint32_t    ctrl;

  uboot_lit(VOP_BIG, 0xF7800000u);
  vop_probe(vop(VOP_BIG), &f);
  W(VOP_BIG, VOP_REG_CFG_DONE, 0);
  vop_cursor(vop(VOP_BIG), &f, 0x02100000u, 128u, 32, 32, 100, 200, true);
  ctrl = R(VOP_BIG, VOP_WIN2_CTRL0);
  check((ctrl & (VOP_WIN2_GATE | VOP_WIN2_AREA0_EN)) == (VOP_WIN2_GATE | VOP_WIN2_AREA0_EN),
        "cursor: window 2 gated in, area 0 on");
  check(((ctrl >> VOP_WIN2_FORMAT_SHIFT) & 3u) == VOP_FORMAT_ARGB8888 && (ctrl & VOP_WIN2_RB_SWAP) == 0,
        "cursor: ARGB8888, no swap");
  check(R(VOP_BIG, VOP_WIN2_MST0) == 0x02100000u, "cursor: its picture");
  check((R(VOP_BIG, VOP_WIN2_VIR0_1) & 0x1FFFu) == 32u, "cursor: 32 words a row");
  check(R(VOP_BIG, VOP_WIN2_DSP_INFO0) == (31u | 31u << 16), "cursor: 32 by 32");
  check(R(VOP_BIG, VOP_WIN2_DSP_ST0) == ((f.hact_start + 100u) | (f.vact_start + 200u) << 16),
        "cursor: placed from the active area's start");
  check(R(VOP_BIG, VOP_WIN2_SRC_ALPHA) == VOP_ALPHA_SRC_PERPIX &&
        R(VOP_BIG, VOP_WIN2_DST_ALPHA) == VOP_ALPHA_DST_INVSRC, "cursor: per-pixel alpha over window 0");
  check(R(VOP_BIG, VOP_REG_CFG_DONE) == 1u, "cursor: registers loaded at the next frame");
  /* Off the top left: the picture starts further in. */
  vop_cursor(vop(VOP_BIG), &f, 0x02100000u, 128u, 32, 32, -5, -3, true);
  check(R(VOP_BIG, VOP_WIN2_MST0) == 0x02100000u + 3u * 128u + 5u * 4u, "cursor: off the top left, skipped in");
  check(R(VOP_BIG, VOP_WIN2_DSP_INFO0) == (26u | 28u << 16), "cursor: off the top left, smaller");
  check(R(VOP_BIG, VOP_WIN2_DSP_ST0) == (f.hact_start | f.vact_start << 16), "cursor: at the corner");
  /* Off the bottom right. */
  vop_cursor(vop(VOP_BIG), &f, 0x02100000u, 128u, 32, 32, (int32_t)f.panel_width - 10,
             (int32_t)f.panel_height - 4, true);
  check(R(VOP_BIG, VOP_WIN2_DSP_INFO0) == (9u | 3u << 16), "cursor: off the bottom right, cut");
  /* Hidden. */
  vop_cursor(vop(VOP_BIG), &f, 0x02100000u, 128u, 32, 32, 10, 10, false);
  check((R(VOP_BIG, VOP_WIN2_CTRL0) & VOP_WIN2_AREA0_EN) == 0, "cursor: hidden, area off");
  vop_cursor(vop(VOP_BIG), &f, 0x02100000u, 128u, 32, 32, 5000, 10, true);
  check((R(VOP_BIG, VOP_WIN2_CTRL0) & VOP_WIN2_AREA0_EN) == 0, "cursor: wholly off the panel, off");
}

static void test_none(void)
{
  board_t     b;
  hal_video_t v;

  memset((void *)(uintptr_t)vop(VOP_BIG), 0, VOP_SIZE);
  memset((void *)(uintptr_t)vop(VOP_LITTLE), 0, VOP_SIZE);
  board_4g(&b);
  video_take(&b, 0x2A00000ull);
  check(HAL_VideoInfo(&v) == 0, "none: no display when U-Boot lit nothing");
  check(b.reserved == 0, "none: nothing reserved");
  check(HAL_VideoSetMode(1920, 1080, 32, NULL, &v) == 0, "none: no mode change");

  uboot_lit(VOP_BIG, 0xF7800000u);
  board_4g(&b);
  strcpy(b.bootargs, "cpus=6 novideo");
  video_take(&b, 0x2A00000ull);
  check(HAL_VideoInfo(&v) == 0, "novideo: left alone");
  check(R(VOP_BIG, VOP_WIN0_YRGB_MST) == 0xF7800000u, "novideo: VOP untouched");

  /* A 1 GB board: no room 256 MB below the top that is also 64 MB above the image. */
  board_4g(&b);
  b.bank[0].end = 0x10000000ull;
  video_take(&b, 0x2A00000ull);
  check(HAL_VideoInfo(&v) == 0, "small: no room, no display");
}

static void test_plane(void)
{
  vop_found_t      f;
  vop_plane_read_t r;

  uboot_lit(VOP_BIG, 0xF7800000u);
  W(VOP_BIG, VOP_WIN0_SCL_FACTOR, 0x10001000u);
  W(VOP_BIG, VOP_WIN0_CTRL1, 0x00000500u);
  W(VOP_BIG, VOP_WIN1_SRC_ALPHA, 0x69u);
  vop_probe(vop(VOP_BIG), &f);
  W(VOP_BIG, VOP_REG_CFG_DONE, 0);
  check(vop_plane_set(vop(VOP_BIG), &f, 0x30001000u, 4000u, 600u, 400u, 100, 50, false),
        "plane: a window on the panel taken");
  check(R(VOP_BIG, VOP_REG_CFG_DONE) == 0, "plane: no REG_CFG_DONE (the caller's)");
  check((R(VOP_BIG, VOP_WIN1_CTRL0) & (VOP_WIN_ENABLE | VOP_WIN_FORMAT_MASK | VOP_WIN_RB_SWAP)) ==
            (VOP_WIN_ENABLE | VOP_WIN_RB_SWAP), "plane: on, ARGB8888, red low (swap)");
  check(R(VOP_BIG, VOP_WIN1_YRGB_MST) == 0x30001000u, "plane: its pixels");
  check((R(VOP_BIG, VOP_WIN1_VIR) & 0x3FFFu) == 1000u, "plane: 1000 words a row");
  check(R(VOP_BIG, VOP_WIN1_ACT_INFO) == (599u | 399u << 16) &&
        R(VOP_BIG, VOP_WIN1_DSP_INFO) == (599u | 399u << 16), "plane: 600 by 400, unscaled");
  check(R(VOP_BIG, VOP_WIN1_DSP_ST) == ((80u + 100u) | (21u + 50u) << 16), "plane: placed");
  check(R(VOP_BIG, VOP_WIN1_SRC_ALPHA) == 0 && R(VOP_BIG, VOP_WIN1_DST_ALPHA) == 0, "plane: opaque");
  check(R(VOP_BIG, VOP_WIN1_SCL_FACTOR) == 0x10001000u && R(VOP_BIG, VOP_WIN1_CTRL1) == 0x500u,
        "plane: window 0's scale and CTRL1");
  vop_plane_read(vop(VOP_BIG), &f, &r);
  check(r.on && r.bus == 0x30001000u && r.pitch == 4000u && r.width == 600u && r.height == 400u &&
        r.x == 100 && r.y == 50 && r.src_alpha == 0, "plane: read back as set");
  check(!vop_plane_set(vop(VOP_BIG), &f, 0x30001000u, 4000u, 600u, 400u, 1400, 50, false),
        "plane: off the right refused");
  check(!vop_plane_set(vop(VOP_BIG), &f, 0x30001000u, 4000u, 600u, 400u, -1, 50, false),
        "plane: off the left refused");
  check(!vop_plane_set(vop(VOP_BIG), &f, 0xFFFFF000u, 4000u, 600u, 400u, 0, 0, false),
        "plane: above 4 GB refused");
  check(R(VOP_BIG, VOP_WIN1_YRGB_MST) == 0x30001000u, "plane: a refusal writes nothing");
  check(vop_plane_set(vop(VOP_BIG), &f, 0x30001000u, 4000u, 600u, 400u, 0, 0, true) &&
        (R(VOP_BIG, VOP_WIN1_CTRL0) & VOP_WIN_RB_SWAP) == 0, "plane: XRGB, no swap");
  vop_plane_off(vop(VOP_BIG));
  vop_plane_read(vop(VOP_BIG), &f, &r);
  check(!r.on, "plane: off");
}

/* Window 1 as an NV12 video picture (Doc.Plans.VideoDisplay stage 5):
 * the factors and modes worked by hand from Linux's sums (rockchip_drm_
 * vop.h scl_cal_scale, scl_get_vskiplines, scl_get_bili_dn_vskip). */
static void test_yuv(void)
{
  vop_found_t      f;
  vop_plane_read_t r;
  vop_yuv_t        v = { 0 };

  uboot_lit(VOP_BIG, 0xF7800000u);
  W(VOP_BIG, VOP_WIN0_SCL_FACTOR, 0x10001000u);
  W(VOP_BIG, VOP_WIN0_CTRL1, 0x00000500u);
  W(VOP_BIG, VOP_YUV2YUV_WIN, 0x2u);
  vop_probe(vop(VOP_BIG), &f);
  /* 1280 by 720 up to 1920 by 1080, BT.601 limited range. */
  v.ybus = 0x40000000u;
  v.cbus = 0x40000000u + 1280u * 720u;
  v.ypitch = v.cpitch = 1280u;
  v.src_w = 1280u;
  v.src_h = 720u;
  v.w = 1920u;
  v.h = 1080u;
  check(f.panel_width >= 1920u && f.panel_height >= 1080u, "yuv: a 1080p panel to test on");
  W(VOP_BIG, VOP_REG_CFG_DONE, 0);
  check(vop_yuv_set(vop(VOP_BIG), &f, &v), "yuv: 720p shown at 1080p taken");
  check(R(VOP_BIG, VOP_REG_CFG_DONE) == 0, "yuv: no REG_CFG_DONE (the caller's)");
  check((R(VOP_BIG, VOP_WIN1_CTRL0) & ((7u << 1) | (7u << 5) | 1u | VOP_WIN_RB_SWAP | (1u << 15))) ==
            (1u | 4u << 1 | 1u << 5), "yuv: on, YUV420SP, line buffer YUV 2560x8, no swaps");
  check(R(VOP_BIG, VOP_WIN1_CTRL1) == (0x00000500u | 0x45450000u),
        "yuv: CTRL1 bicubic up both ways, luma and chroma; window 0's other fields");
  check(R(VOP_BIG, VOP_WIN1_SCL_FACTOR) == (0xAA8Eu | 0xAA78u << 16), "yuv: luma factors");
  check(R(VOP_BIG, VOP_WIN1_SCL_FACTOR_CBR) == (0x552Du | 0x550Eu << 16), "yuv: chroma factors");
  check(R(VOP_BIG, VOP_WIN1_YRGB_MST) == 0x40000000u && R(VOP_BIG, VOP_WIN1_CBR_MST) == 0x400E1000u,
        "yuv: luma and chroma starts");
  check(R(VOP_BIG, VOP_WIN1_VIR) == (320u | 320u << 16), "yuv: 320 words a row each");
  check(R(VOP_BIG, VOP_WIN1_ACT_INFO) == (1279u | 719u << 16) &&
        R(VOP_BIG, VOP_WIN1_DSP_INFO) == (1919u | 1079u << 16), "yuv: source and shown sizes");
  check(R(VOP_BIG, VOP_YUV2YUV_WIN) == (0x2u | 1u << 9), "yuv: window 1's conversion on, window 0's kept");
  check(R(VOP_BIG, VOP_WIN1_YUV2YUV_Y2R) == 0x000004A8u &&
        R(VOP_BIG, VOP_WIN1_YUV2YUV_Y2R + 8u) == 0x1CBF1E6Fu &&
        R(VOP_BIG, VOP_WIN1_YUV2YUV_Y2R + 28u) == 0x002EB127u, "yuv: Linux's BT.601 table");
  vop_plane_read(vop(VOP_BIG), &f, &r);
  check(r.on && r.bus == 0x40000000u && r.cbus == 0x400E1000u && r.pitch == 1280u &&
        r.cpitch == 1280u && r.width == 1280u && r.height == 720u && r.dsp_width == 1920u &&
        r.dsp_height == 1080u && r.y2r && r.csc[7] == 0x002EB127u, "yuv: read back as set");
  /* 1080p down to 960 by 540, BT.709: two lines skipped down the luma. */
  v.ypitch = v.cpitch = 1920u;
  v.src_w = 1920u;
  v.src_h = 1080u;
  v.w = 960u;
  v.h = 540u;
  v.x = 100;
  v.y = 40;
  v.colour = VOP_CSC_BT709;
  check(vop_yuv_set(vop(VOP_BIG), &f, &v), "yuv: 1080p shown at 960x540 taken");
  check(R(VOP_BIG, VOP_WIN1_CTRL1) == (0x00000500u | 0x404A0020u),
        "yuv: CTRL1 luma down both ways with two lines skipped, chroma unscaled");
  check(R(VOP_BIG, VOP_WIN1_SCL_FACTOR) == (8194u | 4097u << 16) &&
        R(VOP_BIG, VOP_WIN1_SCL_FACTOR_CBR) == 0x10001000u, "yuv: factors down");
  check(R(VOP_BIG, VOP_WIN1_DSP_ST) == ((80u + 100u) | (21u + 40u) << 16), "yuv: placed");
  check(R(VOP_BIG, VOP_WIN1_YUV2YUV_Y2R + 4u) == 0x04A8072Cu, "yuv: BT.709's Cr to R");
  /* Refusals, nothing written. */
  v.w = 100u;
  check(!vop_yuv_set(vop(VOP_BIG), &f, &v), "yuv: more than eight times smaller refused");
  v.w = 960u;
  v.x = 1000;
  check(!vop_yuv_set(vop(VOP_BIG), &f, &v), "yuv: off the right refused");
  v.x = 0;
  v.src_w = 1919u;
  check(!vop_yuv_set(vop(VOP_BIG), &f, &v), "yuv: an odd width refused");
  check(R(VOP_BIG, VOP_WIN1_DSP_ST) == ((80u + 100u) | (21u + 40u) << 16), "yuv: refusals write nothing");
  /* An RGB window after it: conversion off, window 0's scaling again. */
  check(vop_plane_set(vop(VOP_BIG), &f, 0x30001000u, 4000u, 600u, 400u, 100, 50, false) &&
        R(VOP_BIG, VOP_YUV2YUV_WIN) == 0x2u && R(VOP_BIG, VOP_WIN1_SCL_FACTOR) == 0x10001000u &&
        R(VOP_BIG, VOP_WIN1_CTRL1) == 0x500u && R(VOP_BIG, VOP_WIN1_VIR) == 1000u,
        "yuv: an RGB window afterwards has none of it");
}

int main(void)
{
  void *area = calloc(1, RK_PERIPHERALS_SIZE);

  if (area == NULL)
    return 2;
  rk_peripherals = (uintptr_t)area;
  test_probe();
  test_can_show();
  test_show();
  test_take();
  test_none();
  test_cursor();
  test_plane();
  test_yuv();
  printf("voptest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
