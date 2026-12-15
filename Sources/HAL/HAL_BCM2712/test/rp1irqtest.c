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

/* rp1irqtest: c.rp1irq, RP1's interrupt controller logic, against a model
 * of the controller (the set and clear aliases applied to the line words,
 * a line's state up while its source is up, a level's acknowledge
 * recorded) and of an MSI-X table.  Every write is logged, so the order of
 * the steps is checked as well as where they end. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "rp1irq.h"

static uint32_t cfg[64], table[64 * 4];
static uint64_t source;                 /* lines whose source is up */
static unsigned iacks[64], direct_writes;
static char     trace[4096];
static int      failures, checks;

#define CHECK(what, cond) do { checks++; if (!(cond)) { failures++; printf("FAIL %s\n", what); } \
                               else printf("ok   %s\n", what); } while (0)

static uint32_t rd(void *ctx, uint32_t off)
{
  (void)ctx;
  if (off == RP1IRQ_STAT_LO || off == RP1IRQ_STAT_HI) {
    uint64_t up = 0;
    for (unsigned n = 0; n < 64; n++)
      if ((source >> n) & 1u)
        up |= 1ull << n;
    return off == RP1IRQ_STAT_LO ? (uint32_t)up : (uint32_t)(up >> 32);
  }
  return cfg[(off & 0x3FFu) / 4u - 2u];
}

static void wr(void *ctx, uint32_t off, uint32_t v)
{
  unsigned n;
  char     line[48];

  (void)ctx;
  if (off >= RP1IRQ_CLR) {
    n = (off - RP1IRQ_CLR - 8u) / 4u;
    cfg[n] &= ~v;
    snprintf(line, sizeof line, "C%u:%X ", n, (unsigned)v);
  } else if (off >= RP1IRQ_SET) {
    n = (off - RP1IRQ_SET - 8u) / 4u;
    if (v & RP1IRQ_IACK)
      iacks[n]++;
    cfg[n] |= v & ~RP1IRQ_IACK;           /* IACK is a strobe, never read back */
    snprintf(line, sizeof line, "S%u:%X ", n, (unsigned)v);
  } else {
    direct_writes++;
    snprintf(line, sizeof line, "W%X ", (unsigned)off);
  }
  strncat(trace, line, sizeof trace - strlen(trace) - 1);
}

static uint32_t trd(void *ctx, uint32_t off) { (void)ctx; return table[off / 4u]; }

static void twr(void *ctx, uint32_t off, uint32_t v)
{
  char line[32];
  (void)ctx;
  table[off / 4u] = v;
  snprintf(line, sizeof line, "T%u.%u ", (unsigned)(off / 16u), (unsigned)(off % 16u));
  strncat(trace, line, sizeof trace - strlen(trace) - 1);
}

static bool before(const char *a, const char *b)
{
  const char *pa = strstr(trace, a), *pb = strstr(trace, b);
  return pa != NULL && pb != NULL && pa < pb;
}

int main(void)
{
  rp1irq_t r;
  bool     ok;

  memset(&r, 0, sizeof r);
  r.rd = rd; r.wr = wr; r.trd = trd; r.twr = twr;
  r.vectors = RP1IRQ_MSIX_LEAST;          /* RP1's table: 61 entries */
  memset(cfg, 0xFF, sizeof cfg);          /* as if the firmware had left things on */
  memset(table, 0xEE, sizeof table);      /* past the table: never written */
  rp1irq_init(&r, 0xFFFFFFF000ull, 5);

  ok = true;
  for (unsigned n = 0; n < 64; n++) {
    bool edge = (RP1IRQ_EDGES >> n) & 1u;
    if ((cfg[n] & RP1IRQ_ENABLE) || ((cfg[n] & RP1IRQ_IACK_EN) != 0) == edge)
      ok = false;
  }
  CHECK("init: every line off; a level's acknowledge enable on, an edge's off", ok);
  CHECK("init: only the set and clear aliases written", direct_writes == 0);
  ok = true;
  for (unsigned n = 0; n < RP1IRQ_MSIX_LEAST; n++)
    if (table[4 * n] != 0xFFFFF000u || table[4 * n + 1] != 0xFFu || table[4 * n + 2] != n ||
        table[4 * n + 3] != RP1IRQ_MSIX_MASK)
      ok = false;
  CHECK("init: each MSI-X entry the doorbell (&FF_FFFFF000), its own number, masked", ok);
  CHECK("init: an entry masked before its address and data change", before("T6.12", "T6.0"));
  ok = true;
  for (unsigned i = 4 * RP1IRQ_MSIX_LEAST; i < 4 * 64; i++)
    if (table[i] != 0xEEEEEEEEu)
      ok = false;
  CHECK("init: nothing written past the table's 61 entries", ok);

  trace[0] = '\0';
  CHECK("enable 6: was off", !rp1irq_enable(&r, 6, true));
  CHECK("enable 6: its word enabled, 5 and 7 untouched",
        (cfg[6] & RP1IRQ_ENABLE) && !(cfg[5] & RP1IRQ_ENABLE) && !(cfg[7] & RP1IRQ_ENABLE));
  CHECK("enable 6: its entry unmasked", table[4 * 6 + 3] == 0);
  CHECK("enable 6 again: was on", rp1irq_enable(&r, 6, true));
  (void)rp1irq_enable(&r, 31, true);
  (void)rp1irq_enable(&r, 3, true);

  source = (1ull << 6) | (1ull << 40);
  CHECK("pending: 6 up and enabled, 40 up but off: 6", rp1irq_pending(&r) == 6);
  source |= 1ull << 3;
  CHECK("pending: 3 and 6 up: the lowest, 3", rp1irq_pending(&r) == 3);
  source = 1ull << 40;
  CHECK("pending: only a disabled line up: none", rp1irq_pending(&r) == RP1IRQ_NONE);

  CHECK("take 6 on CPU 2", rp1irq_take(&r, 2, 6, 1000, 1000));
  CHECK("done 6 on CPU 1, which is not in it: refused, no acknowledge",
        !rp1irq_done(&r, 1, 6) && iacks[6] == 0);
  CHECK("done 6 on CPU 2: a level, acknowledged once", rp1irq_done(&r, 2, 6) && iacks[6] == 1);
  CHECK("done 6 on CPU 2 again: refused", !rp1irq_done(&r, 2, 6) && iacks[6] == 1);
  CHECK("take and done 31 (an edge): never acknowledged",
        rp1irq_take(&r, 0, 31, 1000, 1000) && rp1irq_done(&r, 0, 31) && iacks[31] == 0);

  trace[0] = '\0';
  (void)rp1irq_enable(&r, 3, false);
  CHECK("disable 3: off, its entry masked first", !(cfg[3] & RP1IRQ_ENABLE) &&
        table[4 * 3 + 3] == RP1IRQ_MSIX_MASK && before("T3.12", "C3:1"));

  ok = true;
  for (unsigned i = 0; i < 5; i++)
    ok = ok && rp1irq_take(&r, 0, 6, 5000 + i, 1000) && rp1irq_done(&r, 0, 6);
  CHECK("storm guard: five in a second (the limit) pass", ok);
  CHECK("storm guard: the sixth is refused", !rp1irq_take(&r, 0, 6, 5006, 1000));
  CHECK("storm guard: the line switched off and masked",
        !(cfg[6] & RP1IRQ_ENABLE) && table[4 * 6 + 3] == RP1IRQ_MSIX_MASK && !(r.enabled >> 6 & 1u));
  CHECK("storm guard: the run in progress still ends (acknowledged)", rp1irq_done(&r, 0, 6));
  CHECK("storm guard: enabling it again is refused", !rp1irq_enable(&r, 6, true) &&
        !(cfg[6] & RP1IRQ_ENABLE));
  CHECK("storm guard: a new second counts afresh for other lines",
        rp1irq_take(&r, 0, 31, 9000, 1000) && r.count[31] == 1 && rp1irq_done(&r, 0, 31));

  {
    rp1irq_t x;
    memset(&x, 0, sizeof x);
    x.rd = rd; x.wr = wr; x.ctx = NULL;
    memset(table, 0, sizeof table);
    trace[0] = '\0';
    rp1irq_init(&x, 0, 5);
    (void)rp1irq_enable(&x, 6, true);
    CHECK("INTx (no table): no table writes", strchr(trace, 'T') == NULL);
  }

  printf("rp1irqtest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
