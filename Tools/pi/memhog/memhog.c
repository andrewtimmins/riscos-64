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

/* memhog: takes memory in steps and proves every page of it keeps what
 * was written (Doc.Plans.Swap 5).  For compressed memory's test on the
 * boards: asked for more than is free, it dies at the free-memory mark
 * without compressed memory, and passes with it.
 *
 *   memhog <MB> [<step MB>] [<kind>]
 *
 * kind: "mixed" (the default: program-like pages, a third text, a third
 * small numbers and pointers, a sixth zero, a sixth noise), "noise" (none
 * compresses), "zero".  Each page carries its own number, so a page put
 * back in the wrong place, or another page's, is found.  After the last
 * step every page is read back twice (forwards, then backwards) and
 * checked; a mismatch prints the page and exits 2.  Prints the free memory
 * (OS_ReadSysInfo 64) and compressed memory's use (OS_Memory &42) at each
 * step, and the time each read-back took. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#include "kernel.h"
#include "swis.h"

#define PAGE 4096u

static int kind_of(const char *k)
{
  if (k == NULL || strcmp(k, "mixed") == 0)
    return 0;
  if (strcmp(k, "noise") == 0)
    return 1;
  if (strcmp(k, "zero") == 0)
    return 2;
  return -1;
}

static uint64_t rng_next(uint64_t *s)
{
  uint64_t x = *s;
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return *s = x;
}

/* The contents of page n, written or checked (check: the number of the
 * first word that is wrong, or -1). */
static long page_fill(uint8_t *p, uint64_t n, int kind, int check)
{
  uint64_t  w[PAGE / 8];
  uint64_t  s = 0x9E3779B97F4A7C15ull ^ (n * 0x100000001B3ull);
  int       sort = kind == 1 ? 3 : kind == 2 ? 4 : (int)(n % 6);
  static const char text[] = "RISC OS keeps the desktop's windows in a stack and redraws "
                             "what each one uncovers, a rectangle at a time.  ";

  switch (sort) {
    case 0:
    case 1: {                                     /* text */
      char *c = (char *)w;
      for (unsigned i = 0; i < PAGE; i++)
        c[i] = text[(i + n) % (sizeof text - 1)];
      break;
    }
    case 2:
    case 5:                                       /* numbers and pointers */
      for (unsigned i = 0; i < PAGE / 8; i++)
        w[i] = (i & 1) ? 0x0000004000000000ull + n * 64 + i * 8 : (uint64_t)(i * 3 + n % 97);
      break;
    case 3:                                       /* noise */
      for (unsigned i = 0; i < PAGE / 8; i++)
        w[i] = rng_next(&s);
      break;
    default:                                      /* zero */
      memset(w, 0, sizeof w);
      break;
  }
  w[0] = 0x4D454D484F470000ull | (n & 0xFFFF);    /* "MEMHOG" and the page */
  w[1] = n;
  if (!check) {
    memcpy(p, w, PAGE);
    return -1;
  }
  for (unsigned i = 0; i < PAGE / 8; i++)
    if (((const uint64_t *)p)[i] != w[i])
      return (long)i;
  return -1;
}

static void report(const char *when)
{
  uint64_t m[12] = { 0 }, sw[9] = { 0 };
  (void)_swix(OS_ReadSysInfo, _INR(0, 2), 64, m, (int)sizeof m);
  (void)_swix(OS_Memory, _INR(0, 3), 66, 0, sw, (int)sizeof sw);
  printf("%-14s free %5llu MB; compressed: %s, holds %5llu MB in %4llu MB, "
         "compressed %llu pages, put back %llu\n",
         when, (unsigned long long)(m[1] >> 20), (sw[0] & 1) ? "on" : "off",
         (unsigned long long)(sw[2] >> 20), (unsigned long long)(sw[3] >> 20),
         (unsigned long long)sw[4], (unsigned long long)sw[5]);
  fflush(stdout);
}

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
  uint64_t total, step, pages, done = 0;
  int      kind;
  uint8_t *mem;
  double   t0;

  if (argc < 2) {
    fprintf(stderr, "Syntax: memhog <MB> [<step MB>] [mixed|noise|zero]\n");
    return 1;
  }
  total = strtoull(argv[1], NULL, 10) << 20;
  step = argc > 2 ? strtoull(argv[2], NULL, 10) << 20 : 32ull << 20;
  kind = kind_of(argc > 3 ? argv[3] : NULL);
  if (total == 0 || step == 0 || kind < 0) {
    fprintf(stderr, "memhog: bad arguments\n");
    return 1;
  }
  pages = total / PAGE;
  mem = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (mem == MAP_FAILED) {
    fprintf(stderr, "memhog: mmap of %llu MB failed\n", (unsigned long long)(total >> 20));
    return 1;
  }
  report("start");
  t0 = now();
  while (done < pages) {
    uint64_t upto = done + step / PAGE;
    char     what[32];
    if (upto > pages)
      upto = pages;
    for (; done < upto; done++)
      page_fill(mem + done * PAGE, done, kind, 0);
    snprintf(what, sizeof what, "%llu MB", (unsigned long long)(done * PAGE >> 20));
    report(what);
  }
  printf("written %llu MB in %.1f s\n", (unsigned long long)(total >> 20), now() - t0);
  for (int pass = 0; pass < 2; pass++) {
    t0 = now();
    for (uint64_t i = 0; i < pages; i++) {
      uint64_t n = pass == 0 ? i : pages - 1 - i;
      long     bad = page_fill(mem + n * PAGE, n, kind, 1);
      if (bad >= 0) {
        printf("memhog: FAIL page %llu word %ld: %016llx\n", (unsigned long long)n, bad,
               (unsigned long long)((uint64_t *)(mem + n * PAGE))[bad]);
        return 2;
      }
    }
    printf("read back %s: every page right, %.1f s\n", pass == 0 ? "forwards" : "backwards",
           now() - t0);
    report("after check");
  }
  printf("memhog: PASS %llu MB\n", (unsigned long long)(total >> 20));
  return 0;
}
