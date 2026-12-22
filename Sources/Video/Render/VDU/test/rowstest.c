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

/* rowstest: the NEON rows (c.rowsv) against the C rows they replace,
 * through the module's own block copy, rectangle fills and sprite plots
 * (c.blockcopy, c.hline, c.vdu, c.putscaled), each job done twice on the
 * same random target, once with *VDUEngine Off and once On, and every
 * byte of the target compared, the padding past each row's pixels
 * included.  Targets of 1, 2, 4, 8, 16 and 32 bits a pixel in both
 * pixel orders; sprites of every depth, with no mask, a mask of a bit or
 * of a byte a pixel, through no table, a wide table or a palette, stored,
 * translucent or with an alpha channel, 1:1 and scaled, clipped by random
 * graphics windows.  The memory is in the shared space so that big jobs
 * are split into bands as on the board (rowsstubs.c runs the bands one
 * after another).  Then the module says how many jobs the NEON rows did,
 * so a run that never reached them cannot pass unseen.
 *
 *   rowstest [cases] [seed]
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

void     rv_target(void *pixels, unsigned width, unsigned height, unsigned depth,
                   unsigned order, unsigned pitch, int l, int t, int r, int b);
void     rv_engine(bool on, bool any_size);
void     rv_status(void);
void     rv_block(int x0, int y0, int x1, int y1, int tx, int ty, bool move);
void     rv_fill(int x0, int y0, int x1, int y1, uint32_t word);
void     rv_clear(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t colour);
unsigned rv_plot(const void *sprite, int x, int y, unsigned action, unsigned ttr_kind,
                 const uint32_t *words, const uint32_t *palette, unsigned mask,
                 const uint32_t *scale4);

/* The module's way out, as far as the test meets it: modlog_say's lines
 * (OS_ReadSysInfo 87, then OS_Write0) printed, everything else nothing
 * (faulttest.c has the same). */
typedef struct {
  int  errnum;
  char errmess[252];
} oserror_t;

static oserror_t last_error = { 0, "" };

oserror_t *_kernel_last_oserror(void);
oserror_t *_kernel_last_oserror(void)
{
  return &last_error;
}

oserror_t *_swix(int swi, unsigned regs, ...);
oserror_t *_swix(int swi, unsigned regs, ...)
{
  va_list ap;

  va_start(ap, regs);
  if ((swi & ~0x20000) == 0x02)           /* OS_Write0 */
    printf("%s\n", va_arg(ap, const char *));
  else if ((swi & ~0x20000) == 0x58) {     /* OS_ReadSysInfo 87: to the screen */
    (void)va_arg(ap, long);
    (void)va_arg(ap, const char *);
    *va_arg(ap, long *) = 1;
  }
  va_end(ap);
  return NULL;
}

#define ARENA      ((void *)0x90000000ul)  /* in the shared space (c.putscaled) */
#define ARENA_SIZE (64u << 20)

static uint64_t state;

static uint32_t rnd(void)
{
  state = state * 6364136223846793005ull + 1442695040888963407ull;
  return (uint32_t)(state >> 32);
}

static int range(int lo, int hi)            /* lo to hi inclusive */
{
  return lo + (int)(rnd() % (uint32_t)(hi - lo + 1));
}

static const unsigned depths[6] = { 1, 2, 4, 8, 16, 32 };

/* A sprite of w by h pixels at bpp, its rows from first_bit, with a mask
 * of mask kind (0 none, 2 a bit a pixel, 3 a byte); alpha for a RISC OS 5
 * 32-bit sprite with an alpha channel; sixteen as 1555 if k1555. */
static uint32_t make_sprite(uint8_t *at, unsigned w, unsigned h, unsigned bpp,
                            unsigned first_bit, unsigned mask, bool alpha, bool k1555)
{
  uint32_t  bits = first_bit + w * bpp, words = (bits + 31u) / 32u;
  uint32_t  row = words * 4u, mrow = mask == 3 ? (w + 3u) & ~3u : (w + 31u) / 32u * 4u;
  uint32_t  image = 44, msk = mask != 0 ? image + row * h : image;
  uint32_t  next = (mask != 0 ? msk + mrow * h : image + row * h);
  uint32_t *hdr = (uint32_t *)(void *)at;
  uint32_t  type;

  switch (bpp) {
    case 1:  type = 1; break;
    case 2:  type = 2; break;
    case 4:  type = 3; break;
    case 8:  type = 4; break;
    case 16: type = k1555 ? 5 : 10; break;
    default: type = 6; break;
  }
  hdr[0] = next;
  memcpy(at + 4, "rowstest\0\0\0\0", 12);
  hdr[4] = words - 1u;
  hdr[5] = h - 1u;
  hdr[6] = first_bit;
  hdr[7] = (bits - 1u) % 32u;
  hdr[8] = image;
  hdr[9] = msk;
  if (alpha || mask == 3)
    hdr[10] = (15u << 27) | (type << 20) | (alpha ? 0x8000u : 0u) | (mask == 3 ? 0x80000000u : 0u) | 1u;
  else
    hdr[10] = (type << 27) | (90u << 14) | (90u << 1) | 1u;
  for (uint32_t i = image; i < image + row * h; i++)
    at[i] = (uint8_t)rnd();
  if (alpha)                                /* alpha bytes of every kind, 0 and 255 often */
    for (uint32_t i = 0; i < row * h / 4u; i++) {
      uint32_t r = rnd() % 4u;

      at[image + i * 4u + 3u] = r == 0 ? 0 : r == 1 ? 255 : (uint8_t)rnd();
    }
  if (mask != 0)
    for (uint32_t y = 0; y < h; y++)
      for (uint32_t b = 0; b < mrow; b++) {
        uint32_t r = rnd() % 4u;
        uint8_t  v = r == 0 ? 0 : r == 1 ? 0xFF : (uint8_t)rnd();

        if (mask == 3 && r == 3)
          v = (uint8_t)(rnd() % 2u ? 0 : rnd());
        at[msk + y * mrow + b] = v;
      }
  return next;
}

int main(int argc, char **argv)
{
  unsigned  cases = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 20000u;
  uint8_t  *arena = mmap(ARENA, ARENA_SIZE, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  uint8_t  *a, *b, *spr;
  uint32_t *words, *palette;
  unsigned  failed = 0, kinds[4] = { 0, 0, 0, 0 }, errs = 0;

  state = argc > 2 ? strtoull(argv[2], NULL, 10) : 22122026u;
  if (arena == MAP_FAILED || arena != ARENA) {
    fprintf(stderr, "rowstest: no memory at %p\n", ARENA);
    return 1;
  }
  a = arena;
  b = arena + (16u << 20);
  spr = arena + (32u << 20);
  words = (uint32_t *)(void *)(arena + (48u << 20));
  palette = words + 256;

  for (unsigned n = 0; n < cases; n++) {
    unsigned op = rnd() % 8u;
    /* Half the plots onto 32 bits a pixel, where the NEON sprite rows are. */
    unsigned depth = op >= 3 && rnd() % 2u == 0 ? 32u : depths[rnd() % 6u], order = rnd() % 2u;
    unsigned width = (unsigned)range(1, rnd() % 4u == 0 ? 1100 : 300);
    unsigned height = (unsigned)range(1, rnd() % 4u == 0 ? 400 : 64);
    unsigned pitch = (width * depth + 31u) / 32u * 4u + 4u * (rnd() % 3u);
    /* The graphics window, inside the target as VDU 24 keeps it. */
    int      l = range(0, (int)width - 1), t = range(0, (int)height - 1);
    int      r = range(l, (int)width - 1), bt = range(t, (int)height - 1);
    size_t   bytes = (size_t)pitch * height;
    unsigned ea = 0, eb = 0;
    bool     any = rnd() % 2u == 0;     /* half the jobs NEON whatever their size */

    if (rnd() % 3u == 0) {                  /* often the whole target */
      l = 0;
      t = 0;
      r = (int)width - 1;
      bt = (int)height - 1;
    }
    for (size_t i = 0; i < bytes; i++)
      a[i] = (uint8_t)rnd();
    memcpy(b, a, bytes);
    for (unsigned i = 0; i < 512; i++)
      words[i] = rnd();

    if (getenv("ROWSTEST_V") != NULL)
      fprintf(stderr, "case %u op %u target %u by %u at %u, order %u pitch %u window %d %d %d %d\n",
              n, op, width, height, depth, order, pitch, l, t, r, bt);
    if (op <= 1) {                          /* block copy or move */
      int x0 = range(-10, (int)width + 10), x1 = range(-10, (int)width + 10);
      int y0 = range(-10, (int)height + 10), y1 = range(-10, (int)height + 10);
      int tx = range(-10, (int)width + 10), ty = range(-10, (int)height + 10);

      if (rnd() % 2u) {                      /* a scroll: by a little */
        tx = (x0 < x1 ? x0 : x1) + range(-3, 3);
        ty = (y0 > y1 ? y0 : y1) + range(-3, 3);
      }
      for (unsigned v = 0; v < 2; v++) {
        rv_engine(v == 1, any);
        rv_target(v == 0 ? a : b, width, height, depth, order, pitch, l, t, r, bt);
        rv_block(x0, y0, x1, y1, tx, ty, op == 1);
      }
      kinds[0]++;
    } else if (op == 2) {                   /* rectangle fill, and a clear */
      int      x0 = range(-10, (int)width + 10), x1 = range(-10, (int)width + 10);
      int      y0 = range(-10, (int)height + 10), y1 = range(-10, (int)height + 10);
      uint32_t word = rnd();
      unsigned cx = (unsigned)range(0, (int)width), cy = (unsigned)range(0, (int)height);
      unsigned cw = (unsigned)range(0, (int)width + 5), ch = (unsigned)range(0, (int)height + 5);

      for (unsigned v = 0; v < 2; v++) {
        rv_engine(v == 1, any);
        rv_target(v == 0 ? a : b, width, height, depth, order, pitch, l, t, r, bt);
        rv_fill(x0, y0, x1, y1, word);
        rv_clear(cx, cy, cw, ch, word);
      }
      kinds[1]++;
    } else {                                /* a sprite plot */
      unsigned bpp = depths[rnd() % 6u];
      unsigned sw = (unsigned)range(1, rnd() % 4u == 0 ? 700 : 120);
      unsigned sh = (unsigned)range(1, rnd() % 4u == 0 ? 300 : 40);
      unsigned first = bpp < 32 && rnd() % 4u == 0 ? (rnd() % (32u / bpp)) * bpp : 0;
      unsigned mask = rnd() % 3u == 0 ? 0 : rnd() % 3u == 0 ? 3 : 2;
      bool     alpha = bpp == 32 && rnd() % 3u == 0;
      bool     k1555 = bpp == 16 && rnd() % 2u;
      unsigned ttr = bpp <= 8 ? (rnd() % 3u == 0 ? 0 : rnd() % 2u ? 2 : 3) : 0;
      unsigned action = rnd() % 4u == 0 ? (unsigned)range(1, 255) << 8 : 0;
      int      x = range(-(int)sw, (int)width + 5), y = range(-(int)sh, (int)height + 5);
      uint32_t scales[5][4] = { { 1, 1, 1, 1 }, { 2, 2, 1, 1 }, { 1, 1, 2, 2 }, { 3, 2, 2, 3 },
                                { 4, 4, 4, 4 } };
      int      sc = rnd() % 3u == 0 ? (int)(rnd() % 5u) : -1;

      if (rnd() % 16u == 0)
        action |= rnd() % 8u;               /* a GCOL action too */
      if (mask == 3 && first != 0)
        first = 0;
      make_sprite(spr, sw, sh, bpp, first, mask, alpha, k1555);
      if (getenv("ROWSTEST_V") != NULL)
        fprintf(stderr, "  sprite %u by %u at %u first %u mask %u alpha %d ttr %u action &%X at %d %d scale %d\n",
                sw, sh, bpp, first, mask, alpha, ttr, action, x, y, sc);
      for (unsigned v = 0; v < 2; v++) {
        unsigned e;

        rv_engine(v == 1, any);
        rv_target(v == 0 ? a : b, width, height, depth, order, pitch, l, t, r, bt);
        e = rv_plot(spr, x, (int)height - 1 - y, action, ttr, words, palette, mask,
                    sc >= 0 ? scales[sc] : NULL);
        if (v == 0)
          ea = e;
        else
          eb = e;
      }
      if (ea != 0)
        errs++;
      kinds[2]++;
    }
    if (memcmp(a, b, bytes) != 0 || ea != eb) {
      size_t i = 0;

      while (i < bytes && a[i] == b[i])
        i++;
      if (failed < 10)
        printf("rowstest: case %u (op %u, target %u by %u at %u bpp, order %u, pitch %u): "
               "differs at byte %zu (row %zu): C &%02X, NEON &%02X; errors %u %u\n",
               n, op, width, height, depth, order, pitch, i, i / pitch,
               i < bytes ? a[i] : 0, i < bytes ? b[i] : 0, ea, eb);
      failed++;
    }
  }
  printf("rowstest: %u cases (%u block copies and moves, %u fills, %u plots of which %u "
         "refused alike), %u differ\n", cases, kinds[0], kinds[1], kinds[2], errs, failed);
  rv_engine(true, false);
  rv_status();
  return failed != 0;
}
