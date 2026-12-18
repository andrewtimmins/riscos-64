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

/* quiettest: h.quietwatch, the watcher's look at the other CPUs while CPU
 * 0 is quiet, on the host.
 *
 * The 18/12/2026 08:28 hang (Pi 5) replayed: CPU 0 stops taking ticks
 * (interrupts masked in a ticker, holding the RISC OS lock), CPU 3 stops
 * a moment later (masked, spinning for the RISC OS lock), CPUs 1 and 2
 * go on ticking.  Before, only CPU 0 was said; now CPU 3 is said once,
 * the ticking ones never, and a CPU that ticks again starts afresh. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "quietwatch.h"

#define ALIVE 4u
#define CPUS  4u

static int failures;

static void check(bool ok, const char *what)
{
  if (!ok) {
    printf("quiettest: FAIL: %s\n", what);
    failures++;
  }
}

/* One second of the watcher on CPU 1: CPU 0's count as watchdog_watch
 * keeps it, then each other CPU but the watcher.  Returns the CPUs said
 * this second, as bits. */
typedef struct {
  uint64_t    ticks[CPUS];
  uint64_t    cpu0_last;
  unsigned    cpu0_quiet;
  quiet_cpu_t others[CPUS];
} machine_t;

static unsigned second(machine_t *m)
{
  unsigned said = 0;

  if (m->ticks[0] != m->cpu0_last) {
    m->cpu0_last = m->ticks[0];
    m->cpu0_quiet = 0;
  } else
    m->cpu0_quiet++;
  for (unsigned n = 2; n < CPUS; n++)       /* CPU 1 is the watcher */
    if (quiet_look(&m->others[n], m->ticks[n], ALIVE, m->cpu0_quiet))
      said |= 1u << n;
  return said;
}

/* ticking: which CPUs take ticks this second, as bits. */
static void run(machine_t *m, unsigned ticking)
{
  for (unsigned n = 0; n < CPUS; n++)
    if (ticking & (1u << n))
      m->ticks[n] += 100;
}

int main(void)
{
  machine_t m = { 0 };
  unsigned  said, total[CPUS] = { 0 };

  /* Ten seconds with every CPU ticking: nothing said. */
  for (unsigned s = 0; s < 10; s++) {
    run(&m, 0xF);
    check(second(&m) == 0, "a ticking machine has nothing said");
  }

  /* The 08:28 hang: CPU 0 stops, CPU 3 one second later, 1 and 2 tick. */
  run(&m, 0xE);
  (void)second(&m);
  for (unsigned s = 0; s < 20; s++) {
    run(&m, 0x6);
    said = second(&m);
    for (unsigned n = 0; n < CPUS; n++)
      if (said & (1u << n))
        total[n]++;
  }
  check(total[3] == 1, "CPU 3, stopped with CPU 0, is said once");
  check(total[2] == 0, "CPU 2, ticking, is never said");

  /* CPU 3 ticks again, then stops again while CPU 0 is still quiet: said
   * again, once. */
  run(&m, 0x8 | 0x6);
  (void)second(&m);
  total[3] = 0;
  for (unsigned s = 0; s < 10; s++) {
    run(&m, 0x6);
    if (second(&m) & 0x8)
      total[3]++;
  }
  check(total[3] == 1, "a second stretch is said once more");

  /* CPU 3 quiet while CPU 0 ticks: CPU 0 says it (cpus_alive), not the
   * watcher, and not later either once its stretch was seen. */
  machine_t q = { 0 };
  run(&q, 0xF);
  (void)second(&q);
  total[3] = 0;
  for (unsigned s = 0; s < 10; s++) {
    run(&q, 0x7);
    if (second(&q) & 0x8)
      total[3]++;
  }
  check(total[3] == 0, "a CPU quiet while CPU 0 ticks is left to CPU 0");

  /* ... and when CPU 0 then stops too, the one still quiet is said. */
  for (unsigned s = 0; s < 10; s++) {
    run(&q, 0x6);
    if (second(&q) & 0x8)
      total[3]++;
  }
  check(total[3] == 1, "it is said once CPU 0 has been quiet long enough too");

  if (failures != 0)
    return 1;
  printf("quiettest: ok: a CPU stopped with CPU 0 is said once, a ticking one never\n");
  return 0;
}
