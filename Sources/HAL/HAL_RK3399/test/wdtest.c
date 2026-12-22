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

/* wdtest: c.watchdog on the host, against a model of WDT0 (the DesignWare
 * APB watchdog as c.watchdog's facts give it: CR, TORR, CCVR, CRR, EOI;
 * the enable bit cleared only by SRST_P_WDT0, CRU_SOFTRST20 bit 5; a
 * timeout of 2^(16+TOP) clocks, a reset when the count reaches 0 in reset
 * mode) and the generic counter, with pclk_alive at the 98.99 MHz the
 * Pinebook measured (serial log 11/12/2026).  It walks the arrangement
 * RKBoot and the HAL make (Doc.Plans.PinebookBoot 5): RKBoot arms it
 * first, pats it while it makes progress, leaves it counting for the HAL,
 * which pats it at its entry and arms it again at the end of HAL_Init; a
 * hang anywhere restarts the machine; watchdog_stop stops it. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "halapi.h"
#include "rkio.h"
#include "timer.h"
#include "watchdog.h"

extern hal_watchdog_fn HAL_Watchdog;

static int failures;

#define CHECK(c)                                                                \
  do {                                                                          \
    if (!(c)) {                                                                 \
      printf("wdtest: FAILED line %d: %s\n", __LINE__, #c);                    \
      failures++;                                                               \
    }                                                                           \
  } while (0)

#define CNT_HZ   24000000ull                  /* the RK3399's generic counter */
#define PCLK_HZ  98994189ull                  /* WDT0's clock as measured */
#define WDT      0xFF848000u
#define SOFTRST20 (0xFF760000u + 0x400u + 4u * 20u)

static uint64_t ticks;                         /* the generic counter */
static struct {
  bool     en, irq_mode;
  uint32_t torr;
  uint64_t count;                              /* in pclk clocks, going down */
  uint64_t base;                               /* the count at the last restart */
  uint64_t at;                                 /* ticks at the last restart */
  bool     in_reset;
  unsigned resets;                             /* machine resets it caused */
  unsigned block_resets;
} w;
static char last_log[400];

void hlog(const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  vsnprintf(last_log, sizeof last_log, format, ap);
  va_end(ap);
}

static uint64_t top_clocks(void) { return 1ull << (16u + (w.torr & 15u)); }

/* The model brought up to now: a reset when the count runs out. */
static void advance(void)
{
  uint64_t clocks = (ticks - w.at) * PCLK_HZ / CNT_HZ;

  if (w.en && !w.in_reset) {
    if (clocks >= w.base) {
      w.resets++;
      /* The global reset: the block back to its reset state, as the
       * machine's other registers (a test only needs it to be counted). */
      w.en = false;
      w.count = w.base = 0;
    } else {
      w.count = w.base - clocks;
    }
  }
}

static void restart(void)
{
  w.count = w.base = top_clocks();
  w.at = ticks;
}

uint64_t timer_frequency(void) { return CNT_HZ; }
uint64_t timer_count(void)     { ticks += 24; advance(); return ticks; }   /* 1 us a read */

uint32_t rk_read(uint32_t a)
{
  advance();
  if (a == WDT + 0x08u)
    return (uint32_t)w.count;
  if (a == WDT + 0x00u)
    return (w.en ? 1u : 0u) | (w.irq_mode ? 2u : 0u);
  if (a == WDT + 0x04u)
    return w.torr;
  return 0;
}

void rk_write(uint32_t a, uint32_t v)
{
  advance();
  if (a == SOFTRST20) {
    if ((v & (1u << 21)) != 0) {               /* bit 5's write-enable */
      w.in_reset = (v & (1u << 5)) != 0;
      if (w.in_reset) {
        w.en = false;
        w.torr = 0;
        w.count = 0;
        w.block_resets++;
      }
    }
    return;
  }
  if (w.in_reset)
    return;
  if (a == WDT + 0x00u) {
    if ((v & 1u) != 0 && !w.en)
      restart();
    w.en = w.en || (v & 1u) != 0;              /* cleared only by the block reset */
    w.irq_mode = (v & 2u) != 0;
  } else if (a == WDT + 0x04u) {
    w.torr = v & 0xFFu;
  } else if (a == WDT + 0x0Cu) {
    if (v == 0x76u && w.en)
      restart();
  }
}

static void run_ms(uint64_t ms)                /* time passing with nothing done */
{
  ticks += ms * (CNT_HZ / 1000u);
  advance();
}

int main(void)
{
  uint64_t rate;
  uint32_t ms;
  const hal_watchdog_info_t *info;

  /* RKBoot's first act. */
  rate = watchdog_arm_longest();
  ms = watchdog_longest_ms();
  printf("wdtest: measured %llu Hz, period %u ms\n", (unsigned long long)rate, (unsigned)ms);
  CHECK(rate > PCLK_HZ - PCLK_HZ / 100u && rate < PCLK_HZ + PCLK_HZ / 100u);
  CHECK(ms > 21600u && ms < 21800u);           /* 2^31 clocks at 99 MHz: 21693 ms */
  CHECK(watchdog_counting() && w.torr == 0xFFu && !w.irq_mode && w.block_resets == 1u);

  /* Progress patted for a minute: no reset. */
  for (int i = 0; i < 12; i++) {
    run_ms(5000);
    watchdog_pat();
  }
  CHECK(w.resets == 0u && watchdog_counting());

  /* A step that hangs: still alive 21 s after the last pat, restarted by 22 s. */
  run_ms(21000);
  CHECK(w.resets == 0u);
  run_ms(1000);
  CHECK(w.resets == 1u);

  /* The boot that works: RKBoot arms, pats, enters the HAL 3 s later. */
  w.resets = 0;
  (void)watchdog_arm_longest();
  run_ms(3000);
  watchdog_pat();                              /* RKBoot's last, at the jump */
  run_ms(1);
  watchdog_entry();                            /* the HAL's entry: counting, patted */
  CHECK(strstr(last_log, "counting at the HAL's entry") != NULL);
  CHECK(w.count > (1ull << 31) - PCLK_HZ / 100u);
  run_ms(20000);                               /* HAL entry to HAL_Init's end: 2 s on the board */
  CHECK(w.resets == 0u);
  watchdog_init();                             /* reset and armed again, whoever armed it */
  CHECK(w.block_resets >= 3u && watchdog_counting() && w.torr == 0xFFu);
  CHECK(strstr(last_log, "armed at the end of HAL_Init") != NULL);
  info = (const hal_watchdog_info_t *)HAL_Watchdog(HAL_WATCHDOG_INFO, 0, 0, 0);
  CHECK(info->tickles == 1 && info->max_timeout > 21600 && info->max_timeout < 21800);
  /* The kernel's pats from CPU 0's tick, a second apart, for a minute. */
  for (int i = 0; i < 60; i++) {
    run_ms(1000);
    (void)HAL_Watchdog(HAL_WATCHDOG_TICKLE, (uintptr_t)info->tickles, 0, 0);
  }
  CHECK(w.resets == 0u);
  /* The kernel stopping: restarted. */
  run_ms(22000);
  CHECK(w.resets == 1u);

  /* A gap the old HAL-only arrangement had to have: the HAL's entry patted
   * 21 s after RKBoot's last pat would be too late; at 20 s it is not. */
  w.resets = 0;
  (void)watchdog_arm_longest();
  run_ms(20000);
  watchdog_entry();
  run_ms(20000);
  CHECK(w.resets == 0u);

  /* Off (to U-Boot proper, *Configure Watchdog Off): stays off. */
  watchdog_stop();
  CHECK(!watchdog_counting());
  run_ms(100000);
  CHECK(w.resets == 0u);
  watchdog_pat();                              /* a pat does not start it */
  CHECK(!watchdog_counting());
  watchdog_entry();                            /* the HAL booted by U-Boot proper */
  CHECK(strstr(last_log, "off at the HAL's entry") != NULL);

  printf("wdtest: RKBoot's arm, pats and hang reset, the HAL's entry pat and re-arm, the "
         "kernel's pats, stop: %s\n", failures == 0 ? "all passed" : "FAILED");
  return failures == 0 ? 0 : 1;
}
