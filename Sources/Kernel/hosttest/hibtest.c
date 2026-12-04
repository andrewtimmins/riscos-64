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

/* hibtest: c.hiblz, the hibernation image's page compressor, on pages of
 * every kind: zeros, one byte repeated, random, text, a kernel-like mix,
 * runs and short repeats, and broken data that must be refused. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hiblz.h"

static unsigned failures, checks;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

static uint64_t seed = 12345;
static unsigned rnd(void)
{
  seed = seed * 6364136223846793005ull + 1442695040888963407ull;
  return (unsigned)(seed >> 33);
}

static hiblz_work_t w;

static unsigned round_trip(const uint8_t *page, const char *what)
{
  uint8_t  out[HIBLZ_PAGE], back[HIBLZ_PAGE];
  unsigned n = hiblz_compress(&w, page, out);
  char     msg[128];

  memset(back, 0xA5, sizeof back);
  snprintf(msg, sizeof msg, "%s: decompresses (%u bytes)", what, n);
  check(hiblz_decompress(n == HIBLZ_PAGE ? page : out, n, back) == 0, msg);
  snprintf(msg, sizeof msg, "%s: the same page back", what);
  check(memcmp(page, back, HIBLZ_PAGE) == 0, msg);
  return n;
}

int main(void)
{
  uint8_t  page[HIBLZ_PAGE], out[HIBLZ_PAGE], back[HIBLZ_PAGE];
  unsigned n, total = 0, pages = 0;

  memset(page, 0, sizeof page);
  n = round_trip(page, "zeros");
  check(n < 64, "zeros compress to almost nothing");
  memset(page, 0x5A, sizeof page);
  round_trip(page, "one byte");
  for (unsigned i = 0; i < HIBLZ_PAGE; i++)
    page[i] = (uint8_t)rnd();
  n = round_trip(page, "random");
  check(n == HIBLZ_PAGE, "random is stored as it is");
  for (unsigned i = 0; i < HIBLZ_PAGE; i++)
    page[i] = "the quick brown fox jumps over the lazy dog, "[i % 45];
  n = round_trip(page, "text");
  check(n < 200, "repeated text compresses");
  for (unsigned i = 0; i < HIBLZ_PAGE; i += 8) {
    uint64_t v = (i % 64 < 32) ? 0xFFFFFF8000000000ull + rnd() % 65536 : 0;
    memcpy(page + i, &v, 8);
  }
  n = round_trip(page, "pointers and zeros");
  check(n < HIBLZ_PAGE, "pointers and zeros compress");
  for (unsigned i = 0; i < HIBLZ_PAGE; i++)
    page[i] = (uint8_t)(i % 3 == 0 ? rnd() : i);
  round_trip(page, "short repeats");
  /* Many mixed pages, each round trip checked. */
  for (unsigned k = 0; k < 2000; k++) {
    unsigned at = 0;
    while (at < HIBLZ_PAGE) {
      unsigned run = 1 + rnd() % 300, kind = rnd() % 4;
      for (unsigned i = 0; i < run && at < HIBLZ_PAGE; i++, at++)
        page[at] = kind == 0 ? 0 : kind == 1 ? (uint8_t)rnd()
                 : kind == 2 ? page[at >= 7 ? at - 7 : 0] : (uint8_t)(at & 0xF);
    }
    total += round_trip(page, "mixed");
    pages++;
  }
  printf("hibtest: mixed pages %u bytes on average\n", total / pages);
  /* Broken data refused, never written past the page. */
  memset(page, 0, sizeof page);
  n = hiblz_compress(&w, page, out);
  check(hiblz_decompress(out, n - 1, back) != 0, "a truncated page is refused");
  out[1] = 0xFF;
  out[2] = 0xFF;
  (void)hiblz_decompress(out, n, back);   /* must not crash */
  {
    uint8_t bad[4] = { 0x0F, 0x10, 0x00, 0x00 };   /* a match before the start */
    check(hiblz_decompress(bad, 4, back) != 0, "an offset before the start is refused");
  }
  for (unsigned k = 0; k < 20000; k++) {
    uint8_t junk[64];
    for (unsigned i = 0; i < sizeof junk; i++)
      junk[i] = (uint8_t)rnd();
    (void)hiblz_decompress(junk, 1 + rnd() % 64, back);
  }
  check(1, "random junk does not crash the decompressor");
  check(hiblz_fnv(HIBLZ_FNV_START, "a", 1) == 0xAF63DC4C8601EC8Cull, "FNV-1a 64 of \"a\"");
  printf("hibtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
