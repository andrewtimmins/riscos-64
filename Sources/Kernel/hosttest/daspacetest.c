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

/* c.daspace on the host: the Pinebook's boot of 24/11/2026 16:38 replayed
 * (tmpfs, the font cache, PCI, a Panfrost pool asked for by halving from
 * 768 MB, the SD card's DMA, a RAM disc), then the Wimp's window buffers
 * and sprite pool, which then found no room and the desktop ended; and
 * the plain rules: lowest fit, gaps, the headroom only for large areas. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "daspace.h"

#define MB (1ull << 20)
#define LO 0xB0000000ull
#define HI 0x100000000ull

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static dynamic_area_t *areas;

/* As c.dynamicarea: placed, then linked in by base.  0 if no room. */
static dynamic_area_t *make(uint64_t max)
{
  uint64_t         base = da_place(areas, LO, HI, max);
  dynamic_area_t  *a, **p = &areas;

  if (base == 0)
    return NULL;
  a = calloc(1, sizeof *a);
  a->base = base;
  a->max = max;
  while (*p != NULL && (*p)->base < base)
    p = &(*p)->next;
  a->next = *p;
  *p = a;
  return a;
}

static void removed(dynamic_area_t *a)
{
  dynamic_area_t **p = &areas;
  while (*p != a)
    p = &(*p)->next;
  *p = a->next;
  free(a);
}

/* Panfrost's pool (Video.HWSupport.Panfrost c.mem): halved until it fits,
 * down to 32 MB. */
static uint64_t halving(uint64_t most, uint64_t least)
{
  for (uint64_t size = most; size >= least; size /= 2)
    if (make(size) != NULL)
      return size;
  return 0;
}

static void test_boot(void)
{
  uint64_t free, largest, pool, buffers, sprites;

  check(make(512 * MB) != NULL, "tmpfs, 512 MB");
  check(make(32 * MB) != NULL, "the font cache, 32 MB");
  check(make(32 * MB) != NULL, "PCI shared memory, 32 MB");
  pool = halving(768 * MB, 32 * MB);
  check(pool == 384 * MB, "the Panfrost pool is halved to 384 MB, not 640 or 768");
  check(make(1028 * 1024) != NULL, "the SD card's DMA");
  check(make(4 * MB) != NULL, "a RAM disc");
  da_space(areas, LO, HI, &free, &largest);
  printf("daspacetest: after the boot's areas, %llu MB free, the largest run %llu MB\n",
         (unsigned long long)(free / MB), (unsigned long long)(largest / MB));
  buffers = halving(96 * MB, 16 * MB);
  sprites = halving(16 * MB, 1 * MB);
  check(buffers == 96 * MB, "the Wimp's window buffers get their 96 MB");
  check(sprites == 16 * MB, "and its sprite pool its 16 MB");
  check(make(8 * MB) != NULL, "a program's small area still fits");
}

static void test_rules(void)
{
  dynamic_area_t *a, *b, *c;
  uint64_t        free, largest;

  while (areas != NULL)
    removed(areas);
  a = make(16 * MB);
  b = make(16 * MB);
  c = make(16 * MB);
  check(a->base == LO && b->base == LO + 16 * MB && c->base == LO + 32 * MB, "lowest first");
  removed(b);
  b = make(8 * MB);
  check(b != NULL && b->base == LO + 16 * MB, "a gap is used");
  da_space(areas, LO, HI, &free, &largest);
  check(free == 1280 * MB - 40 * MB && largest == 1280 * MB - 48 * MB, "free and largest");
  check(make(1280 * MB) == NULL, "more than the space: no");
  check(make(1100 * MB) == NULL, "a large area that would leave under 192 MB: no");
  check(make(1280 * MB - 40 * MB - 192 * MB) != NULL, "one that leaves exactly 192 MB: yes");
  check(make(100 * MB) == NULL, "then no further large area");
  check(make(60 * MB) != NULL, "but a smaller one may use the headroom");
  check(da_place(areas, LO, HI, 0) == 0, "nothing for nothing");
}

int main(void)
{
  test_boot();
  test_rules();
  printf("daspacetest: %u checks, %u failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
