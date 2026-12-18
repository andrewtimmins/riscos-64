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
/* faultvdu.c: faulttest's half that sees the module's own headers
 * (KernelLib's, freestanding), beside c.vdu and c.putscaled as they are
 * built for the module.  faulttest.c, with the host's headers, drives it. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kernel.h"
#include "sprite.h"
#include "string.h"
#include "vdu.h"

_kernel_oserror *vdu_init(const char *cmd_tail, int podule_base, void *pw);

/* --- what c.putscaled asks c.sprite, for the sprites made here ------------ */

/* The type field's depths (h.sprite); the test makes only new-format
 * sprites with one-bit masks. */
unsigned sprite_bpp(const sprite_header_t *s, bool *known)
{
  static const unsigned depth[16] = { 0, 1, 2, 4, 8, 16, 32 };

  *known = depth[SPRITE_TYPE(s->mode)] != 0;
  return depth[SPRITE_TYPE(s->mode)];
}

unsigned sprite_pixels_wide(const sprite_header_t *s, unsigned depth)
{
  return ((s->width + 1u) * 32u - s->first_bit - (31u - s->last_bit)) / depth;
}

mask_kind_t sprite_mask_kind(const sprite_header_t *s)
{
  return s->mask == s->image ? MASK_NONE : MASK_1BPP;
}

unsigned sprite_mask_row_bytes(const sprite_header_t *s, unsigned depth)
{
  return ((sprite_pixels_wide(s, depth) + 31u) / 32u) * 4u;
}

/* --- the plot ------------------------------------------------------------- */

static workspace_t screen;
static uint32_t    words[256];

/* A 32 bpp screen of 64 by 64 at pixels, the graphics window the whole
 * of it. */
void fv_screen(uint32_t *pixels)
{
  memset(&screen, 0, sizeof screen);
  screen.ready = true;
  screen.s.base = (uint8_t *)pixels;
  screen.s.width = 64;
  screen.s.height = 64;
  screen.s.depth = 32;
  screen.s.pitch = 64 * 4;
  screen.s.step = 64 * 4;
  screen.s.own_eig = true;                /* OS units are pixels */
  screen.graphics.left = 0;
  screen.graphics.top = 0;
  screen.graphics.right = 63;
  screen.graphics.bottom = 63;
  for (unsigned i = 0; i < 256; i++)
    words[i] = 0xFF000000u | i;
}

/* An 8 bpp sprite of 16 by 16 with a one-bit mask, at s, in bytes
 * bytes: its header honest, then each of its fields as the caller sets
 * them.  Its size is what it says. */
uint32_t fv_sprite_bytes(void)
{
  return 44u + 16u * 16u + 16u * 4u;
}

void fv_sprite(void *at)
{
  sprite_header_t *s = at;
  uint8_t         *p = (uint8_t *)at;

  memset(at, 0, fv_sprite_bytes());
  s->next = fv_sprite_bytes();
  memcpy(s->name, "test", 4);
  s->width = 3;                           /* 16 pixels of 8 bits: 4 words */
  s->height = 15;
  s->first_bit = 0;
  s->last_bit = 31;
  s->image = 44;
  s->mask = 44 + 16 * 16;
  s->mode = (4u << 27) | (90u << 14) | (90u << 1) | 1u;
  for (unsigned i = 0; i < 16 * 16; i++)
    p[44 + i] = (uint8_t)i;
  for (unsigned i = 0; i < 16 * 4; i++)
    p[44 + 16 * 16 + i] = 0xFF;          /* every pixel solid */
}

void fv_set_height(void *at, uint32_t height)
{
  ((sprite_header_t *)at)->height = height;
}

void fv_set_width(void *at, uint32_t width)
{
  ((sprite_header_t *)at)->width = width;
}

void fv_set_next(void *at, uint32_t next)
{
  ((sprite_header_t *)at)->next = next;
}

/* Plotted through a wide table, as the fault's simple_T_WIDE_32_1:
 * 0 if done, else the error's number. */
unsigned fv_plot(const void *at)
{
  ttr_t            ttr = { TTR_WIDE, NULL, words, NULL, K_FROM_32_BGR };
  _kernel_oserror *e = sprite_put_scaled(&screen, at, 8, 8, 0, NULL, &ttr, MASK_1BPP);

  return e == NULL ? 0u : (unsigned)e->errnum;
}

unsigned fv_plot_mask(const void *at)
{
  _kernel_oserror *e = sprite_kernel_plot_mask(&screen, at, 8, 8);

  return e == NULL ? 0u : (unsigned)e->errnum;
}

/* --- the lock and a start after a fault ----------------------------------- */

static void *private_word;

unsigned fv_init(void)
{
  _kernel_oserror *e = vdu_init("", 0, &private_word);

  return e == NULL ? 0u : (unsigned)e->errnum;
}

void fv_lock(void)
{
  vdu_lock();
}

void fv_unlock(void)
{
  vdu_unlock();
}

bool fv_trylock(void)
{
  return vdu_trylock();
}
