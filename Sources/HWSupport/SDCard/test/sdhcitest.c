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
/* sdhcitest: c.sdhci against a model of a standard SDHCI 3.00 (the Pi 5's
 * sdio1) with an SD card behind it and a HAL that moves its signalling
 * (HAL_StorageControl).  The card reads its blocks right only when the
 * bus is as it is: the host's 1.8 V Signaling Enable and the HAL's rail as
 * the card signals, Host Control 2's UHS mode as the card's, the clock
 * within the mode's, and SDR104 (or SDR50 where the capabilities ask)
 * tuned.  Checks the UHS-I path end to end, and each way it can fail
 * falling back to high speed at 3.3 V with the card's data still right. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "sd.h"
#include "sdcard.h"
#include "sdhci.h"
#include "swis.h"

static unsigned failures, checks;
static bool     verbose;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

#define SECTORS 8192u                       /* 4 MB */
#define BASE_HZ 200000000u

static struct {
  uint32_t reg[0x100 / 4];
  long     clock;
  /* the card */
  unsigned state;                           /* 0 idle, 1 ready, 2 ident, 3 stby, 4 tran */
  bool     app;
  bool     uhs_card;                        /* answers S18A */
  bool     switching;                       /* CMD11 taken: DAT held low until 1.8 V */
  bool     v18;                             /* signals at 1.8 V */
  unsigned mode;                            /* CMD6 group 1: 0 SDR12 .. 3 SDR104 */
  bool     wide;
  unsigned acmd41s;
  /* faults */
  bool     cmd11_refused, dat_stays_low, tuning_fails, data_bad_at_speed;
  /* the HAL */
  unsigned rail_mv;
  unsigned power_cycles;
  bool     hal_can;
  /* data */
  uint8_t *mem;
  uint32_t buf[128 * 128];
  unsigned buf_n, buf_at, block_words, blocks_left;
  unsigned tunings;
  unsigned cmds[400], ncmd;
} m;

/* --- the stubs c.sdhci links against ---------------------------------------- */

void modlog_say(const char *line)
{
  if (verbose)
    printf("  %s\n", line);
}

uint64_t platform_timer_frequency(void)
{
  return 54000000u;
}

long sdhci_test_now_cs(void)
{
  return m.clock++ / 8;
}

static void power_cycle(void)
{
  m.state = 0;
  m.app = false;
  m.switching = false;
  m.v18 = false;
  m.mode = 0;
  m.wide = false;
  m.acmd41s = 0;
  m.rail_mv = 3300;
  m.power_cycles++;
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror refused = { 1, "not in the model" };
  va_list ap;

  (void)mask;
  if (swi == OS_Futex)
    return NULL;
  if (swi != OS_Hardware)
    return &refused;                        /* no DMA area: PIO */
  va_start(ap, mask);
  long  device = va_arg(ap, long), reason = va_arg(ap, long), arg = va_arg(ap, long);
  (void)va_arg(ap, long);
  (void)va_arg(ap, long);
  long  entry = va_arg(ap, long);
  long *out = va_arg(ap, long *);
  va_end(ap);
  *out = 0;
  if (entry != 146 || device != 0 || !m.hal_can)
    return NULL;
  switch (reason) {
  case 0: *out = 3; break;                  /* QUERY: voltage and power */
  case 2:                                   /* VOLTAGE */
    if (arg == 1800 || arg == 3300) {
      m.rail_mv = (unsigned)arg;
      *out = 1;
    }
    break;
  case 3: power_cycle(); *out = 1; break;   /* POWER */
  default: break;
  }
  return NULL;
}

/* --- the controller -------------------------------------------------------- */

#define R(at) m.reg[(at) / 4]

static uint32_t card_hz(void)
{
  uint32_t c1 = R(SDHCI_CONTROL1);
  uint32_t n = ((c1 >> 8) & 0xFFu) | (((c1 >> 6) & 3u) << 8);
  return n == 0 ? BASE_HZ : BASE_HZ / (2u * n);
}

/* Whether a block would come through as it is. */
static bool bus_good(void)
{
  static const uint32_t max_hz[4] = { 25000000u, 50000000u, 100000000u, 208000000u };
  uint32_t hc2 = R(SDHCI_CONTROL2);
  bool     host18 = (hc2 & HC2_1V8) != 0;

  if (m.v18 != host18 || (m.v18 && m.rail_mv != 1800) || (!m.v18 && m.rail_mv != 3300))
    return false;
  if (card_hz() > max_hz[m.mode])
    return false;
  if (m.mode >= 2) {
    if (((hc2 >> 16) & 7u) != m.mode)
      return false;
    if ((hc2 & HC2_SAMPLING_CLOCK) == 0)
      return false;
    if (m.data_bad_at_speed)
      return false;
  }
  return true;
}

static uint32_t status_now(void)
{
  uint32_t levels = 0xFu;

  if (m.switching) {
    bool clk = (R(SDHCI_CONTROL1) & CONTROL1_CLK_EN) != 0;
    if (!m.dat_stays_low && clk && m.rail_mv == 1800 && (R(SDHCI_CONTROL2) & HC2_1V8) != 0) {
      m.switching = false;
      m.v18 = true;
    } else
      levels = 0;
  }
  return (levels << 20) | (m.buf_n > m.buf_at ? STATUS_READ_READY : 0u);
}

static void irq(uint32_t bits)
{
  R(SDHCI_INTERRUPT) |= bits;
}

static void respond(uint32_t r0)
{
  R(SDHCI_RESP0) = r0;
  irq(INT_CMD_DONE);
}

static void no_answer(void)
{
  irq(INT_ERR | INT_CTO_ERR);
}

static void status_block(const uint8_t b[64])
{
  memcpy(m.buf, b, 64);
  m.buf_n = 16;
  m.buf_at = 0;
  m.block_words = 16;
  m.blocks_left = 1;
  irq(INT_READ_RDY);
}

static void cmd6(uint32_t arg)
{
  uint8_t  b[64];
  unsigned want = arg & 0xFu;
  unsigned support = 0x8003u | (m.uhs_card && m.v18 ? 0x000Cu : 0u);
  unsigned result = 0;

  memset(b, 0, sizeof b);
  b[12] = (uint8_t)(support >> 8);          /* FG1INFO1 (bit 408) */
  b[13] = (uint8_t)support;                 /* FG1INFO0 (bit 400) */
  if (want == 0xFu)
    result = m.mode;
  else if ((support & (1u << want)) != 0) {
    result = want;
    if (arg & (1u << 31))
      m.mode = want;
  } else
    result = 0xFu;
  b[16] = (uint8_t)result;                  /* FG1RESULT (bit 376) */
  status_block(b);
}

static void run(uint32_t cmdtm)
{
  unsigned idx = (cmdtm >> 24) & 0x3Fu;
  uint32_t arg = R(SDHCI_ARG1);
  bool     app = m.app;

  if (m.ncmd < sizeof m.cmds / sizeof m.cmds[0])
    m.cmds[m.ncmd++] = app ? 100 + idx : idx;
  m.app = false;
  if (m.switching && idx != 11) {
    no_answer();                            /* the card is mid switch */
    return;
  }
  if (app) {
    switch (idx) {
    case 41: {
      uint32_t ocr = 0x00FF8000u;
      m.acmd41s++;
      if (m.acmd41s >= 2) {
        ocr |= (1u << 31) | (1u << 30);
        if ((arg & (1u << 24)) != 0 && m.uhs_card && !m.v18)
          ocr |= 1u << 24;
        m.state = 1;
      }
      R(SDHCI_RESP0) = ocr;
      irq(INT_CMD_DONE);
      return;
    }
    case 6:  m.wide = (arg & 3u) == 2; respond(0x920); return;
    case 13: {
      uint8_t b[64];
      memset(b, 0, sizeof b);
      respond(0x920);
      status_block(b);
      return;
    }
    default: no_answer(); return;
    }
  }
  switch (idx) {
  case 0:  power_cycle(); m.power_cycles--; R(SDHCI_INTERRUPT) |= INT_CMD_DONE; return;
  case 8:  respond(arg & 0xFFFu); return;
  case 55: m.app = true; respond(0x120); return;
  case 2:
    R(SDHCI_RESP0) = 0x11111111u; R(SDHCI_RESP1) = 0x22222222u;
    R(SDHCI_RESP2) = 0x33333333u; R(SDHCI_RESP3) = 0x00444444u;
    m.state = 2;
    irq(INT_CMD_DONE);
    return;
  case 3:  m.state = 3; respond(0x12340000u); return;
  case 9:
    /* CSD version 2 (csd[3] bits 23:22 = 1), C_SIZE so the card has
     * SECTORS sectors, and command class 10 (switch, csd[2] bit 22). */
    R(SDHCI_RESP3) = 1u << 22;
    R(SDHCI_RESP2) = 1u << 22;
    R(SDHCI_RESP1) = ((SECTORS / 1024u) - 1u) << 8;
    R(SDHCI_RESP0) = 0;
    irq(INT_CMD_DONE);
    return;
  case 7:  m.state = 4; respond(0x700); irq(INT_DATA_DONE); return;
  case 16: respond(0x900); return;
  case 11:
    if (m.cmd11_refused || !m.uhs_card) {
      no_answer();
      return;
    }
    m.switching = true;
    respond(0x900);
    return;
  case 6:  respond(0x900); cmd6(arg); return;
  case 19:
    respond(0x900);
    if ((R(SDHCI_CONTROL2) & HC2_EXEC_TUNING) != 0) {
      irq(INT_READ_RDY);
      if (++m.tunings >= 12u) {
        R(SDHCI_CONTROL2) &= ~HC2_EXEC_TUNING;
        if (!m.tuning_fails)
          R(SDHCI_CONTROL2) |= HC2_SAMPLING_CLOCK;
      }
    }
    return;
  case 12: respond(0x900); return;
  case 17:
  case 18: {
    uint32_t count = idx == 18 ? R(SDHCI_BLKSIZECNT) >> 16 : 1u;
    respond(0x900);
    check((uint64_t)arg + count <= SECTORS, "a read inside the card");
    if (!bus_good()) {
      irq(INT_ERR | INT_DCRC_ERR);
      return;
    }
    memcpy(m.buf, m.mem + (uint64_t)arg * 512u, count * 512u);
    m.buf_n = count * 128u;
    m.buf_at = 0;
    m.block_words = 128;
    m.blocks_left = count;
    irq(INT_READ_RDY);
    return;
  }
  default:
    no_answer();
    return;
  }
}

uint32_t sdhci_test_read(unsigned at)
{
  if (at == SDHCI_STATUS)
    return status_now();
  if (at == SDHCI_CAPABILITIES)
    return 0x15EAC832u & ~(1u << 19);       /* the Pi 5's, ADMA2 masked: PIO here */
  if (at == SDHCI_CAPABILITIES + 4u)
    return 0x8000A577u;                     /* SDR50, SDR104, DDR50, tuning for SDR50 */
  if (at == SDHCI_DATA) {
    uint32_t w = m.buf_at < m.buf_n ? m.buf[m.buf_at++] : 0;
    if (m.buf_at % m.block_words == 0 && m.buf_at <= m.buf_n && m.blocks_left > 0) {
      m.blocks_left--;
      irq(m.blocks_left > 0 ? INT_READ_RDY : INT_DATA_DONE);
    }
    return w;
  }
  return R(at);
}

void sdhci_test_write(unsigned at, uint32_t v)
{
  switch (at) {
  case SDHCI_INTERRUPT: R(at) &= ~v; return;
  case SDHCI_CMDTM: run(v); return;
  case SDHCI_CONTROL1:
    if (v & CONTROL1_SRST_HC) {
      memset(m.reg, 0, sizeof m.reg);
      return;
    }
    v &= ~(CONTROL1_SRST_CMD | CONTROL1_SRST_DATA);
    if (v & CONTROL1_CLK_INTLEN)
      v |= CONTROL1_CLK_STABLE;
    R(at) = v;
    return;
  case SDHCI_CONTROL2:
    R(at) = (R(at) & 0xFFFFu) | (v & 0xFFFF0000u);
    if (v & HC2_EXEC_TUNING)
      m.tunings = 0;
    return;
  default:
    R(at) = v;
    return;
  }
}

/* --- the tests ------------------------------------------------------------- */

static void fresh(bool uhs_card, bool hal_can, int want)
{
  uint8_t *mem = m.mem;

  memset(&m, 0, sizeof m);
  m.mem = mem;
  m.uhs_card = uhs_card;
  m.hal_can = hal_can;
  m.rail_mv = 3300;
  sdhci_write_gap_wanted = false;
  sdhci_standard = true;
  sdhci_dma_allowed = false;
  sdhci_uhs_want = want;
}

static bool reads_right(void)
{
  static uint8_t got[64 * 512];
  if (sdhci_read(100, 64, got) != NULL)
    return false;
  return memcmp(got, m.mem + 100u * 512u, sizeof got) == 0;
}

int main(int argc, char **argv)
{
  const sdcard_t *c;

  verbose = argc > 1 && strcmp(argv[1], "-v") == 0;
  m.mem = malloc((size_t)SECTORS * 512u);
  for (size_t i = 0; i < (size_t)SECTORS * 512u; i++)
    m.mem[i] = (uint8_t)(i * 2654435761u >> 13);

  /* SDR50, the default: 1.8 V, tuned, 100 MHz, data right. */
  fresh(true, true, DWMMC_UHS_SDR50);
  check(sdhci_start(0, BASE_HZ) == NULL, "SDR50: the card comes up");
  c = sdhci_card();
  check(c->v18 && c->bus_mode == 2 && c->clock == 100000000u, "SDR50: 1.8 V, SDR50, 100 MHz");
  check(m.rail_mv == 1800 && (R(SDHCI_CONTROL2) & HC2_1V8) != 0, "SDR50: rail and host at 1.8 V");
  check((R(SDHCI_CONTROL2) & HC2_SAMPLING_CLOCK) != 0, "SDR50: tuned (the capabilities ask)");
  check(m.power_cycles == 0, "SDR50: no power cycle");
  check(reads_right(), "SDR50: reads right");
  check(strstr(sdhci_uhs_state(), "SDR50") != NULL, "SDR50: said");

  /* SDR104 asked: 200 MHz (divisor 0), tuned. */
  fresh(true, true, DWMMC_UHS_SDR104);
  check(sdhci_start(0, BASE_HZ) == NULL, "SDR104: the card comes up");
  c = sdhci_card();
  check(c->v18 && c->bus_mode == 3 && c->clock == BASE_HZ, "SDR104: 1.8 V, SDR104, 200 MHz");
  check(reads_right(), "SDR104: reads right");

  /* A card that says no to 1.8 V: high speed at 3.3 V, nothing switched. */
  fresh(false, true, DWMMC_UHS_SDR50);
  check(sdhci_start(0, BASE_HZ) == NULL, "no S18A: the card comes up");
  c = sdhci_card();
  check(!c->v18 && c->high_speed && c->clock == 50000000u && m.rail_mv == 3300,
        "no S18A: high speed, 50 MHz, 3.3 V");
  check(reads_right(), "no S18A: reads right");

  /* A HAL that cannot move the rail: S18R never asked. */
  fresh(true, false, DWMMC_UHS_SDR50);
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && m.rail_mv == 3300,
        "no HAL: 3.3 V, never asked");
  check(reads_right(), "no HAL: reads right");

  /* sduhs=off: nothing asked. */
  fresh(true, true, DWMMC_UHS_OFF);
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && sdhci_card()->high_speed,
        "off: high speed at 3.3 V");

  /* Dry run: asked, said, nothing switched. */
  fresh(true, true, DWMMC_UHS_DRY);
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && m.rail_mv == 3300 &&
            strstr(sdhci_uhs_state(), "dry run") != NULL,
        "dry run: S18A said, nothing switched");
  check(reads_right(), "dry run: reads right");

  /* Faults, each back to high speed at 3.3 V by a power cycle. */
  fresh(true, true, DWMMC_UHS_SDR50);
  m.cmd11_refused = true;
  check(sdhci_start(0, BASE_HZ) == NULL, "CMD11 refused: the card comes up");
  check(!sdhci_card()->v18 && m.rail_mv == 3300 && m.power_cycles == 1 && sdhci_card()->high_speed,
        "CMD11 refused: power cycled, high speed at 3.3 V");
  check(reads_right(), "CMD11 refused: reads right");

  fresh(true, true, DWMMC_UHS_SDR50);
  m.dat_stays_low = true;
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && m.power_cycles == 1 &&
            (R(SDHCI_CONTROL2) & HC2_1V8) == 0 && m.rail_mv == 3300,
        "DAT stays low at 1.8 V: power cycled, 3.3 V on both sides");
  check(reads_right(), "DAT stays low: reads right");

  fresh(true, true, DWMMC_UHS_SDR104);
  m.tuning_fails = true;
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && m.power_cycles == 1 &&
            sdhci_card()->bus_mode == 0 && strstr(sdhci_uhs_state(), "sample point") != NULL,
        "tuning finds no point: power cycled, high speed at 3.3 V, said");
  check(reads_right(), "tuning fails: reads right");

  fresh(true, true, DWMMC_UHS_SDR50);
  m.data_bad_at_speed = true;
  check(sdhci_start(0, BASE_HZ) == NULL && !sdhci_card()->v18 && m.power_cycles == 1,
        "data wrong at speed: power cycled, high speed at 3.3 V");
  check(reads_right(), "data wrong at speed: reads right after");

  printf("sdhcitest: %u checks, %u failed\n", checks, failures);
  free(m.mem);
  return failures != 0;
}
