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

/* rowsvdu.c: rowstest's way into the module (rowstest.c), built with the
 * module's headers: a target of any depth and pixel order in memory the
 * test gives, and the module's own block copy, rectangle fill and sprite
 * plot on it, with *VDUEngine choosing the NEON rows or the C. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kernel.h"
#include "sprite.h"
#include "string.h"
#include "vdu.h"

/* c.sprite's, as faultvdu.c has them (c.sprite is not built in). */
unsigned sprite_bpp(const sprite_header_t *s, bool *known)
{
  unsigned type = SPRITE_TYPE(s->mode);

  if (type == SPRITE_TYPE_RISCOS5)
    type = SPRITE_TYPE5(s->mode);
  *known = true;
  switch (type) {
    case SPRITE_TYPE_1BPP:  return 1;
    case SPRITE_TYPE_2BPP:  return 2;
    case SPRITE_TYPE_4BPP:  return 4;
    case SPRITE_TYPE_8BPP:  return 8;
    case SPRITE_TYPE_16BPP: return 16;
    case SPRITE_TYPE_64K:   return 16;
    case SPRITE_TYPE_32BPP: return 32;
    default: break;
  }
  *known = false;
  return 0;
}

unsigned sprite_pixels_wide(const sprite_header_t *s, unsigned depth)
{
  return ((s->width + 1u) * 32u - s->first_bit - (31u - s->last_bit)) / depth;
}

mask_kind_t sprite_mask_kind(const sprite_header_t *s)
{
  if (s->mask == s->image)
    return MASK_NONE;
  return SPRITE_WIDE(s->mode) ? MASK_8BPP : MASK_1BPP;
}

unsigned sprite_mask_row_bytes(const sprite_header_t *s, unsigned depth)
{
  if (SPRITE_WIDE(s->mode))
    return (sprite_pixels_wide(s, depth) + 3u) & ~3u;
  return ((sprite_pixels_wide(s, depth) + 31u) / 32u) * 4u;
}

static workspace_t target;

/* A target of width by height pixels at depth bits, red at the top if
 * order, its rows pitch bytes apart from the top down; the graphics
 * window l, t, r, b (pixels, y down). */
void rv_target(void *pixels, unsigned width, unsigned height, unsigned depth, unsigned order,
               unsigned pitch, int l, int t, int r, int b)
{
  memset(&target, 0, sizeof target);
  target.ready = true;
  target.s.base = pixels;
  target.s.width = width;
  target.s.height = height;
  target.s.depth = depth;
  target.s.order = order;
  target.s.pitch = pitch;
  target.s.step = (int32_t)pitch;
  target.s.size = pitch * height;
  target.s.own_eig = true;                /* OS units are pixels */
  target.graphics.left = l;
  target.graphics.top = t;
  target.graphics.right = r;
  target.graphics.bottom = b;
  for (unsigned k = 0; k < 8; k++) {
    target.bg_store.row[k].ora = 0xFFFFFFFFu;  /* a store of 0x5A5A5A5A */
    target.bg_store.row[k].eor = ~0x5A5A5A5Au;
  }
}

void rv_engine(bool on, bool any_size)
{
  vdu_rowsv_set(on, any_size);
}

void rv_status(void)
{
  (void)vdu_rowsv_command("", 0);
}

/* OS_Plot 189 or 190's block copy or move, in pixels with y down. */
void rv_block(int x0, int y0, int x1, int y1, int tx, int ty, bool move)
{
  vdu_block_copy(&target, x0, y0, x1, y1, tx, ty, move);
}

/* A rectangle fill in a store of the colour word (replicated across a
 * word as SetCol60 makes it), y down. */
void rv_fill(int x0, int y0, int x1, int y1, uint32_t word)
{
  ecf_t e;

  for (unsigned k = 0; k < 8; k++) {
    e.row[k].ora = 0xFFFFFFFFu;
    e.row[k].eor = ~word;
  }
  vdu_fill_rect(&target, x0, y0, x1, y1, &e);
}

/* vdu_fill, the clears' fill. */
void rv_clear(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t colour)
{
  vdu_fill(&target.s, x, y, w, h, colour);
}

/* OS_SpriteOp 52's plot at (x, y), bottom left, OS units = pixels with y
 * up: ttr kind 0 none, 2 wide, 3 palette (as ttr_kind_t). */
unsigned rv_plot(const void *sprite, int x, int y, unsigned action, unsigned ttr_kind,
                 const uint32_t *words, const uint32_t *palette, unsigned mask,
                 const uint32_t *scale4)
{
  ttr_t            ttr = { (ttr_kind_t)ttr_kind, NULL, words, palette, K_FROM_32_BGR };
  scale_t          sc;
  _kernel_oserror *e;

  if (scale4 != NULL) {
    sc.xmul = scale4[0];
    sc.ymul = scale4[1];
    sc.xdiv = scale4[2];
    sc.ydiv = scale4[3];
  }
  e = sprite_put_scaled(&target, sprite, x, y, action, scale4 != NULL ? &sc : NULL,
                        ttr_kind != 0 ? &ttr : NULL, (mask_kind_t)mask);
  return e == NULL ? 0u : (unsigned)e->errnum;
}
