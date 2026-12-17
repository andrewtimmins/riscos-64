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

/* blockstreamtest: h.blockstream, the block cache's sequential readers of
 * one device.  One reader goes as the one stream of before 17/12/2026 did
 * (read for read, the same windows); a random read stops it; sector 0 is
 * never sequential; the ninth reader takes the least recently used one's
 * place.  Then eight readers interleaved, each 64 KB at a time through
 * its own part, against a model of the cache (4 KB buffers, the worker's
 * read-ahead done at once): read-ahead hits for each, the one stream of
 * before beside the table. */

#include <stdio.h>
#include <string.h>

#include "blockstream.h"

#define BUF_SECTORS 8u
#define FIRST       16u           /* PREFETCH: buffers */
#define MOST        512u          /* RA_MOST */

static unsigned failed;

static void check(int ok, const char *what)
{
  if (!ok) {
    printf("blockstreamtest: FAILED: %s\n", what);
    failed++;
  }
}

/* The one stream of before (c.blockcache up to 17/12/2026). */
typedef struct { uint64_t next_read; uint32_t ra_window; } old_t;

static bool old_read(old_t *o, uint64_t sector, uint32_t count)
{
  bool sequential = sector == o->next_read && sector != 0;
  o->next_read = sector + count;
  o->ra_window = sequential ? blockstream_grow(o->ra_window, FIRST, MOST) : 0;
  return sequential;
}

static bool new_read(blockstreams_t *t, uint64_t sector, uint32_t count, uint32_t *window)
{
  bool sequential;
  blockstream_t *s = blockstream_match(t, sector, count, &sequential);
  if (sequential)
    s->window = blockstream_grow(s->window, FIRST, MOST);
  *window = s->window;
  return sequential;
}

#define READERS   8u
#define PART      32768u          /* sectors: 16 MB each */
#define REQUEST   128u            /* sectors: 64 KB */
#define REQUESTS  (PART / REQUEST)
#define BUFFERS   (READERS * PART / BUF_SECTORS)

static uint8_t cached[BUFFERS];

/* The cache model: a read hits if every buffer it wants is there; a miss
 * reads what it wants; a sequential read has the worker read the window
 * on from where it ended (at once: the best the worker could do). */
static void run(bool table, unsigned hits[READERS], unsigned seq[READERS])
{
  old_t          o = { 0, 0 };
  blockstreams_t t;
  uint64_t       at[READERS];

  memset(&t, 0, sizeof t);
  memset(cached, 0, sizeof cached);
  for (unsigned r = 0; r < READERS; r++) {
    at[r] = (uint64_t)r * PART + (r == 0 ? BUF_SECTORS : 0);  /* not from sector 0 */
    hits[r] = seq[r] = 0;
  }
  for (unsigned k = 0; k < REQUESTS - 1; k++)
    for (unsigned r = 0; r < READERS; r++) {
      uint64_t s = at[r], first = s / BUF_SECTORS, end = (s + REQUEST + BUF_SECTORS - 1) / BUF_SECTORS;
      uint32_t window;
      bool     sequential, hit = true;

      if (table)
        sequential = new_read(&t, s, REQUEST, &window);
      else {
        sequential = old_read(&o, s, REQUEST);
        window = o.ra_window;
      }
      for (uint64_t b = first; b < end; b++)
        if (!cached[b]) {
          hit = false;
          cached[b] = 1;
        }
      if (hit)
        hits[r]++;
      if (sequential) {
        seq[r]++;
        for (uint64_t b = end; b < end + window && b < BUFFERS; b++)
          cached[b] = 1;
      }
      at[r] += REQUEST;
    }
}

int main(void)
{
  /* One reader: the same decisions and windows as the one stream. */
  {
    static const uint64_t at[] = { 16, 32, 48, 64, 80, 96, 1500, 1508, 1516, 96, 112, 0, 16, 32, 48,
                                   5000, 5016, 5032, 5048, 5064, 5080, 5096, 5112, 5128, 5144, 5160 };
    old_t          o = { 0, 0 };
    blockstreams_t t;
    unsigned       same = 1;

    memset(&t, 0, sizeof t);
    for (unsigned i = 0; i < sizeof at / sizeof at[0]; i++) {
      uint32_t w;
      bool     a = old_read(&o, at[i], at[i] == 1500 || at[i] == 1508 ? 8 : 16);
      bool     b = new_read(&t, at[i], at[i] == 1500 || at[i] == 1508 ? 8 : 16, &w);
      /* After a random read the one stream forgot where it was; the table
       * still has it (112 after 96 is the one place they differ, and it
       * is what the table is for). */
      if (at[i] == 112)
        continue;
      if (a != b || o.ra_window != w) {
        printf("blockstreamtest: read %u at %llu: before %d/%u, now %d/%u\n", i,
               (unsigned long long)at[i], a, o.ra_window, b, w);
        same = 0;
      }
    }
    check(same, "one reader: the same as the one stream, read for read");
  }

  /* Growth, a random read, sector 0. */
  {
    blockstreams_t t;
    uint32_t       w, ws[8];
    bool           sq;

    memset(&t, 0, sizeof t);
    (void)new_read(&t, 64, 16, &w);
    for (unsigned k = 0; k < 8; k++)
      (void)new_read(&t, 80 + 16u * k, 16, &ws[k]);
    check(ws[0] == FIRST && ws[1] == 2 * FIRST && ws[5] == MOST && ws[7] == MOST,
          "a stream's window doubles from PREFETCH up to its most");
    sq = new_read(&t, 9000, 8, &w);
    check(!sq && w == 0, "a random read starts a stream with no window");
    sq = new_read(&t, 208, 16, &w);
    check(sq && w == MOST, "the first stream carries on beside it, its window kept");
    memset(&t, 0, sizeof t);
    sq = new_read(&t, 0, 8, &w);
    check(!sq, "a read at sector 0 carries nothing on (an empty stream's next is 0)");
    sq = new_read(&t, 0, 8, &w);
    check(!sq, "nor does a second read at 0");
  }

  /* The ninth reader takes the least recently used one's place. */
  {
    blockstreams_t t;
    uint32_t       w;
    bool           sq, all = true;

    memset(&t, 0, sizeof t);
    for (unsigned r = 0; r < 8; r++)
      (void)new_read(&t, 1000u * (r + 1), 8, &w);
    for (unsigned r = 1; r < 8; r++)                 /* every one but the first read again */
      all = all && new_read(&t, 1000u * (r + 1) + 8, 8, &w);
    check(all, "eight readers at once each carry on");
    (void)new_read(&t, 50000, 8, &w);                /* a ninth */
    sq = new_read(&t, 1008, 8, &w);
    check(!sq, "the ninth took the place of the least recently used (the first)");
    sq = new_read(&t, 3016, 8, &w);          /* (that read took the second's) */
    check(sq, "and not of any other");
  }

  /* Eight interleaved readers against the cache model. */
  {
    unsigned hb[READERS], sb[READERS], ha[READERS], sa[READERS], tb = 0, ta = 0, n = REQUESTS - 1;
    bool     every = true;

    run(false, hb, sb);
    run(true, ha, sa);
    printf("blockstreamtest: 8 interleaved readers, %u reads of 64 KB each\n"
           "  reader  before: sequential  hits    now: sequential  hits\n", n);
    for (unsigned r = 0; r < READERS; r++) {
      printf("  %u               %5u  %5u              %5u  %5u\n", r, sb[r], hb[r], sa[r], ha[r]);
      tb += hb[r];
      ta += ha[r];
      every = every && sa[r] == n - 1 && ha[r] >= n - 2;
    }
    printf("  read-ahead hits: before %u of %u, now %u of %u\n", tb, n * READERS, ta, n * READERS);
    check(every, "each of eight interleaved readers is seen as sequential and hits its read-ahead");
    check(tb < n, "(the model) before, the one stream lost them");
  }

  if (failed == 0)
    printf("blockstreamtest: all passed\n");
  return failed != 0;
}
