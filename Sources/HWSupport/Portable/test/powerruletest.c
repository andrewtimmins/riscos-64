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

/* powerruletest: App.c.powerrule, readings 20 s apart as !Power takes
 * them, against the cases of 25 and 26/11/2026. */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "powerrule.h"

static unsigned failures, checks;

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); \
  printf(__VA_ARGS__); printf("\n"); } } while (0)

static pr_state_t    s;
static pr_reading_t  r;

static void fresh(bool mains, int percent, int mv)
{
  memset(&s, 0, sizeof s);
  memset(&r, 0, sizeof r);
  r.present = true;
  r.mains = mains;
  r.percent = percent;
  r.mv = mv;
  r.cs = 100000;
}

/* n readings 20 s apart; returns the first shutdown seen, at *at the reading. */
static pr_shut_t readings(unsigned n, int dmv_each, unsigned *at)
{
  for (unsigned i = 0; i < n; i++) {
    pr_shut_t d;
    r.flat = r.percent >= 0 && r.percent <= 3;     /* as HAL_RK3399 c.pbp sets it */
    pr_reading(&s, &r);
    d = pr_shutdown(&s, &r);
    if (d != PR_KEEP) {
      if (at)
        *at = i;
      return d;
    }
    r.cs += 2000;
    r.mv += dmv_each;
  }
  return PR_KEEP;
}

int main(void)
{
  unsigned at = 0;
  pr_shut_t d;

  /* 26/11/2026: 0% with the charger in, the cell falling 3.51 V to 3.37 V
   * over half an hour: now a shutdown once it has fallen 60 mV for a
   * minute (and before 3.3 V). */
  fresh(true, 0, 3510);
  d = readings(90, -3, &at);
  CHECK(d == PR_SHUT_PERCENT, "0%% charging but falling: %d", d);
  CHECK(at >= 20 && at <= 30, "0%% falling: shut down at reading %u", at);

  /* 0% with the charger in, the cell rising (charging): never. */
  fresh(true, 0, 3400);
  CHECK(readings(500, 1, NULL) == PR_KEEP, "0%% charging and rising: shut down");
  /* ... and noise of 40 mV either way: never. */
  fresh(true, 1, 3450);
  for (unsigned i = 0; i < 300; i++) {
    r.mv = 3450 + (i % 2 ? 20 : -20);
    pr_reading(&s, &r);
    CHECK(pr_shutdown(&s, &r) == PR_KEEP, "noise: shut down at %u", i);
    r.cs += 2000;
  }
  /* A dip of 80 mV for 40 s (a load burst), then back: never. */
  fresh(true, 2, 3500);
  readings(7, 0, NULL);
  r.mv = 3420;
  CHECK(readings(2, 0, NULL) == PR_KEEP, "short dip: shut down");
  r.mv = 3495;
  CHECK(readings(50, 0, NULL) == PR_KEEP, "after a short dip: shut down");
  CHECK(!s.falling, "after a short dip: falling");

  /* Boot: 0% at 3.2 V on battery (a boot's sag, an unsettled gauge):
   * nothing in the first two minutes. */
  fresh(false, 0, 3200);
  r.percent = -1;
  d = readings(6, 0, &at);
  CHECK(d == PR_KEEP, "first two minutes: shut down (%d)", d);
  /* ... but held below 3.3 V past them, yes (the floor). */
  d = readings(10, 0, &at);
  CHECK(d == PR_SHUT_VOLTAGE, "below the floor for a minute: %d", d);

  /* 26/11/2026, tsave on the Pinebook Pro: 0%, the charger in (Type-C
   * 1.5 A), 3.261 V under the boot's load then 3.286 V at idle and
   * rising: never (the 3.3 V rule shut it down 113 s after boot). */
  fresh(true, 0, 3261);
  readings(1, 0, NULL);
  r.mv = 3286;
  CHECK(readings(500, 1, NULL) == PR_KEEP, "charging at 3.26-3.29 V, rising: shut down");
  /* ... the same cell steady at 3.25 V on the charger: never. */
  fresh(true, 0, 3250);
  CHECK(readings(500, 0, NULL) == PR_KEEP, "charging, steady at 3.25 V: shut down");
  /* ... on the charger below the hard floor of 3.1 V for a minute: yes. */
  fresh(true, 0, 3090);
  d = readings(20, 0, &at);
  CHECK(d == PR_SHUT_VOLTAGE, "charging below 3.1 V: %d", d);
  /* ... on the charger, falling 60 mV from 3.28 V: yes, before 3.1 V. */
  fresh(true, 0, 3280);
  readings(7, 0, NULL);
  d = readings(200, -2, &at);
  CHECK(d == PR_SHUT_PERCENT && r.mv > 3150, "charging but falling from 3.28 V: %d at %d mV",
        d, r.mv);

  /* The floor's hysteresis: 3.29 V then 3.32 V (above the floor, below
   * the clear level) keeps the minute running; 3.36 V forgets it. */
  fresh(false, 40, 3500);
  readings(7, 0, NULL);
  r.mv = 3290;
  CHECK(readings(1, 0, NULL) == PR_KEEP, "floor: at once");
  r.mv = 3320;
  CHECK(readings(2, 0, NULL) == PR_KEEP, "floor: 40 s");
  CHECK(readings(1, 0, NULL) == PR_SHUT_VOLTAGE, "floor: a minute with 3.32 V between");
  fresh(false, 40, 3500);
  readings(7, 0, NULL);
  r.mv = 3290;
  readings(2, 0, NULL);
  r.mv = 3360;
  readings(1, 0, NULL);
  r.mv = 3290;
  CHECK(readings(2, 0, NULL) == PR_KEEP, "floor: not forgotten above 3.35 V");

  /* On battery, as before: 4% no, 3% yes (after the first minute). */
  fresh(false, 4, 3600);
  CHECK(readings(10, 0, NULL) == PR_KEEP, "battery 4%%: shut down");
  r.percent = 3;
  CHECK(readings(1, 0, NULL) == PR_SHUT_PERCENT, "battery 3%%: kept");
  /* ... flat flag with the charge not known: yes. */
  fresh(false, -1, -1);
  readings(7, 0, NULL);
  r.flat = true;
  pr_reading(&s, &r);
  CHECK(pr_shutdown(&s, &r) == PR_SHUT_FLAT, "flat on battery: kept");

  /* 25/11/2026: the charger in, the charge falling 2% (the dock): as before. */
  fresh(true, 30, 3800);
  readings(7, 0, NULL);
  r.percent = 28;
  readings(1, 0, NULL);
  CHECK(s.falling, "2%% down with the charger: not falling");
  r.percent = 3;
  CHECK(readings(1, 0, NULL) == PR_SHUT_PERCENT, "falling to 3%%: kept");

  /* Charging at 2%, rising slowly in per cent: never. */
  fresh(true, 2, 3450);
  CHECK(readings(100, 0, NULL) == PR_KEEP, "charging at 2%%: shut down");
  /* The charger plugged in after falling: forgotten. */
  fresh(true, 0, 3500);
  readings(30, -3, NULL);
  r.mains = false;
  r.percent = 10;
  r.mv = 3700;
  readings(1, 0, NULL);
  r.mains = true;
  r.percent = 0;
  r.mv = 3500;
  CHECK(readings(3, 0, NULL) == PR_KEEP && !s.falling, "replugged: still falling");

  printf("powerruletest: %u checks, %u failures\n", checks, failures);
  return failures != 0;
}
