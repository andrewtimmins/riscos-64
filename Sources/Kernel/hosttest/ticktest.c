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

/* c.tick's idle tick on the host (26/11/2026): the real c.tick against a
 * model of one CPU's generic timer as HAL_BCM2837 and HAL_RK3399 c.timer
 * program it (HAL_TimerSetPeriod counts the new period from now,
 * HAL_TimerIRQClear moves the compare value on by one period) and of the
 * scheduler's switches (c.sched calls tick_busy as the CPU leaves its
 * idle thread, tick_idle_enter as it goes to it).  Each pattern of idle and busy is run for simulated
 * seconds and checked:
 *   - the longest gap between ticks is never more than the slowest
 *     period (the watchdog's ALIVE_SECONDS is 4 s; tidle's first form,
 *     which set the timer at every switch, took no tick at all);
 *   - a CPU busy for more than a tick takes every tick while it is busy,
 *     the first no more than a tick after it became busy;
 *   - an idle CPU takes TICKS_PER_SECOND / IDLE_SLOWER ticks a second;
 *   - held at full rate (tick_fast_hold), every tick from the next one.
 * It prints the ticks a second of each pattern: the wakes the tick costs. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cpu.h"
#include "hal.h"
#include "stubs.h"
#include "tick.h"
#include "timer.h"

#define RATE 24000000u            /* the RK3399's counter; the Pi's is 19.2 MHz */

static struct thread { int dummy; } idle_thread, busy_thread;
static cpu_t          cpu = { 0, &idle_thread, &idle_thread, 0 };
static uint64_t       now, compare;
static unsigned       period;
static bool           enabled;
static irq_handler_fn handler;
static unsigned       timer_writes;

cpu_t *cpu_self(void) { return &cpu; }
uint64_t timer_count(void) { return now; }
uint64_t timer_frequency(void) { return RATE; }
int hal_timer_device(int timer) { return timer; }
unsigned hal_timer_granularity(int timer) { (void)timer; return RATE; }
void irq_claim(int device, irq_handler_fn fn, void *arg) { (void)device; (void)arg; handler = fn; }
bool profile_wanted(unsigned n) { (void)n; return false; }
bool profile_interrupt(void *c) { (void)c; return true; }
bool deadline_precise(void) { return true; }
void sched_tick(void) {}

void hal_timer_set_period(int timer, unsigned p)
{
  (void)timer;
  timer_writes++;
  period = p;
  enabled = p != 0;
  compare = now + p;
}

unsigned hal_timer_countdown(int timer)
{
  (void)timer;
  return enabled && compare > now ? (unsigned)(compare - now) : 0;
}

void hal_timer_irq_clear(int timer)
{
  (void)timer;
  if (period == 0)
    return;
  do
    compare += period;
  while (compare <= now);
}

static unsigned failures;

static void check(bool ok, const char *what)
{
  printf("ticktest: %s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

/* A pattern: busy(t) says whether the CPU has work at simulated time t (in
 * counter ticks).  Run for seconds; the gaps and counts measured. */
typedef bool busy_fn(uint64_t t);

typedef struct {
  uint64_t ticks, longest_gap, longest_busy_gap, first_busy;
  double   per_second;
} result_t;

#define MS(x) ((uint64_t)(x) * (RATE / 1000u))

static result_t run(busy_fn *busy, unsigned seconds, uint64_t step)
{
  result_t r = { 0, 0, 0, 0, 0 };
  uint64_t end = now + (uint64_t)seconds * RATE, last_tick = now, busy_since = 0;
  bool     was_busy = cpu.current != cpu.idle;

  while (now < end) {
    uint64_t next = now + step;

    /* The timer's interrupts in this step, in order. */
    while (enabled && compare <= next) {
      bool b;
      now = compare;
      b = busy(now);
      if (b != was_busy) {                /* the switch came first */
        cpu.current = b ? &busy_thread : cpu.idle;
        if (b) {
          tick_busy();
          busy_since = now;
        } else {
          tick_idle_enter();
        }
        was_busy = b;
        continue;
      }
      handler(0, NULL);
      r.ticks++;
      if (now - last_tick > r.longest_gap)
        r.longest_gap = now - last_tick;
      /* Busy: its first tick no more than a tick after it became busy. */
      if (b && last_tick < busy_since && now - busy_since > r.first_busy)
        r.first_busy = now - busy_since;
      /* Busy for a tick already: every tick from then on. */
      if (b && last_tick >= busy_since + MS(10) && now - last_tick > r.longest_busy_gap)
        r.longest_busy_gap = now - last_tick;
      last_tick = now;
    }
    now = next;
    {
      bool b = busy(now);
      if (b != was_busy) {
        cpu.current = b ? &busy_thread : cpu.idle;
        if (b) {
          tick_busy();
          busy_since = now;
        } else {
          tick_idle_enter();
        }
        was_busy = b;
      }
    }
  }
  r.per_second = (double)r.ticks / seconds;
  return r;
}

static bool idle_always(uint64_t t) { (void)t; return false; }
static bool busy_always(uint64_t t) { (void)t; return true; }
/* A wake every 3 ms for 0.2 ms: more often than a tick (tidle's case). */
static bool wake_3ms(uint64_t t) { return t % MS(3) < MS(3) / 15; }
/* A wake every 7 ms for 1 ms. */
static bool wake_7ms(uint64_t t) { return t % MS(7) < MS(1); }
/* A wake every 50 ms for 2 ms: a ticker every 5 cs. */
static bool wake_50ms(uint64_t t) { return t % MS(50) < MS(2); }
/* Busy 300 ms of each second. */
static bool busy_300(uint64_t t) { return t % RATE < MS(300); }
/* Busy 50 ms every 470 ms: a burst after a long idle. */
static bool burst(uint64_t t) { return t % MS(470) < MS(50); }
/* Random bursts, a fixed seed. */
static uint64_t rnd_until;
static bool     rnd_busy;
static bool random_wakes(uint64_t t)
{
  while (t >= rnd_until) {
    rnd_busy = !rnd_busy;
    rnd_until += (uint64_t)(rand() % (rnd_busy ? 3000 : 40000)) * (RATE / 1000000u) + 1;
  }
  return rnd_busy;
}

int main(void)
{
  unsigned slowest = tick_slowest_ms();
  uint64_t limit = MS(slowest) + MS(1);
  char     what[200];
  result_t r;
  struct { const char *name; busy_fn *fn; } patterns[] = {
    { "a wake every 3 ms for 0.2 ms", wake_3ms },
    { "a wake every 7 ms for 1 ms", wake_7ms },
    { "a wake every 50 ms for 2 ms", wake_50ms },
    { "busy 300 ms a second", busy_300 },
    { "a 50 ms burst every 470 ms", burst },
    { "random wakes", random_wakes },
  };

  tick_start();
  srand(26112026);

  r = run(idle_always, 20, MS(1));
  snprintf(what, sizeof what, "idle: %.1f ticks a second (100 before), longest gap %llu ms",
           r.per_second, (unsigned long long)(r.longest_gap / MS(1)));
  check(r.per_second <= 100.0 / (slowest / 10) + 0.5 && r.longest_gap <= limit, what);

  r = run(busy_always, 5, MS(1));
  snprintf(what, sizeof what, "busy: %.1f ticks a second, longest gap %llu ms",
           r.per_second, (unsigned long long)(r.longest_gap / MS(1)));
  check(r.per_second >= 99.0 && r.longest_gap <= MS(10) + MS(1), what);

  for (unsigned i = 0; i < sizeof patterns / sizeof patterns[0]; i++) {
    unsigned writes = timer_writes;
    r = run(patterns[i].fn, 20, MS(1) / 10);
    snprintf(what, sizeof what, "%s: %.1f ticks a second, longest gap %llu ms (at most %u), "
             "longest while busy %llu ms, first busy tick %llu ms after the wake, "
             "%.1f timer writes a second", patterns[i].name,
             r.per_second, (unsigned long long)(r.longest_gap / MS(1)), slowest,
             (unsigned long long)(r.longest_busy_gap / MS(1)),
             (unsigned long long)(r.first_busy / MS(1)),
             (double)(timer_writes - writes) / 20);
    check(r.ticks > 0 && r.longest_gap <= limit && r.longest_busy_gap <= MS(10) + MS(1) &&
          r.first_busy <= MS(10) + MS(1), what);
  }

  /* Held at full rate: from the next tick at the latest, every tick. */
  r = run(idle_always, 2, MS(1));
  tick_fast_hold(true);
  r = run(idle_always, 1, MS(1));         /* the slowed tick's last gap */
  r = run(idle_always, 3, MS(1));
  snprintf(what, sizeof what, "held at full rate while idle: %.1f ticks a second, longest "
           "gap %llu ms", r.per_second, (unsigned long long)(r.longest_gap / MS(1)));
  check(r.per_second >= 99.0 && r.longest_gap <= MS(11), what);
  tick_fast_hold(false);
  (void)run(idle_always, 1, MS(1));
  r = run(idle_always, 3, MS(1));
  snprintf(what, sizeof what, "let go: %.1f ticks a second", r.per_second);
  check(r.per_second <= 100.0 / (slowest / 10) + 0.5, what);

  printf("ticktest: %u failed\n", failures);
  return failures != 0;
}
