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

/* rgatest: c.rgacmd's words decoded field by field (h.rga's layout) and
 * run by a model of the RGA over host memory at a pretend physical base. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rga.h"

static int checks, failed;
static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAIL: %s\n", what);
  }
}

#define BASE 0x10000000u
static uint32_t mem[256 * 256 * 2];

static uint32_t *ptr(uint32_t phys)
{
  return &mem[(phys - BASE) / 4u];
}

/* The model: render (fill or bitblt), the source and destination as the
 * words say, a nearest-sample scale by the sizes. */
static void model(const rga_cmd_t *c)
{
  uint32_t mode = c->w[RGA_MODE_CTRL] & 7u;
  uint32_t dw = (c->w[RGA_DST_ACT] & 0xFFFu) + 1u, dh = ((c->w[RGA_DST_ACT] >> 16) & 0xFFFu) + 1u;
  uint32_t dstride = (c->w[RGA_DST_VIR] & 0x7FFFu) * 4u;
  uint32_t *d = ptr(c->w[RGA_DST_BASE]);

  if (mode == RGA_RENDER_FILL) {
    for (uint32_t y = 0; y < dh; y++)
      for (uint32_t x = 0; x < dw; x++)
        d[y * dstride / 4u + x] = c->w[RGA_SRC_FG];
    return;
  }
  {
    uint32_t sw = (c->w[RGA_SRC_ACT] & 0x1FFFu) + 1u, sh = ((c->w[RGA_SRC_ACT] >> 16) & 0x1FFFu) + 1u;
    uint32_t sstride = (c->w[RGA_SRC_VIR] & 0x7FFFu) * 4u, swap = (c->w[RGA_SRC_INFO] >> 4) & 7u;
    uint32_t *s = ptr(c->w[RGA_SRC_BASE]);
    for (uint32_t y = 0; y < dh; y++)
      for (uint32_t x = 0; x < dw; x++) {
        uint32_t px = s[(y * sh / dh) * sstride / 4u + x * sw / dw];
        if (swap & RGA_SWAP_RB)
          px = (px & 0xFF00FF00u) | ((px & 0xFFu) << 16) | ((px >> 16) & 0xFFu);
        d[y * dstride / 4u + x] = px;
      }
  }
}

int main(void)
{
  rga_cmd_t c;
  rga_pic_t a = { BASE, 256 * 4u }, b = { BASE + 256u * 256u * 4u, 256 * 4u };
  unsigned  m;

  /* Fill: the words. */
  rga_cmd_fill(&c, b, 10, 20, 30, 40, 0x00332211u, false);
  check((c.w[RGA_MODE_CTRL] & 7u) == RGA_RENDER_FILL, "fill: render mode 2");
  check(c.w[RGA_SRC_FG] == 0x00332211u, "fill: the colour as given");
  check(c.w[RGA_DST_BASE] == b.phys + 20u * 1024u + 40u, "fill: the destination's top left");
  check(c.w[RGA_DST_VIR] == 256u, "fill: the stride in words");
  check(c.w[RGA_DST_ACT] == (29u | 39u << 16), "fill: the size less 1");
  check(c.w[RGA_MMU_CTRL1] == 0, "fill: no MMU (physical addresses)");
  check((c.w[RGA_DST_INFO] & 0xFu) == RGA_FMT_ABGR8888, "fill: ABGR8888 (&AABBGGRR)");
  rga_cmd_fill(&c, b, 0, 0, 1, 1, 0x00332211u, true);
  check(c.w[RGA_SRC_FG] == 0x00112233u, "fill: the colour swapped when asked");

  /* Fill: run. */
  memset(mem, 0, sizeof mem);
  rga_cmd_fill(&c, b, 8, 8, 4, 3, 0x00ABCDEFu, false);
  model(&c);
  check(ptr(b.phys)[8 * 256 + 8] == 0x00ABCDEFu && ptr(b.phys)[10 * 256 + 11] == 0x00ABCDEFu,
        "fill model: inside filled");
  check(ptr(b.phys)[11 * 256 + 8] == 0 && ptr(b.phys)[8 * 256 + 12] == 0 &&
        ptr(b.phys)[7 * 256 + 8] == 0, "fill model: outside untouched");

  /* Copy: the words. */
  rga_cmd_blit(&c, a, 4, 5, 16, 8, b, 20, 30, 16, 8, false, NULL);
  check((c.w[RGA_MODE_CTRL] & 7u) == RGA_RENDER_BITBLT && ((c.w[RGA_MODE_CTRL] >> 3) & 1u) == 0,
        "copy: bitblt, source to destination");
  check(c.w[RGA_SRC_BASE] == a.phys + 5u * 1024u + 16u, "copy: the source's top left");
  check((c.w[RGA_SRC_VIR] & 0x7FFFu) == 256u && ((c.w[RGA_SRC_VIR] >> 16) & 0x3FFu) == 256u,
        "copy: source vir width and stride in words");
  check(c.w[RGA_SRC_ACT] == (15u | 7u << 16), "copy: source size less 1");
  check(c.w[RGA_SRC_XFACTOR] == 0 && c.w[RGA_SRC_YFACTOR] == 0 &&
        ((c.w[RGA_SRC_INFO] >> 14) & 0xFu) == 0, "copy: no scaling");
  check(c.w[RGA_ALPHA0] == 0 && c.w[RGA_ALPHA1] == 0, "copy: no blend");

  /* Copy: run, with and without the swap. */
  for (unsigned i = 0; i < 256u * 256u; i++)
    ptr(a.phys)[i] = 0x00010203u * (i & 0x3Fu) + 0x00100000u;
  memset(ptr(b.phys), 0, 256u * 256u * 4u);
  rga_cmd_blit(&c, a, 4, 5, 16, 8, b, 20, 30, 16, 8, false, NULL);
  model(&c);
  check(ptr(b.phys)[30 * 256 + 20] == ptr(a.phys)[5 * 256 + 4] &&
        ptr(b.phys)[37 * 256 + 35] == ptr(a.phys)[12 * 256 + 19], "copy model: corners copied");
  rga_cmd_blit(&c, a, 0, 0, 1, 1, b, 0, 0, 1, 1, true, NULL);
  check(((c.w[RGA_SRC_INFO] >> 4) & 7u) == RGA_SWAP_RB, "copy: red/blue swap asked");
  model(&c);
  {
    uint32_t s = ptr(a.phys)[0];
    check(ptr(b.phys)[0] == ((s & 0xFF00FF00u) | ((s & 0xFFu) << 16) | ((s >> 16) & 0xFFu)),
          "copy model: red and blue exchanged");
  }

  /* Scale: factors as Linux's rga_get_scaling. */
  check(rga_factor(100, 200, &m) == (99u << 16) / 199u && m == RGA_HSCL_UP, "factor: 2x up");
  check(rga_factor(200, 100, &m) == ((100u << 16) / 200u) + 1u && m == RGA_HSCL_DOWN,
        "factor: 2x down, plus 1");
  check(rga_factor(64, 64, &m) == 0 && m == 0, "factor: same size, none");
  rga_cmd_blit(&c, a, 0, 0, 32, 32, b, 0, 0, 16, 16, false, NULL);
  check(((c.w[RGA_SRC_INFO] >> 14) & 3u) == RGA_HSCL_DOWN && ((c.w[RGA_SRC_INFO] >> 16) & 3u) == RGA_HSCL_DOWN,
        "scale: down in both");
  check((c.w[RGA_SRC_XFACTOR] & 0xFFFFu) == 0x8001u && (c.w[RGA_SRC_XFACTOR] >> 16) == 0,
        "scale: the down factor in the low half");
  rga_cmd_blit(&c, a, 0, 0, 16, 16, b, 0, 0, 32, 32, false, NULL);
  check((c.w[RGA_SRC_XFACTOR] >> 16) == (15u << 16) / 31u && (c.w[RGA_SRC_XFACTOR] & 0xFFFFu) == 0,
        "scale: the up factor in the high half");
  memset(ptr(b.phys), 0, 256u * 256u * 4u);
  model(&c);
  check(ptr(b.phys)[31 * 256 + 31] == ptr(a.phys)[15 * 256 + 15], "scale model: corner to corner");

  /* Blends: every candidate differs, and carries the global alpha. */
  {
    rga_blend_t bl[RGA_BLEND_CANDIDATES];
    int         distinct = 1;
    for (unsigned n = 0; n < RGA_BLEND_CANDIDATES; n++) {
      rga_blend_candidate(n, 0x80u, true, &bl[n]);
      for (unsigned k = 0; k < n; k++)
        if (bl[k].alpha1 == bl[n].alpha1 && bl[k].bitblt == bl[n].bitblt)
          distinct = 0;
    }
    check(distinct, "blend: the candidates are all different");
    check(((bl[0].alpha0 >> 4) & 0xFFu) == 0x80u && (bl[0].alpha0 & 1u) == 1u,
          "blend: global alpha in src_fading, rop enabled");
    rga_cmd_blit(&c, a, 0, 0, 8, 8, b, 2, 3, 8, 8, false, &bl[1]);
    check(((c.w[RGA_MODE_CTRL] >> 3) & 1u) == 1u && c.w[RGA_SRC1_BASE] == c.w[RGA_DST_BASE] &&
          c.w[RGA_ALPHA1] == bl[1].alpha1, "blend: src1 is the destination, alpha registers set");
    rga_blend_candidate(2, 0xFFu, false, &bl[2]);
    check(((bl[2].alpha1 >> 12) & 3u) == 0u, "blend: no source alpha means global blend mode");
  }

  printf("rgatest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
