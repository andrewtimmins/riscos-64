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

/* tickerduetest: h.tickerdue, when a ticker event comes due, on the host.
 *
 * The pointer follower's pattern (VDU c.pointer): a routine that asks for
 * itself again with OS_CallAfter 1 each time it runs, a little after its
 * own grid line.  Simulated for 1000 calls with the routine starting 2 us
 * to 3 ms late and running for 50 us, it must come round every 10 ms
 * (deskperf 18/12/2026: 20.0 ms before), every 20 ms with a delay of 2,
 * and never at once after a call that ran past its next line.  A call
 * from outside a ticker is as before: the first line at least the delay
 * from now. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "tickerdue.h"

#define MS 1000000ull

static int failures;

static void check(bool ok, const char *what, uint64_t got, uint64_t want)
{
  if (!ok) {
    printf("tickerduetest: FAIL %s: %llu, expected %llu\n", what, (unsigned long long)got,
           (unsigned long long)want);
    failures++;
  }
}

/* A routine re-arming itself with a delay of cs; each call starts late by
 * a varying amount (lateness[i % 4]) and runs for run_ns.  The gaps
 * between the times it came due. */
static void rearm(uint64_t cs, uint64_t run_ns, const char *what)
{
  static const uint64_t lateness[4] = { 2000, 150000, 1500000, 3000000 };
  uint64_t when = 100ull * TICKER_GRID_NS, gap_min = UINT64_MAX, gap_max = 0;

  for (unsigned i = 0; i < 1000; i++) {
    uint64_t now = when + lateness[i % 4] + run_ns;
    uint64_t next = ticker_due(now, cs, true, when);

    if (next - when < gap_min)
      gap_min = next - when;
    if (next - when > gap_max)
      gap_max = next - when;
    check(next > now, what, next, now + 1);
    check(next % TICKER_GRID_NS == 0, what, next % TICKER_GRID_NS, 0);
    when = next;
  }
  check(gap_min == cs * TICKER_GRID_NS && gap_max == cs * TICKER_GRID_NS, what, gap_max,
        cs * TICKER_GRID_NS);
  printf("tickerduetest: OS_CallAfter %llu from its own routine: every %llu to %llu ms\n",
         (unsigned long long)cs, (unsigned long long)(gap_min / MS),
         (unsigned long long)(gap_max / MS));
}

int main(void)
{
  uint64_t base = 500ull * TICKER_GRID_NS, due;

  rearm(1, 50000, "re-arm 1 cs");
  rearm(2, 50000, "re-arm 2 cs");

  /* Ran past its next line: the line after now, not at once. */
  due = ticker_due(base + 13 * MS, 1, true, base);
  check(due == base + 20 * MS, "overran by 3 ms", due, base + 20 * MS);
  due = ticker_due(base + 20 * MS, 1, true, base);
  check(due == base + 30 * MS, "overran to a line", due, base + 30 * MS);

  /* Outside a ticker: unchanged, the first line at least the delay away. */
  due = ticker_due(base + 1, 1, false, 0);
  check(due == base + 20 * MS, "outside, just past a line", due, base + 20 * MS);
  due = ticker_due(base, 1, false, 0);
  check(due == base + 10 * MS, "outside, on a line", due, base + 10 * MS);
  due = ticker_due(base + 9 * MS, 3, false, 0);
  check(due == base + 40 * MS, "outside, 3 cs", due, base + 40 * MS);

  /* The old rule, for the record: from now, a re-arm 1 cs lands two lines on. */
  due = ticker_due(base + 2000, 1, false, 0);
  check(due == base + 20 * MS, "old rule from inside", due, base + 20 * MS);

  if (failures != 0)
    return 1;
  printf("tickerduetest: all passed\n");
  return 0;
}
