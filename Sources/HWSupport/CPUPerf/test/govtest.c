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

/* govtest: CPUPerf's governor (c.governor) and the HAL's PLL arithmetic
 * (HAL.HAL_RK3399 c.pllcalc), on the host. */

#include <stdio.h>
#include <stdint.h>

#include "governor.h"
#include "pllcalc.h"
#include "settings.h"

static unsigned checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("govtest: FAILED: %s\n", what);
  }
}

static const uint32_t big[] = { 408000, 600000, 816000, 1008000, 1200000, 1416000, 1608000, 1800000 };
static const uint32_t little[] = { 408000, 600000, 816000, 1008000, 1200000, 1416000 };

static void test_pll(void)
{
  /* Every operating point has exact integer settings in range. */
  const uint32_t *tables[2] = { big, little };
  unsigned        sizes[2] = { 8, 6 };
  rk_pll_t        p, bad = { 1, 10, 1, 1 };
  char            what[96];

  for (unsigned t = 0; t < 2; t++)
    for (unsigned i = 0; i < sizes[t]; i++) {
      uint32_t khz = tables[t][i];
      int ok = rk_pll_params(khz, &p);
      uint64_t vco = (uint64_t)24000 * p.fbdiv / p.refdiv;
      snprintf(what, sizeof what, "%u kHz: settings found and exact", (unsigned)khz);
      check(ok && rk_pll_rate(&p) == khz, what);
      snprintf(what, sizeof what, "%u kHz: VCO %u MHz in 800-3200, post dividers in order",
               (unsigned)khz, (unsigned)(vco / 1000u));
      check(ok && vco >= 800000u && vco <= 3200000u && p.postdiv2 <= p.postdiv1, what);
    }
  check(rk_pll_params(1800000, &p) && p.refdiv == 1 && p.fbdiv == 75 && p.postdiv1 == 1 &&
        p.postdiv2 == 1, "1800 MHz is refdiv 1, fbdiv 75, post 1/1 (Linux's table)");
  check(rk_pll_params(408000, &p) && rk_pll_rate(&p) == 408000 &&
        (uint64_t)24000 * p.fbdiv >= 1600000u, "408 MHz with a VCO of 1600 MHz or more");
  check(rk_pll_rate(&bad) == 0, "fbdiv 10 (VCO 240 MHz) is not valid");
  check(!rk_pll_params(0, &p), "0 kHz has no settings");
}

static void test_load(void)
{
  gov_cluster_t c;
  unsigned      i;

  gov_init(&c, big, 8, 600000);
  check(c.current == 1 && c.cap == 7, "init: 600 MHz is point 1, the cap the top");
  check(gov_step(&c, 90, GOV_AUTO, 1000) == 2, "a load of 90 goes up one point, not to the top");
  check(gov_step(&c, 100, GOV_AUTO, 1000) == 2, "and 100");
  c.current = 6;
  check(gov_step(&c, 100, GOV_AUTO, 1000) == 7, "and from the point below the top, the top");
  c.current = 7;
  c.changed_ms = 1000;
  i = gov_step(&c, 10, GOV_AUTO, 1050);
  check(i == 7, "idle 50 ms after a change: no step down yet");
  i = gov_step(&c, 10, GOV_AUTO, 1100);
  check(i == 6, "idle 100 ms after: one point down, not straight to the bottom");
  c.current = 2;                            /* 816 MHz */
  c.changed_ms = 0;
  i = gov_step(&c, 70, GOV_AUTO, 5000);
  check(i == 3, "70% at 816 MHz: one point up");
  i = gov_step(&c, 60, GOV_AUTO, 5000);
  check(i == 3, "60% at 816 MHz wants 979 MHz at 50%: up to 1008 at once");
  i = gov_step(&c, 50, GOV_AUTO, 5000);
  check(i == 2, "50% at 816 MHz stays");
  check(gov_step(&c, 50, GOV_PERFORMANCE, 5000) == 3, "performance: towards the cap, a point at a time");
  check(gov_step(&c, 99, GOV_POWERSAVE, 5000) == 0, "powersave: the slowest");
}

static void test_thermal(void)
{
  gov_cluster_t c;
  gov_thermal_t t = { 70000, 85000, 95000, 0, false };

  gov_init(&c, big, 8, 1800000);
  check(!gov_thermal(&c, &t, 50000, 0) && c.cap == 7, "50 C: no cap");
  check(!gov_thermal(&c, &t, 72000, 1000) && c.cap == 6, "72 C: the cap one point lower");
  check(!gov_thermal(&c, &t, 72000, 1500) && c.cap == 6, "half a second later: no further");
  check(!gov_thermal(&c, &t, 72000, 2000) && c.cap == 5, "a second later: one more");
  check(!gov_thermal(&c, &t, 86000, 2100) && c.khz[c.cap] <= 816000, "86 C: 816 MHz at most");
  c.current = 7;
  check(gov_step(&c, 100, GOV_AUTO, 2200) == c.cap, "a full load stays under the cap");
  check(!gov_thermal(&c, &t, 67000, 2500) && c.khz[c.cap] <= 816000,
        "67 C (within 5 of passive): the cap holds");
  check(!gov_thermal(&c, &t, 60000, 4200) && c.khz[c.cap] > 816000, "60 C two seconds on: up one");
  check(gov_thermal(&c, &t, 95500, 5000), "95.5 C: switch off");
  gov_init(&c, little, 6, 1416000);
  t.unknown = false;
  check(!gov_thermal(&c, &t, GOV_TEMP_UNKNOWN, 0) && c.khz[c.cap] == 1008000,
        "no reading: 1008 MHz at most");
  check(!gov_thermal(&c, &t, 45000, 100) && c.cap == 5, "a reading again: the cap lifted");
}


/* The load as Kernel c.sched's sched_cpu_usage gives it through OS_Process
 * 16: cumulative busy and idle nanoseconds, which together are the time
 * since the CPU started; a sample is the difference of two readings. */
static void test_share(void)
{
  gov_cluster_t c;
  uint64_t      busy = 5000000000ull, idle = 7000000000ull;   /* 12 s up */

  check(gov_share(busy, idle, busy + 20000000u, idle) == 100, "busy the whole 20 ms: 100");
  check(gov_share(busy, idle, busy, idle + 20000000u) == 0, "idle the whole 20 ms: 0");
  check(gov_share(busy, idle, busy + 10000000u, idle + 10000000u) == 50, "half and half: 50");
  check(gov_share(busy, idle, busy + 3000000u, idle + 17000000u) == 15, "3 of 20 ms: 15");
  check(gov_share(busy, idle, busy, idle) == 0, "no time between the readings: 0");
  check(gov_share(busy, idle, busy - 1u, idle + 5u) == 0, "counts gone back (restarted): 0");
  /* One thread busy on one A72 while the cluster sits at 408 MHz: the
   * busiest CPU's share is the cluster's load, and it goes straight up. */
  gov_init(&c, big, 8, 408000);
  check(gov_step(&c, gov_share(0, 0, 18000000u, 2000000u), GOV_AUTO, 100) == 1,
        "one CPU 90% busy at 408 MHz: up one point");
  c.current = 0;
  check(gov_step(&c, gov_share(0, 0, 8000000u, 12000000u), GOV_AUTO, 100) == 0,
        "40% at 408 MHz wants 326 MHz at 50%: stays at the slowest");
  check(gov_step(&c, gov_share(0, 0, 12000000u, 8000000u), GOV_AUTO, 100) == 1,
        "60% at 408 MHz wants 490 MHz: up to 600");
}

static void test_settings(void)
{
  cpuspeed_t r;
  gov_cluster_t c;

  r = cpuspeed_parse("");
  check(r.kind == SET_SHOW, "no words: show");
  r = cpuspeed_parse("performance");
  check(r.kind == SET_MODE && r.mode == GOV_PERFORMANCE, "Performance (any case)");
  r = cpuspeed_parse("Mode Custom");
  check(r.kind == SET_MODE && r.mode == GOV_CUSTOM, "Mode Custom");
  r = cpuspeed_parse("Mode");
  check(r.kind == SET_BAD, "Mode alone is wrong");
  r = cpuspeed_parse("Fan Auto");
  check(r.kind == SET_FAN && r.fan == -1, "Fan Auto");
  r = cpuspeed_parse("fan 60");
  check(r.kind == SET_FAN && r.fan == 60, "Fan 60 (any case)");
  r = cpuspeed_parse("Fan 101");
  check(r.kind == SET_BAD, "Fan over 100 is wrong");
  r = cpuspeed_parse("Fan");
  check(r.kind == SET_BAD, "Fan alone is wrong");
  r = cpuspeed_parse("Fan 50 x");
  check(r.kind == SET_BAD, "Fan with a word after is wrong");
  r = cpuspeed_parse("Auto extra");
  check(r.kind == SET_BAD, "a word after the mode is wrong");
  r = cpuspeed_parse("Cluster 0 Min 408 Max 1416");
  check(r.kind == SET_CLUSTER && r.cluster == 0 && r.has_min && r.min_mhz == 408 && r.has_max &&
        r.max_mhz == 1416, "Cluster 0 Min 408 Max 1416");
  r = cpuspeed_parse("cluster 1 max 1800");
  check(r.kind == SET_CLUSTER && r.cluster == 1 && !r.has_min && r.has_max && r.max_mhz == 1800,
        "cluster 1 max 1800");
  r = cpuspeed_parse("Cluster 1");
  check(r.kind == SET_BAD, "a cluster with neither Min nor Max is wrong");
  r = cpuspeed_parse("Cluster x Min 1");
  check(r.kind == SET_BAD, "a cluster number that is not one is wrong");
  r = cpuspeed_parse("Cluster 0 Min fast");
  check(r.kind == SET_BAD, "Min with no number is wrong");
  r = cpuspeed_parse("Session Powersave");
  check(r.kind == SET_SESSION && r.mode == GOV_POWERSAVE, "Session Powersave");
  r = cpuspeed_parse("session default");
  check(r.kind == SET_SESSION && r.mode == -1, "session default: back to the system's");
  r = cpuspeed_parse("Session Custom");
  check(r.kind == SET_BAD, "Session Custom is wrong: Custom is the administrator's");
  r = cpuspeed_parse("Session");
  check(r.kind == SET_BAD, "Session alone is wrong");
  r = cpuspeed_parse("Session Auto extra");
  check(r.kind == SET_BAD, "a word after the session's mode is wrong");
  r = cpuspeed_parse("Turbo");
  check(r.kind == SET_BAD, "an unknown mode is wrong");
  check(cpuspeed_mode("POWERSAVE", 9) == GOV_POWERSAVE && cpuspeed_mode("Pow", 3) == -1,
        "mode names whole, any case");

  /* Custom's range on the A72s: 600 to 1416 MHz. */
  gov_init(&c, big, 8, 408000);
  gov_range(&c, 600, 1416);
  check(c.min == 1 && c.max == 5, "Min 600 Max 1416: points 1 to 5");
  c.current = 4;
  check(gov_step(&c, 100, GOV_CUSTOM, 100) == 5, "Custom, full load: Max, not the top");
  c.current = 5;
  check(gov_step(&c, 100, GOV_CUSTOM, 100) == 5, "Custom, full load at Max: stays");
  c.current = 0;
  check(gov_step(&c, 0, GOV_CUSTOM, 100) == 1, "Custom, idle at 408: up to Min");
  c.current = 6;
  check(gov_step(&c, 100, GOV_AUTO, 100) == 7, "Auto ignores the range");
  c.current = 0;
  gov_range(&c, 1000, 900);
  check(c.min == 2 && c.max == 3, "Min 1000 Max 900 crossed: 816 to 1008");
  gov_range(&c, 0, 0);
  check(c.min == 0 && c.max == 7, "no limits: the whole range");
  gov_range(&c, 1500, 0);
  check(c.min == 6 && c.max == 7, "Min 1500: from 1608");
  c.cap = 4;
  c.current = 3;
  check(gov_step(&c, 100, GOV_CUSTOM, 100) == 4, "the heat cap is below Min: heat wins");
}

/* The low-battery cap (gov_power). */
static void test_power(void)
{
  gov_power_t   p = { false };
  gov_cluster_t b, l;

  gov_init(&b, big, 8, 1800000);
  gov_init(&l, little, 6, 1416000);
  check(b.khz[gov_power_cap(&b)] == 1008000 && l.khz[gov_power_cap(&l)] == 1008000,
        "the held-down point is 1008 MHz on both clusters");
  check(!gov_power(&p, -1, -1), "no battery readings: never held down");
  check(!gov_power(&p, 50, 3900), "half charged: not held down");
  check(!gov_power(&p, 11, 3700), "11%: not yet");
  check(gov_power(&p, 10, 3700), "10%: held down");
  check(gov_power(&p, 15, 3700), "15%: still held (hysteresis)");
  check(gov_power(&p, 20, 3600), "20% but the cell under 3650 mV: still held");
  check(!gov_power(&p, 20, 3650), "20% and 3650 mV: free again");
  check(gov_power(&p, 60, 3440), "a sagging cell (3440 mV) with a wrong gauge: held down");
  check(gov_power(&p, -1, 3600), "the gauge not known, 3600 mV: still held");
  check(!gov_power(&p, -1, 3700), "the gauge not known, 3700 mV: free");
  check(gov_power(&p, 0, -1), "0% (the board on 28/11, 3.5 V): held down");
  check(gov_power(&p, -1, -1), "no readings at all while held: stays held");
}

int main(void)
{
  test_pll();
  test_load();
  test_thermal();
  test_share();
  test_settings();
  test_power();
  printf("govtest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
