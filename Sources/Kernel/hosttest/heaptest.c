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

/* c.heap and c.slab on the host, as c.area puts them together for the
 * system heap: blocks of up to SLAB_LARGEST from slabs whose chunks are
 * heap blocks, larger ones from the heap.
 *
 *   - the slabs' size classes, alignment, and that no two blocks overlap
 *     and nothing written to one reaches another, over a random churn
 *     checked against a shadow;
 *   - a double free and a wrong pointer are refused and change nothing;
 *   - the wedge of 24/11/2026: many small records claimed then freed
 *     newest first (the page cache's list, freed by rm), timed on the
 *     heap alone (it grows as the square of the count) and as the system
 *     heap now does it;
 *   - a million claims and frees of mixed sizes, with the slowest one;
 *   - a program's heap whose descriptor is 16 bytes before a page it has
 *     not touched, its last byte pages further on: OS_Heap 0 pages in
 *     what heap_init looks at and succeeds (06/12/2026, !PhoneLink's
 *     "Templates: failed": the entry paged in 16 bytes, heap_init looked
 *     at 24, and the page after was never brought in). */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "heap.h"
#include "hostpages.h"
#include "slab.h"
#include "swi.h"
#include "swihandlers.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* --- The system heap, as c.area makes it --------------------------------- */

#define HEAP_BYTES (256u << 20)

static void            *hpd;
static slab_allocator_t slabs;
static slab_t         **owner;

static void *chunk_get(void *ctx)
{
  void *c;
  (void)ctx;
  return heap_get_aligned(hpd, SLAB_CHUNK, SLAB_CHUNK, 0, (uintptr_t)hpd, &c) == NULL ? c : NULL;
}

static void chunk_put(void *ctx, void *c)
{
  (void)ctx;
  check(heap_free(hpd, c) == NULL, "a slab's chunk goes back to the heap");
}

static void fresh(void)
{
  if (hpd == NULL) {
    hpd = aligned_alloc(SLAB_CHUNK, HEAP_BYTES);
    owner = calloc(HEAP_BYTES / SLAB_CHUNK, sizeof *owner);
  }
  memset(owner, 0, HEAP_BYTES / SLAB_CHUNK * sizeof *owner);
  check(heap_init(hpd, HEAP_BYTES) == NULL, "heap made");
  slab_init(&slabs, (uintptr_t)hpd, HEAP_BYTES, owner, chunk_get, chunk_put, NULL);
}

static void *sys_claim(uint64_t size)
{
  void *b;
  if (size <= SLAB_LARGEST)
    return slab_claim(&slabs, size);
  return heap_get(hpd, (int64_t)size, &b) == NULL ? b : NULL;
}

static int sys_free(void *b)
{
  int r = slab_free(&slabs, b);
  if (r != 0)
    return r;
  return heap_free(hpd, b) == NULL ? 1 : -1;
}

/* --- Size classes --------------------------------------------------------- */

static void test_classes(void)
{
  uint32_t last = 0;
  bool     ok = true;

  for (uint64_t s = 1; s <= SLAB_LARGEST; s++) {
    uint32_t c = slab_class_size(s);
    if (c < s || c % 16 != 0 || c < last || c > s + s / 4 + 16)
      ok = false;
    last = c;
  }
  check(ok, "every size gets a class at least as large, a multiple of 16, within a quarter");
  check(slab_class_size(SLAB_LARGEST) == SLAB_LARGEST, "the largest class is SLAB_LARGEST");
  check(slab_class_size(SLAB_LARGEST + 1) == 0, "larger is not a slab's");
  check(slab_class_size(16) == 16 && slab_class_size(17) == 32 && slab_class_size(129) == 160,
        "classes 16, 32, 160");
}

/* --- Churn against a shadow ---------------------------------------------- */

#define LIVE 20000u

typedef struct {
  uint8_t *p;
  uint32_t size;
  uint8_t  fill;
} live_t;

static uint64_t rng = 88172645463325252ull;

static uint64_t next_random(void)
{
  rng ^= rng << 13;
  rng ^= rng >> 7;
  rng ^= rng << 17;
  return rng;
}

/* Mostly small, as the kernel's records are; now and then large. */
static uint32_t random_size(void)
{
  uint64_t r = next_random() % 1000;
  if (r < 700)
    return 1 + (uint32_t)(next_random() % 128);
  if (r < 950)
    return 1 + (uint32_t)(next_random() % 1024);
  if (r < 995)
    return 1 + (uint32_t)(next_random() % SLAB_LARGEST);
  return SLAB_LARGEST + 1 + (uint32_t)(next_random() % 60000);
}

static bool intact(const live_t *l)
{
  for (uint32_t i = 0; i < l->size; i++)
    if (l->p[i] != l->fill)
      return false;
  return true;
}

static void test_churn(void)
{
  static live_t live[LIVE];
  bool          aligned = true, kept = true, freed = true, got = true;

  fresh();
  memset(live, 0, sizeof live);
  for (unsigned step = 0; step < 400000; step++) {
    live_t *l = &live[next_random() % LIVE];
    if (l->p != NULL) {
      if (!intact(l))
        kept = false;
      if (sys_free(l->p) != 1)
        freed = false;
      l->p = NULL;
    } else {
      l->size = random_size();
      l->fill = (uint8_t)next_random();
      l->p = sys_claim(l->size);
      if (l->p == NULL) {
        got = false;
        continue;
      }
      if (((uintptr_t)l->p & 15) != 0)
        aligned = false;
      memset(l->p, l->fill, l->size);
    }
  }
  for (unsigned i = 0; i < LIVE; i++)
    if (live[i].p != NULL) {
      if (!intact(&live[i]))
        kept = false;
      if (sys_free(live[i].p) != 1)
        freed = false;
      live[i].p = NULL;
    }
  check(got, "churn: every claim given");
  check(aligned, "churn: every block 16-byte aligned");
  check(kept, "churn: no block overwritten by another");
  check(freed, "churn: every block freed");
  {
    uint64_t chunks, blocks, bytes, largest, total;
    slab_totals(&slabs, &chunks, &blocks, &bytes);
    check(blocks == 0 && bytes == 0, "churn: nothing left in use");
    check(chunks <= SLAB_CLASSES, "churn: only one empty slab kept for each class");
    check(heap_describe(hpd, &largest, &total) == NULL, "churn: the heap is still sound");
  }
}

static void test_refusals(void)
{
  uint64_t chunks, blocks, bytes;
  uint8_t *a, *b;

  fresh();
  a = sys_claim(40);
  b = sys_claim(40);
  check(a != NULL && b != NULL && a != b, "two blocks");
  check(sys_free(a) == 1, "freed");
  check(slab_free(&slabs, a) == -1, "a double free is refused");
  check(slab_free(&slabs, b + 8) == -1, "a pointer into a block is refused");
  slab_totals(&slabs, &chunks, &blocks, &bytes);
  check(blocks == 1, "and neither changed anything");
  check(sys_free(b) == 1, "the other freed");
  check(slab_free(&slabs, (char *)hpd + HEAP_BYTES + 64) == 0, "outside the range is not a slab's");
}

/* --- The wedge: records freed newest first ------------------------------- */

#define RECORD 32u   /* a cached_page_t */

static double heap_only_lifo(unsigned n)
{
  void **p = malloc(n * sizeof *p);
  double t;

  check(heap_init(hpd, HEAP_BYTES) == NULL, "heap made");
  for (unsigned i = 0; i < n; i++)
    (void)heap_get(hpd, RECORD, &p[i]);
  t = now();
  for (unsigned i = n; i-- > 0;)
    (void)heap_free(hpd, p[i]);
  t = now() - t;
  free(p);
  return t;
}

static double slabs_lifo(unsigned n)
{
  void **p = malloc(n * sizeof *p);
  double t;
  bool   ok = true;

  fresh();
  for (unsigned i = 0; i < n; i++)
    if ((p[i] = sys_claim(RECORD)) == NULL)
      ok = false;
  t = now();
  for (unsigned i = n; i-- > 0;)
    if (sys_free(p[i]) != 1)
      ok = false;
  t = now() - t;
  check(ok, "records claimed and freed through the slabs");
  free(p);
  return t;
}

static void test_wedge(void)
{
  unsigned counts[] = { 10000, 20000, 40000 };
  double   h[3], s;

  for (unsigned i = 0; i < 3; i++)
    h[i] = heap_only_lifo(counts[i]);
  printf("heaptest: heap alone, %u/%u/%u records freed newest first: %.3f/%.3f/%.3f s\n",
         counts[0], counts[1], counts[2], h[0], h[1], h[2]);
  s = slabs_lifo(200000);
  printf("heaptest: slabs, 200000 records freed newest first: %.4f s (%.0f ns each)\n", s,
         s / 200000 * 1e9);
  check(h[2] > h[1] * 2.5, "the heap alone grows faster than the count (the wedge)");
  check(s < 0.5, "the slabs free 200000 records in under half a second");
}

/* --- A million, mixed ---------------------------------------------------- */

static void test_million(void)
{
  static void *live[LIVE];
  double       start, worst = 0, total;

  fresh();
  memset(live, 0, sizeof live);
  start = now();
  for (unsigned step = 0; step < 1000000; step++) {
    void **l = &live[next_random() % LIVE];
    double t0 = (step & 15) == 0 ? now() : 0, t1;
    if (*l != NULL) {
      (void)sys_free(*l);
      *l = NULL;
    } else
      *l = sys_claim(random_size());
    if (t0 != 0 && (t1 = now() - t0) > worst)
      worst = t1;
  }
  total = now() - start;
  for (unsigned i = 0; i < LIVE; i++)
    if (live[i] != NULL)
      (void)sys_free(live[i]);
  printf("heaptest: 1000000 mixed claims and frees, %u live: %.3f s, slowest sampled %.1f us\n",
         LIVE, total, worst * 1e6);
  check(total < 2.0, "a million mixed claims and frees in under 2 s");
  check(worst < 0.002, "none of them over 2 ms");
}

/* --- A program's descriptor at a page's edge ------------------------------ */

host_pages_t *host_pages;

static _Alignas(4096) uint8_t prog_memory[4 * 4096];

/* OS_Heap from a program (EL0) with the registers given; its error. */
static const os_error_t *program_heap(uint64_t reason, uint8_t *hpd, uint64_t r2, uint64_t r3)
{
  uint64_t          r[10] = { reason, (uint64_t)(uintptr_t)hpd, r2, r3 };
  exception_frame_t frame = { 0, 0 };     /* SPSR EL0t */
  swi_t             s = { &frame, r };

  return swi_heap(&s);
}

static void test_descriptor_at_page_edge(void)
{
  host_pages_t pages;
  uint8_t     *hpd = prog_memory + 4096 - 16;
  uint64_t     largest = 0;

  memset(&pages, 0, sizeof pages);
  pages.base = (uintptr_t)prog_memory;
  pages.pages = 4;
  host_pages = &pages;
  /* 16 bytes of page 0, page 1 untouched, the last byte in page 3. */
  check(program_heap(0, hpd, 0, 3 * 4096) == NULL,
        "OS_Heap 0 with the descriptor 16 bytes before an untouched page");
  check(pages.in[1], "the page after the descriptor was brought in");
  check(!pages.in[2], "and no page between it and the last byte");
  {
    uint64_t          r[10] = { 1, (uint64_t)(uintptr_t)hpd, 0, 0 };
    exception_frame_t frame = { 0, 0 };
    swi_t             s = { &frame, r };

    check(swi_heap(&s) == NULL, "OS_Heap 1 on it");
    largest = r[2];
  }
  check(largest >= 2 * 4096, "the heap describes itself as the size given");
  /* Outside what the program has: refused, as before. */
  memset(&pages.in, 0, sizeof pages.in);
  check(program_heap(0, prog_memory + 4 * 4096 - 16, 0, 64) != NULL,
        "OS_Heap 0 with the descriptor running off the program's memory is refused");
  host_pages = NULL;
}

int main(void)
{
  test_descriptor_at_page_edge();
  test_classes();
  test_refusals();
  test_churn();
  test_wedge();
  test_million();
  printf("heaptest: %u checks, %u failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
