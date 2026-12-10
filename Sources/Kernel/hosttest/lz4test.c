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

/* c.lz4 on the host: pages of every kind compressed and brought back,
 * byte for byte; a block cut short or corrupted is refused, never read or
 * written past; and the ratio and speed on real memory (this program's
 * own binary and a page of text), for Doc.Plans.Swap's numbers. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lz4.h"

#define PAGE 4096u

static unsigned failures;

static size_t round_trip(const char *what, const uint8_t *page, size_t n, int quiet)
{
  uint8_t  out[PAGE + PAGE / 2], back[PAGE];
  uint16_t table[LZ4_TABLE];
  size_t   c = lz4_compress(page, n, out, sizeof out, table);

  if (c == 0) {
    printf("FAIL %s: did not compress into %zu bytes\n", what, sizeof out);
    failures++;
    return 0;
  }
  memset(back, 0xA5, sizeof back);
  if (lz4_decompress(out, c, back, n) != 0 || memcmp(back, page, n) != 0) {
    printf("FAIL %s: did not come back the same (%zu bytes compressed)\n", what, c);
    failures++;
    return c;
  }
  /* Short of a byte, and a byte too long: refused. */
  if (c > 1 && lz4_decompress(out, c - 1, back, n) == 0) {
    printf("FAIL %s: a block cut short was taken\n", what);
    failures++;
  }
  if (n > 1 && lz4_decompress(out, c, back, n - 1) == 0) {
    printf("FAIL %s: decompressed into too small a page\n", what);
    failures++;
  }
  if (!quiet)
    printf("  %-28s %4zu -> %4zu bytes\n", what, n, c);
  return c;
}

int main(void)
{
  static uint8_t page[PAGE];
  uint64_t       rng = 0x9E3779B97F4A7C15ull;

  memset(page, 0, PAGE);
  round_trip("zeros", page, PAGE, 0);
  for (unsigned i = 0; i < PAGE; i++)
    page[i] = (uint8_t)(i * 7);
  round_trip("a ramp", page, PAGE, 0);
  for (unsigned i = 0; i < PAGE; i += 8) {
    uint64_t v = 0x0000FFFF12340000ull + i;          /* pointers, mostly alike */
    memcpy(page + i, &v, 8);
  }
  round_trip("a table of pointers", page, PAGE, 0);
  {
    const char *t = "The Window Manager keeps a list of windows, in the order they "
                    "are stacked, and redraws what each uncovers.  ";
    size_t      l = strlen(t);
    for (unsigned i = 0; i < PAGE; i++)
      page[i] = (uint8_t)t[i % l];
  }
  round_trip("text", page, PAGE, 0);
  for (unsigned i = 0; i < PAGE; i++) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    page[i] = (uint8_t)rng;
  }
  {
    uint8_t  out[PAGE];
    uint16_t table[LZ4_TABLE];
    size_t   c = lz4_compress(page, PAGE, out, 3264, table);
    printf("  %-28s %4u -> %s\n", "random", PAGE, c == 0 ? "refused (does not fit)" : "?");
    if (c != 0) {
      printf("FAIL random: fitted in 3264 bytes\n");
      failures++;
    }
  }
  round_trip("random, room to spare", page, PAGE, 0);
  /* Every length from 0 to a page: the end rules (last five literals, no
   * match in the last twelve) at every size. */
  for (unsigned n = 0; n <= PAGE; n += (n < 64 ? 1 : 61)) {
    char what[32];
    for (unsigned i = 0; i < n; i++)
      page[i] = (uint8_t)("abcabcabd"[i % 9]);
    snprintf(what, sizeof what, "length %u", n);
    if (n == 0)
      continue;
    round_trip(what, page, n, 1);
  }
  /* Real memory: this program's binary, a page at a time. */
  {
    FILE    *f = fopen("/proc/self/exe", "rb");
    size_t   in = 0, outb = 0, pages = 0, n;
    clock_t  t0 = clock();
    while (f != NULL && (n = fread(page, 1, PAGE, f)) == PAGE) {
      size_t c = round_trip("binary", page, PAGE, 1);
      in += PAGE;
      outb += c;
      pages++;
    }
    if (f != NULL)
      fclose(f);
    if (pages != 0)
      printf("  %-28s %zu pages, %zu -> %zu bytes (%.2f to 1), %.1f us a page round trip\n",
             "this program's binary", pages, in, outb, (double)in / (double)outb,
             (double)(clock() - t0) * 1e6 / CLOCKS_PER_SEC / (double)pages);
  }
  /* Garbage given to the decompressor: refused or decoded, never past. */
  for (unsigned trial = 0; trial < 20000; trial++) {
    uint8_t junk[64], back[PAGE];
    for (unsigned i = 0; i < sizeof junk; i++) {
      rng ^= rng << 13;
      rng ^= rng >> 7;
      rng ^= rng << 17;
      junk[i] = (uint8_t)rng;
    }
    (void)lz4_decompress(junk, 1 + trial % sizeof junk, back, PAGE);
  }
  if (failures != 0) {
    printf("lz4test: %u failures\n", failures);
    return 1;
  }
  printf("lz4test: all passed\n");
  return 0;
}
