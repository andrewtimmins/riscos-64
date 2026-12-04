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

/* The host test of RKSound's c.pl330 and c.es8316: the cyclic program run
 * by an interpreter of the DMA-330 instructions it uses (decoded from the
 * TRM's encodings, independently of c.pl330's emitter), checking that the
 * ring's words reach the FIFO in order, pass after pass, with an event at
 * each period's end; and the codec's set-up against a register file. */

#include <stdio.h>
#include <string.h>

#include "rksound.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- a DMA-330 channel thread, as far as these instructions go -------------- */

#define RING_BUS 0x10000000u
#define FIFO_BUS 0xFF890024u

static uint32_t ring_words[16 * 2048];
static uint32_t fifo_log[200000];
static unsigned fifo_n, events, event_at[64], bad, waits, flushes;

typedef struct {
  uint32_t sar, dar, ccr, lc[2], data;
} chan_t;

static uint32_t rd32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Runs up to steps instructions; returns false on anything unexpected. */
static bool run(const uint8_t *code, size_t len, unsigned steps, unsigned periph, unsigned ev)
{
  chan_t   c = { 0, 0, 0, { 0, 0 }, 0 };
  size_t   pc = 0;

  while (steps-- > 0) {
    uint8_t op;
    if (pc >= len)
      return false;
    op = code[pc];
    if (op == PL330_DMAMOV) {
      uint32_t v = rd32(code + pc + 2);
      if (code[pc + 1] == 0) c.sar = v;
      else if (code[pc + 1] == 1) c.ccr = v;
      else if (code[pc + 1] == 2) c.dar = v;
      else return false;
      pc += 6;
    } else if ((op & 0xFDu) == 0x20u) {                  /* DMALP lc */
      c.lc[(op >> 1) & 1u] = code[pc + 1];
      pc += 2;
    } else if (op == 0x28u || op == 0x2Cu || op == 0x38u || op == 0x3Cu) {   /* DMALPEND */
      unsigned lc = (op >> 2) & 1u;
      bool     nf = (op & 0x10u) != 0;
      if ((op & 0x03u) != 0)
        return false;                   /* no condition wanted */
      if (!nf || c.lc[lc] != 0) {
        if (nf)
          c.lc[lc]--;
        pc -= code[pc + 1];
      } else {
        pc += 2;
      }
    } else if (op == PL330_DMAWFP_B) {
      if ((code[pc + 1] >> 3) != periph)
        bad++;
      waits++;
      pc += 2;
    } else if (op == PL330_DMALD) {
      uint32_t at = (c.sar - RING_BUS) / 4u;
      if (at >= sizeof ring_words / 4)
        return false;
      c.data = ring_words[at];
      if ((c.ccr & 1u) != 0)
        c.sar += 4u << ((c.ccr >> 1) & 7u) >> 2;
      pc += 1;
    } else if (op == PL330_DMASTP_B) {
      if ((code[pc + 1] >> 3) != periph || c.dar != FIFO_BUS)
        bad++;
      fifo_log[fifo_n++] = c.data;
      if (fifo_n == sizeof fifo_log / 4)
        return true;                    /* enough seen */
      pc += 2;
    } else if (op == PL330_DMAFLUSHP) {
      if ((code[pc + 1] >> 3) != periph || fifo_n != 0)
        bad++;                          /* once, before any request */
      flushes++;
      pc += 2;
    } else if (op == PL330_DMASEV) {
      if ((code[pc + 1] >> 3) != ev)
        bad++;
      if (events < 64)
        event_at[events] = fifo_n;
      events++;
      pc += 2;
    } else if (op == PL330_DMAEND) {
      return true;
    } else {
      printf("  unknown instruction &%02X at %zu\n", op, pc);
      return false;
    }
  }
  return true;
}

static void test_program(unsigned periods, unsigned words)
{
  uint8_t code[1024];
  size_t  len;
  char    what[120];
  bool    ordered = true, evenly = true;

  memset(code, 0, sizeof code);
  for (unsigned i = 0; i < periods * words; i++)
    ring_words[i] = 0xA0000000u + i;
  fifo_n = events = bad = waits = flushes = 0;
  len = pl330_cyclic_program(code, sizeof code, RING_BUS, FIFO_BUS, periods, words, 2, 0, true);
  snprintf(what, sizeof what, "a program for %u periods of %u words is made", periods, words);
  check(len > 0, what);
  if (len == 0)
    return;
  check(code[0] == PL330_DMAMOV && code[1] == 1 && rd32(code + 2) == pl330_ccr(true),
        "it sets CCR first");
  check(code[len - 1] == PL330_DMAEND, "it ends with DMAEND");
  /* Two and a half passes of the ring. */
  (void)run(code, len, 2000000u, 2, 0);
  for (unsigned i = 0; i < fifo_n && ordered; i++)
    if (fifo_log[i] != 0xA0000000u + (i % (periods * words)))
      ordered = false;
  snprintf(what, sizeof what, "%u periods of %u words: every word in order, pass after pass",
           periods, words);
  check(fifo_n >= 2u * periods * words && ordered, what);
  for (unsigned e = 0; e < events && e < 64; e++)
    if (event_at[e] != (e + 1u) * words)
      evenly = false;
  check(evenly && events >= 2u * periods, "an event at the end of each period");
  check(waits >= fifo_n && waits <= fifo_n + 1u, "each word waited for");
  check(flushes == 1, "the peripheral flushed once, before the first request");
  check(bad == 0, "the peripheral, FIFO and event as asked");
}

/* --- the codec ---------------------------------------------------------------- */

static uint8_t  regs[128];
static unsigned writes, delays_ms, fail_at = 1000;

static bool reg_write(void *ctx, unsigned reg, uint8_t value)
{
  (void)ctx;
  if (writes++ == fail_at)
    return false;
  regs[reg & 127] = value;
  return true;
}

static void delay(void *ctx, unsigned ms)
{
  (void)ctx;
  delays_ms += ms;
}

int main(void)
{
  uint8_t  code[256];
  uint32_t i0, i1;

  test_program(4, 256);
  test_program(8, 1024);
  test_program(16, 512);
  test_program(5, 300);                 /* 300 = 2 * 150 */
  check(pl330_cyclic_program(code, sizeof code, RING_BUS, FIFO_BUS, 16, 70001, 2, 0, true) == 0,
        "words that will not split into two loop counts are refused");
  check(pl330_cyclic_program(code, 20, RING_BUS, FIFO_BUS, 4, 256, 2, 0, true) == 0,
        "a program too big for its space is refused");
  check((pl330_ccr(true) & ((1u << 9) | (1u << 23))) == ((1u << 9) | (1u << 23)) &&
        (pl330_ccr(false) & ((1u << 9) | (1u << 23))) == 0, "non-secure access when asked");

  pl330_dmago(0, 0x12345678u, true, &i0, &i1);
  check(i0 == (0xA2u << 16) && i1 == 0x12345678u, "DMAGO (non-secure) for channel 0 on the manager");
  pl330_dmago(3, 0, false, &i0, &i1);
  check(i0 == ((3u << 24) | (0xA0u << 16)), "DMAGO for channel 3");
  pl330_dmakill(2, &i0, &i1);
  check(i0 == ((0x01u << 16) | (2u << 8) | 1u), "DMAKILL on channel 2's thread");

  memset(regs, 0, sizeof regs);
  check(es8316_start(reg_write, delay, NULL, 12), "the codec is set up");
  check(regs[ES8316_RESET] == 0x80 && delays_ms >= 35, "reset, then the state machine on");
  check((regs[ES8316_SERDATA1] & 0x80) == 0, "a slave");
  check(regs[ES8316_SERDATA_DAC] == 0x0C, "16-bit I2S into the DAC");
  check(regs[ES8316_DAC_PDN] == 0x00 && regs[ES8316_HPMIX_PDN] == 0x00, "DACs and mixers on");
  check(regs[ES8316_HPMIX_SWITCH] == 0x88, "the DACs into the headphone mixers");
  check(regs[ES8316_CPHP_OUTEN] == 0x66, "the headphone drivers on");
  check(regs[ES8316_CPHP_ICAL_VOL] == 0x00, "the outputs' current calibration on, 0 dB");
  check(regs[ES8316_CPHP_PDN2] == 0x02 && regs[ES8316_CPHP_PDN1] == 0x02 && regs[ES8316_SYS_PDN] == 0x26,
        "charge pump, driver bias and references on");
  check(es8316_headphones(reg_write, NULL, false) && regs[ES8316_CPHP_OUTEN] == 0 &&
        regs[ES8316_CPHP_ICAL_VOL] == 0x88, "the headphone outputs off");
  check(es8316_headphones(reg_write, NULL, true) && regs[ES8316_CPHP_OUTEN] == 0x66 &&
        regs[ES8316_CPHP_ICAL_VOL] == 0x00, "and on again");
  check(regs[ES8316_DAC_VOLL] == 12 && regs[ES8316_DAC_VOLR] == 12, "the volume set (-6 dB)");
  check(regs[ES8316_DAC_SET1] == 0x10, "unmuted");
  check(es8316_mute(reg_write, NULL, true) && regs[ES8316_DAC_SET1] == 0x30, "muted");
  check(es8316_volume(reg_write, NULL, 500) && regs[ES8316_DAC_VOLL] == 0xC0,
        "the volume no lower than -96 dB");
  check(es8316_stop(reg_write, NULL) && regs[ES8316_SYS_PDN] == 0x3F && regs[ES8316_CLKSW] == 0,
        "stopped: powered down");
  writes = 0;
  fail_at = 3;
  check(!es8316_start(reg_write, delay, NULL, 0), "a failed write fails the set-up");

  /* The capture side (Doc.Plans.AudioInput 4). */
  {
    size_t   len = pl330_cyclic_rx_program(code, sizeof code, RING_BUS, FIFO_BUS, 8, 2048, 3, true);
    unsigned ldp = 0, st = 0, sev = 0;
    check(len > 0 && code[0] == PL330_DMAMOV && code[1] == 1 && rd32(code + 2) == pl330_ccr_rx(true),
          "the receive program: CCR first");
    check(code[6] == PL330_DMAMOV && code[7] == 0 && rd32(code + 8) == FIFO_BUS,
          "  SAR the FIFO");
    check((pl330_ccr_rx(false) & 1u) == 0 && (pl330_ccr_rx(false) & (1u << 14)) != 0,
          "  source fixed, destination incrementing");
    for (size_t i = 0; i + 1 < len; i++) {
      if (code[i] == PL330_DMALDP_B && code[i + 1] == (3u << 3))
        ldp++;
      if (code[i] == PL330_DMAST)
        st++;
      if (code[i] == PL330_DMASEV)
        sev++;
    }
    check(ldp == 8 && st >= 8 && sev == 0, "  a load from the peripheral and a store each period, no event");
    check(code[len - 1] == PL330_DMAEND, "  it ends with DMAEND");
  }
  {
    unsigned pga, adc;
    es8316_gain_split(0, &pga, &adc);
    check(pga == 1 && adc == 0, "0 dB: PGA 0 dB, ADC 0 dB");
    es8316_gain_split(24 * 16, &pga, &adc);
    check(pga == 10 && adc == 0 && es8316_gain_join(pga, adc) == 24 * 16, "+24 dB: the PGA's most");
    es8316_gain_split(17 * 16, &pga, &adc);
    check(pga == 7 && es8316_gain_join(pga, adc) == 16 * 16, "+17 dB: +16 on the PGA (none over)");
    es8316_gain_split(-10 * 16, &pga, &adc);
    check(pga == 1 && adc == 20 && es8316_gain_join(pga, adc) == -10 * 16, "-10 dB: on the ADC");
    es8316_gain_split(-200 * 16, &pga, &adc);
    check(adc == 0xC0, "no lower than -96 dB");
    memset(regs, 0, sizeof regs);
    fail_at = 1000;
    writes = 0;
    check(es8316_capture(reg_write, NULL, true, ES8316_INPUT_MIC1_BOOST) &&
          regs[ES8316_ADC_PDN_LINSEL] == 0x20 && regs[ES8316_SYS_PDN] == 0 &&
          regs[ES8316_SERDATA_ADC] == 0x0C && regs[ES8316_ADCOSR] == 0x20,
          "capture on: MIC1 boosted, ADC and mic bias powered, 16 bits, oversampling 32");
    check(es8316_capture(reg_write, NULL, false, ES8316_INPUT_MIC1) &&
          regs[ES8316_ADC_PDN_LINSEL] == 0xC0 && regs[ES8316_SYS_PDN] == 0x26,
          "capture off: the ADC and mic bias down, playback's references kept");
  }

  printf("rksoundtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
