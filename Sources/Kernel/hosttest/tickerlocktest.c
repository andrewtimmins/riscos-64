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

/* tickerlocktest: h.tickerlock, the locks a ticker's routine runs holding
 * and their order against a module's own lock, on the host.
 *
 * A model of two threads and two locks, run step by step in every
 * interleaving: the timer thread, calling a ticker's routine that takes a
 * module's own lock (the Wimp's, the VDU's) and lets it go; and a task's
 * thread that holds that module's lock and issues a service call, which
 * takes the RISC OS lock (c.module, module_service), as the Wimp does in
 * Wimp_Poll.  Whatever the timer thread holds round the routine comes
 * from ticker_holds, the kernel's own rule.  A deadlock is a state in
 * which neither thread can take its next step.
 *
 * The 17:50 hang of 14/12/2026 (Pi 5) is the legacy row: the routine held
 * the RISC OS lock whatever its module, so an SMP-safe module's ticker
 * that wanted its module's lock and the lock's holder that wanted the RISC
 * OS lock waited for each other for ever. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "tickerlock.h"

static int failures;

static void check(bool ok, const char *what)
{
  if (!ok) {
    printf("tickerlocktest: FAIL: %s\n", what);
    failures++;
  }
}

/* A step is a lock taken (positive) or let go (negative). */
#define MOD  ((int)TICKER_LOCK_MODULE)
#define RISC ((int)TICKER_LOCK_RISCOS)
#define MAXSTEPS 8

typedef struct {
  int      steps[MAXSTEPS];
  unsigned n;
} script_t;

static void add(script_t *s, int step)
{
  s->steps[s->n++] = step;
}

/* The timer thread: what tick holds, then the routine's own lock. */
static script_t timer_script(bool smp_safe)
{
  script_t s = { { 0 }, 0 };
  unsigned held = ticker_holds(smp_safe, false);

  if (held & TICKER_LOCK_RISCOS)
    add(&s, RISC);
  add(&s, MOD);
  add(&s, -MOD);
  if (held & TICKER_LOCK_RISCOS)
    add(&s, -RISC);
  return s;
}

/* The Wimp's thread: its lock, then a service call under it. */
static script_t wimp_script(void)
{
  script_t s = { { 0 }, 0 };

  add(&s, MOD);
  add(&s, RISC);
  add(&s, -RISC);
  add(&s, -MOD);
  return s;
}

/* Every interleaving, depth first; true if one deadlocks. */
static bool deadlocks(const script_t *a, const script_t *b, unsigned pa, unsigned pb,
                      int owner_mod, int owner_risc)
{
  const script_t *s[2] = { a, b };
  unsigned        p[2] = { pa, pb };
  bool            moved = false;

  if (pa == a->n && pb == b->n)
    return false;
  for (int who = 0; who < 2; who++) {
    int  step, *owner;
    bool can;

    if (p[who] == s[who]->n)
      continue;
    step = s[who]->steps[p[who]];
    owner = abs(step) == MOD ? &owner_mod : &owner_risc;
    can = step < 0 || *owner == -1;
    if (!can)
      continue;
    moved = true;
    {
      int om = owner_mod, orisc = owner_risc;

      if (abs(step) == MOD)
        om = step > 0 ? who : -1;
      else
        orisc = step > 0 ? who : -1;
      if (deadlocks(a, b, who == 0 ? pa + 1 : pa, who == 1 ? pb + 1 : pb, om, orisc))
        return true;
    }
  }
  return !moved;
}

/* The order rule against each script, step by step. */
static bool keeps_order(const script_t *s)
{
  unsigned held = 0;

  for (unsigned i = 0; i < s->n; i++) {
    int step = s->steps[i];

    if (step > 0) {
      if (!ticker_lock_order_ok(held, (unsigned)step))
        return false;
      held |= (unsigned)step;
    } else
      held &= ~(unsigned)-step;
  }
  return true;
}

int main(void)
{
  script_t smp = timer_script(true), legacy = timer_script(false), wimp = wimp_script();

  /* The rule itself. */
  check(ticker_holds(true, false) == 0, "an SMP-safe module's routine holds nothing");
  check(ticker_holds(false, false) == TICKER_LOCK_RISCOS, "a legacy module's holds the RISC OS lock");
  check(ticker_holds(true, true) == TICKER_LOCK_RISCOS,
        "a display module's holds the RISC OS lock, SMP-safe or not");
  check(ticker_display_module("VDU") && ticker_display_module("BCMVideo") &&
        ticker_display_module("Hourglass") && ticker_display_module("HDMI1Display"),
        "the display's modules are named");
  check(!ticker_display_module("VDUX") && !ticker_display_module("VD") &&
        !ticker_display_module("CPUPerf") && !ticker_display_module(0),
        "and nothing else is");
  check(ticker_lock_order_ok(0, TICKER_LOCK_MODULE), "a module's lock with nothing held");
  check(ticker_lock_order_ok(TICKER_LOCK_MODULE, TICKER_LOCK_RISCOS),
        "the RISC OS lock under a module's (a service call under the Wimp's lock)");
  check(!ticker_lock_order_ok(TICKER_LOCK_RISCOS, TICKER_LOCK_MODULE),
        "a module's lock under the RISC OS lock is the inversion");

  /* The Wimp's thread keeps the order; an SMP-safe routine that takes its
   * module's lock now does too, and no interleaving stops. */
  check(keeps_order(&wimp), "the Wimp's service call keeps the order");
  check(keeps_order(&smp), "an SMP-safe ticker taking its module's lock keeps the order");
  check(!deadlocks(&smp, &wimp, 0, 0, -1, -1), "SMP-safe ticker beside the Wimp: no deadlock");

  /* The 17:50 hang: a routine run holding the RISC OS lock that takes a
   * module's lock breaks the order, and some interleaving stops.  A
   * legacy module's routine is still called so, and must not take a lock
   * whose holder may make a service call. */
  check(!keeps_order(&legacy), "a routine under the RISC OS lock taking a module's lock breaks it");
  check(deadlocks(&legacy, &wimp, 0, 0, -1, -1), "and the model finds the hang");

  /* The Wimp's own mode change (14/12/2026, QEMU stress): Wimp_SetMode
   * holds the Wimp's lock, the change issues Service_ModeChange, which
   * takes the RISC OS lock, and desktop_mode_changed composited there,
   * letting the Wimp's lock go for the blits and taking it again under
   * the RISC OS lock.  Now the composite is made after the service call
   * has returned. */
  {
    script_t old_way = { { 0 }, 0 }, new_way = { { 0 }, 0 };

    add(&old_way, MOD);                   /* Wimp_SetMode */
    add(&old_way, RISC);                  /* Service_ModeChange */
    add(&old_way, -MOD);                  /* composite_pass: the blits */
    add(&old_way, MOD);                   /* and the lock again */
    add(&old_way, -RISC);
    add(&old_way, -MOD);
    add(&new_way, MOD);
    add(&new_way, RISC);
    add(&new_way, -RISC);                 /* the service call returns */
    add(&new_way, -MOD);                  /* int_setmode's composite: the blits */
    add(&new_way, MOD);
    add(&new_way, -MOD);
    check(!keeps_order(&old_way), "compositing inside Service_ModeChange breaks the order");
    check(deadlocks(&old_way, &wimp, 0, 0, -1, -1), "and the model finds the 1653 s stall");
    check(keeps_order(&new_way), "compositing after the service call keeps it");
    check(!deadlocks(&new_way, &wimp, 0, 0, -1, -1), "and no interleaving stops");
  }

  /* A display module's routine holds the RISC OS lock and only tries
   * its module's lock (the VDU's vdu_trylock), never waiting for it: so
   * it is modelled as taking no module lock, and no interleaving with
   * the Wimp stops. */
  {
    script_t display = { { 0 }, 0 };

    add(&display, RISC);
    add(&display, -RISC);
    check(keeps_order(&display), "a display ticker that only tries its module's lock keeps it");
    check(!deadlocks(&display, &wimp, 0, 0, -1, -1), "and beside the Wimp nothing stops");
  }

  if (failures != 0)
    return 1;
  printf("tickerlocktest: the ticker's locks and their order against a module's lock: all passed\n");
  return 0;
}
