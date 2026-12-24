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

/* dwmmctest: c.dwmmc against a model of a DesignWare MSHC with an SD
 * card behind it: the controller's registers as the databook describes
 * them (START_CMD, RINTSTS write-one-to-clear, the FIFO and its count in
 * STATUS), and a card that answers the SD bring-up and moves blocks. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dwmmc.h"
#include "kernel.h"
#include "sd.h"
#include "sdcard.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- the model ----------------------------------------------------------- */

#define SECTORS   65536u                   /* a 32 MB card */
#define DEPTH     256u

static struct {
  uint32_t reg[DW_REGS_SIZE / 4];
  long     clock;
  bool     card;                           /* a card in the slot */
  bool     sdhc;
  bool     app;                            /* the last command was CMD55 */
  unsigned op_cond_busy;                   /* ACMD41s answered busy first */
  bool     selected;
  uint32_t rca;
  uint8_t *mem;
  /* the transfer in progress */
  bool     reading, writing;
  uint64_t at;                             /* byte address on the card */
  uint32_t left;                           /* bytes still to move */
  bool     multi;
  uint32_t fifo[8192];
  unsigned fifo_n, fifo_head;
  uint32_t written;                        /* words taken for the block */
  /* faults */
  uint64_t crc_sector;                     /* a data CRC error reading it */
  bool     crc_on;
  unsigned clkdiv_sets[8], nclk;
  unsigned commands[64], ncmd;
  uint32_t ctype;
  /* the IDMAC */
  bool     polled;                         /* PLDMND written since the last DMA */
  bool     descs_cleaned;                  /* the descriptors cleaned since then */
  unsigned dma_runs, dma_faults_to_give;   /* IDMAC faults to raise, one a transfer */
  bool     dma_hang;                       /* the IDMAC never finishes */
  bool     no_ri;                          /* finishes, but leaves TI/RI clear */
  unsigned fifo_accesses;                  /* data port reads and writes */
  unsigned cleans, invalidates;
  unsigned max_descriptors;
  /* UHS-I (uhs_model): the card's signalling and bus mode, the HAL's
   * rail, clock and phases, and faults by clock */
  bool     card_v18, dat0_low;
  unsigned hal_mv;
  uint32_t clk_sdmmc;
  uint32_t sample, drive;
  unsigned bus_fn;
  uint8_t  status64[64];
  const uint8_t *src;                      /* a short data block's source, not the card */
  uint32_t crc_above_hz;                   /* data reads fail (DCRC) above this card clock */
  unsigned crc_next;                       /* the next n data reads fail */
  unsigned cmd6_switches[8], nswitch;
  unsigned tunings;
  bool     sm_stuck;                       /* a failed tuning block left the data state machine busy */
  bool     need_update;                    /* a controller reset wants a clock update command */
  /* a card that stops answering (23/12/2026, the Pinebook Pro at SDR104):
   * dead answers no command and holds DAT0 low until its power is cycled
   * (dead_forever: not even then); no_cmd6 answers all but CMD6 */
  bool     dead, dead_forever, no_cmd6;
  unsigned power_cycles;
} m;

/* The UHS-I model: the HAL answers, the card says S18A, and CMD6/CMD19
 * are answered. */
static bool uhs_model;
static bool card_offers_sdr104 = true;
/* Which sample phases read the tuning block, by card clock and drive
 * phase (deg: the sample point in degrees of the card's clock). */
static bool (*window)(uint32_t hz, unsigned drive, unsigned deg);
static char said[8192];                    /* sd_say_later's lines */

void sd_say_later(const char *line)
{
  size_t n = strlen(said);
  if (n + strlen(line) + 2 < sizeof said) {
    strcpy(said + n, line);
    strcat(said, "\n");
  }
}

static uint32_t model_card_hz(void)
{
  uint32_t ciu = m.clk_sdmmc / 2u, div = m.reg[DW_CLKDIV / 4] & 0xFFu;
  return div == 0 ? ciu : ciu / (2u * div);
}

static unsigned sample_degrees(void)
{
  uint32_t hz = model_card_hz();
  uint64_t period_ps = hz != 0 ? 1000000000000ull / hz : 1;
  unsigned delay = (m.sample >> 2) & 0xFFu;
  return ((m.sample & 3u) * 90u + (unsigned)((uint64_t)delay * 60u * 360u / period_ps)) % 360u;
}

static const uint8_t tuning_block[64] = {
  0xFF, 0x0F, 0xFF, 0x00, 0xFF, 0xCC, 0xC3, 0xCC, 0xC3, 0x3C, 0xCC, 0xFF, 0xFE, 0xFF, 0xFE, 0xEF,
  0xFF, 0xDF, 0xFF, 0xDD, 0xFF, 0xFB, 0xFF, 0xFB, 0xBF, 0xFF, 0x7F, 0xFF, 0x77, 0xF7, 0xBD, 0xEF,
  0xFF, 0xF0, 0xFF, 0xF0, 0x0F, 0xFC, 0xCC, 0x3C, 0xCC, 0x33, 0xCC, 0xCF, 0xFF, 0xEF, 0xFF, 0xEE,
  0xFF, 0xFD, 0xFF, 0xFD, 0xDF, 0xFF, 0xBF, 0xFF, 0xBB, 0xFF, 0xF7, 0xFF, 0xF7, 0x7F, 0x7B, 0xDE,
};
static const uint8_t junk_block[64] = { 0x12, 0x34 };

/* The model HAL (c.dwmmc's hal_sdctl): the RK3399's PLLs as the Pinebook
 * Pro might have them (GPLL 594, CPLL 800, NPLL 1000 MHz). */
long dw_test_hal(uint32_t reason, uintptr_t arg, uint32_t *out)
{
  if (!uhs_model)
    return 0;
  switch (reason) {
    case 0: return 15;
    case 1:
      if (out != NULL) {
        memset(out, 0, 10 * sizeof *out);
        out[0] = m.hal_mv == 1800u ? 1800u : 3000u;
        out[6] = m.clk_sdmmc;
      }
      return 1;
    case 2: m.hal_mv = (unsigned)arg; return 1;
    case 3:                                /* power: the card back to 3.3 V, deselected */
      m.power_cycles++;
      if (!m.dead_forever)
        m.dead = m.no_cmd6 = false;
      m.hal_mv = 3300u;
      m.card_v18 = false;
      m.dat0_low = false;
      m.selected = false;
      m.bus_fn = 0;
      return 1;
    case 4: {
      static const uint32_t plls[3] = { 594000000u, 800000000u, 1000000000u };
      uint32_t best = 0;
      for (unsigned i = 0; i < 3u; i++) {
        uint32_t div = (uint32_t)((plls[i] + arg - 1u) / arg);
        if (div >= 1u && div <= 128u && plls[i] / div > best)
          best = plls[i] / div;
      }
      m.clk_sdmmc = best;
      return (long)best;
    }
    case 5:
      if ((arg & (1u << 16)) != 0)
        m.drive = (uint32_t)arg & 3u;
      else
        m.sample = (uint32_t)arg & 0xFFFFu;
      return 1;
    default:
      return 0;
  }
}

/* A data fault due now: a read at a clock above crc_above_hz, or one of
 * the next crc_next. */
static bool uhs_read_fails(void)
{
  if (!uhs_model)
    return false;
  if (m.crc_next > 0) {
    m.crc_next--;
    return true;
  }
  return m.crc_above_hz != 0 && model_card_hz() > m.crc_above_hz;
}

/* The memory the driver is given for the IDMAC, and its "physical"
 * addresses: the descriptors' page at DESC_PHYS, the buffer's pages
 * scattered over BUF_PHYS's megabyte in another order than the driver
 * sees them, so that each descriptor must carry its own page's address. */
#define DESC_PHYS 0x40000000u
#define BUF_PHYS  0x50000000u
#define PAGES     256u
static bool      model_dma = true;         /* HCON says there is an IDMAC */
static uint32_t  model_hcon_extra;
static uint32_t  dma_descs[1024];
static uint8_t   dma_buffer[PAGES * 4096u];
static unsigned  page_at[PAGES];           /* physical page of each of the driver's */
static unsigned  claims;

static unsigned perm(unsigned i)
{
  return (i * 37u + 11u) % PAGES;
}

const char *dw_test_dma_claim(void **descriptors, uint32_t *descriptors_phys, void **buffer,
                              uint32_t *page_phys, unsigned pages)
{
  claims++;
  check(pages == PAGES, "the IDMAC asks for 256 pages: 1 MB");
  *descriptors = dma_descs;
  *descriptors_phys = DESC_PHYS;
  *buffer = dma_buffer;
  for (unsigned i = 0; i < pages; i++) {
    page_at[i] = perm(i);
    page_phys[i] = BUF_PHYS + perm(i) * 4096u;
  }
  return NULL;
}

void dw_test_cache(const void *p, size_t n, int op)
{
  const uint8_t *b = p;
  if (op == 0 || op == 1)
    m.cleans++;
  if (op == 1 || op == 2)
    m.invalidates++;
  if (op == 0 && b >= (const uint8_t *)dma_descs && b < (const uint8_t *)dma_descs + sizeof dma_descs &&
      n >= 16)
    m.descs_cleaned = true;
}

/* A "physical" address of the buffer to where the driver sees it. */
static uint8_t *dma_host(uint32_t phys, uint32_t size)
{
  unsigned page;
  if (phys < BUF_PHYS || phys >= BUF_PHYS + PAGES * 4096u || (phys & 0xFFFu) + size > 4096u)
    return NULL;
  page = (phys - BUF_PHYS) / 4096u;
  for (unsigned i = 0; i < PAGES; i++)
    if (page_at[i] == page)
      return dma_buffer + i * 4096u + (phys & 0xFFFu);
  return NULL;
}

long dw_test_now_cs(void)
{
  return m.clock++ / 4;
}

static void set_int(uint32_t bits)
{
  m.reg[DW_RINTSTS / 4] |= bits;
}

static uint32_t sd_r1(void)
{
  return 0x00000900u;                      /* READY_FOR_DATA, state tran */
}

static void respond(uint32_t r)
{
  m.reg[DW_RESP0 / 4] = r;
}

/* A long response: the 120 bits of the register over bits 127 to 8, and a
 * CRC byte below, as the controller hands it over. */
static void respond_long(const uint32_t reg127_8[4])
{
  m.reg[DW_RESP0 / 4] = (reg127_8[0] << 8) | 0x01u;
  m.reg[DW_RESP1 / 4] = (reg127_8[1] << 8) | (reg127_8[0] >> 24);
  m.reg[DW_RESP2 / 4] = (reg127_8[2] << 8) | (reg127_8[1] >> 24);
  m.reg[DW_RESP3 / 4] = (reg127_8[3] << 8) | (reg127_8[2] >> 24);
}

static void fill_fifo(void)
{
  while (m.reading && m.left > 0 && m.fifo_n < DEPTH) {
    uint32_t w;
    if (m.crc_on && m.at / 512u == m.crc_sector) {
      set_int(DW_INT_DCRC);
      m.reading = false;
      return;
    }
    memcpy(&w, m.src != NULL ? m.src + m.at : m.mem + m.at, 4);
    m.fifo[(m.fifo_head + m.fifo_n) % 8192u] = w;
    m.fifo_n++;
    m.at += 4;
    m.left -= 4;
  }
  if (m.reading && m.left == 0) {
    m.reading = false;
    set_int(DW_INT_DTO | (m.multi ? DW_INT_ACD : 0u));
  }
}

/* A data command with the IDMAC enabled: the chain walked and checked,
 * and the data moved at once. */
static void run_dma(bool write)
{
  uint32_t at = m.reg[DW_DBADDR / 4], total = 0;
  unsigned n = 0;
  bool     ok = true;

  m.dma_runs++;
  check(at == DESC_PHYS, "DBADDR is the descriptors' page");
  check(m.polled, "a poll demand before the command");
  check(m.descs_cleaned, "the descriptors cleaned to memory before the IDMAC reads them");
  check((m.reg[DW_BMOD / 4] & DW_BMOD_FB) != 0, "fixed bursts");
  m.polled = m.descs_cleaned = false;
  if (m.dma_faults_to_give > 0) {
    m.dma_faults_to_give--;
    m.reg[DW_IDSTS / 4] |= DW_IDMAC_FBE | DW_IDMAC_AI;
    return;
  }
  if (m.dma_hang)
    return;
  for (;;) {
    uint32_t *d = &dma_descs[(at - DESC_PHYS) / 4u];
    bool      last = (d[0] & DW_DES0_LD) != 0;
    uint8_t  *b;

    if (at < DESC_PHYS || at >= DESC_PHYS + sizeof dma_descs || n > 300) {
      check(false, "the chain stays in the descriptors' page");
      return;
    }
    ok &= (d[0] & DW_DES0_OWN) != 0;
    ok &= ((d[0] & DW_DES0_FS) != 0) == (n == 0);
    ok &= ((d[0] & DW_DES0_CH) != 0) == !last;
    ok &= ((d[0] & DW_DES0_DIC) != 0) == !last;
    ok &= (d[1] & 3u) == 0 && (d[1] & 0x1FFFu) != 0 && (d[1] & 0x1FFFu) <= 4096u &&
          (d[1] >> 13) == 0;
    b = dma_host(d[2], d[1] & 0x1FFFu);
    ok &= b != NULL;
    if (!ok)
      break;
    {
      uint32_t size = d[1] & 0x1FFFu;
      if (!write && m.crc_on && m.crc_sector >= m.at / 512u &&
          m.crc_sector < (m.at + size + 511u) / 512u) {
        set_int(DW_INT_DCRC);
        m.reading = false;
        return;
      }
      if (write)
        memcpy(m.mem + m.at, b, size);
      else
        memcpy(b, m.mem + m.at, size);
      m.at += size;
      total += size;
    }
    d[0] &= ~DW_DES0_OWN;
    n++;
    if (last)
      break;
    at = d[3];
  }
  check(ok, "each descriptor: OWN, first, chained, last, interrupt only on the last, size");
  check(total == m.reg[DW_BYTCNT / 4], "the descriptors' sizes add up to BYTCNT");
  if (n > m.max_descriptors)
    m.max_descriptors = n;
  m.reading = m.writing = false;
  m.left = 0;
  if (!m.no_ri)
    m.reg[DW_IDSTS / 4] |= write ? DW_IDMAC_TI : DW_IDMAC_RI;
  set_int(DW_INT_DTO | (m.multi ? DW_INT_ACD : 0u));
}

static void run_command(uint32_t cmd)
{
  unsigned index = cmd & 0x3Fu;
  uint32_t arg = m.reg[DW_CMDARG / 4];
  bool     app = m.app;
  static const uint32_t cid[4] = { 0x00112233u, 0x44556677u, 0x8899AABBu, 0x00CCDDEEu };
  uint32_t csd[4] = { 0, 0, 0, 0 };

  m.app = false;
  if (m.ncmd < 64)
    m.commands[m.ncmd++] = (app ? 100u : 0u) + index;
  if (!m.card || m.dead || (m.no_cmd6 && index == 6 && !app)) {
    if (m.dead)
      m.dat0_low = true;
    if (cmd & DW_CMD_RESP_EXPECT)
      set_int(DW_INT_RTO | DW_INT_CMD_DONE);
    else
      set_int(DW_INT_CMD_DONE);
    return;
  }
  if (app) {
    switch (index) {
      case 41:
        if (m.op_cond_busy > 0) {
          m.op_cond_busy--;
          respond(0x00FF8000u);
        } else {
          respond(0x80FF8000u | (m.sdhc && (arg & (1u << 30)) ? (1u << 30) : 0u) |
                  (uhs_model && !m.card_v18 && (arg & (1u << 24)) != 0 ? (1u << 24) : 0u));
        }
        break;
      case 6:
        m.ctype = arg;
        respond(sd_r1());
        break;
      default:
        set_int(DW_INT_RTO);
    }
    set_int(DW_INT_CMD_DONE);
    return;
  }
  switch (index) {
    case 0:
      check((cmd & DW_CMD_SEND_INIT) != 0, "CMD0 sends the 80 initialisation clocks");
      m.selected = false;
      break;
    case 8:
      respond(arg & 0xFFFu);
      break;
    case 55:
      m.app = true;
      respond(sd_r1() | 0x20u);
      break;
    case 2:
      respond_long(cid);
      break;
    case 3:
      m.rca = 0x1234u;
      respond(m.rca << 16);
      break;
    case 9:
      /* CSD version 2: C_SIZE (bits 69-48 of the register; bits 61-40 of
       * the 120 over 127-8, i.e. csd[1] bits 29-8) = sectors/1024 - 1. */
      csd[3] = 0x400000u;                  /* bits 127-126 = 01 */
      csd[1] = ((SECTORS / 1024u - 1u) & 0x3FFFFFu) << 8;
      check(arg == m.rca << 16, "CMD9 to the card's address");
      respond_long(csd);
      break;
    case 7:
      m.selected = arg == m.rca << 16;
      respond(sd_r1());
      break;
    case 16:
      respond(sd_r1());
      break;
    case 13:
      check((cmd & DW_CMD_WAIT_PRVDATA) == 0, "CMD13 does not wait for the data path (Linux's dw_mmc)");
      respond(sd_r1());
      break;
    case 12:
      respond(sd_r1());
      m.reading = m.writing = false;
      break;
    case 11:
      if (!uhs_model)
        goto unknown;
      respond(sd_r1());
      m.dat0_low = true;
      break;
    case 6: case 19: {
      if (!uhs_model)
        goto unknown;
      if (m.sm_stuck && (cmd & DW_CMD_WAIT_PRVDATA) != 0)
        return;                            /* waits for the stuck data path */
      m.src = NULL;
      if (index == 6) {
        uint16_t sup = m.card_v18 ? (card_offers_sdr104 ? 0x801Fu : 0x8017u) : 0x8003u;
        unsigned fn = arg & 0xFu;
        bool     ok = fn != 0xFu && (sup & (1u << fn)) != 0;
        memset(m.status64, 0, sizeof m.status64);
        m.status64[12] = (uint8_t)(sup >> 8);
        m.status64[13] = (uint8_t)sup;
        m.status64[16] = (uint8_t)(ok ? fn : (arg & 0x80000000u) ? 0xFu : m.bus_fn);
        if ((arg & 0x80000000u) != 0 && ok) {
          m.bus_fn = fn;
          if (m.nswitch < 8)
            m.cmd6_switches[m.nswitch++] = fn;
        }
        m.src = m.status64;
      } else {
        bool pass;
        m.tunings++;
        pass = m.card_v18 && m.bus_fn >= 2u && window != NULL &&
               window(model_card_hz(), m.drive, sample_degrees());
        m.src = pass ? tuning_block : junk_block;
        m.sm_stuck = !pass;                /* until CTRL's controller reset */
      }
      m.at = 0;
      m.left = 64;
      m.multi = false;
      m.fifo_n = m.fifo_head = 0;
      m.crc_on = false;
      respond(sd_r1());
      set_int(DW_INT_CMD_DONE);
      m.reading = true;
      fill_fifo();
      return;
    }
    case 17: case 18: case 24: case 25: {
      uint64_t byte = m.sdhc ? (uint64_t)arg * 512u : arg;
      m.src = NULL;
      if (m.sm_stuck && (cmd & DW_CMD_WAIT_PRVDATA) != 0)
        return;                            /* waits for the stuck data path: no command done */
      if (uhs_model) {
        m.crc_on = index < 24 && uhs_read_fails();
        m.crc_sector = byte / 512u;
      }
      check(m.selected, "a transfer only to a selected card");
      check((cmd & DW_CMD_DATA_EXPECTED) != 0, "a transfer expects data");
      check(((cmd & DW_CMD_WRITE) != 0) == (index >= 24), "the write bit matches");
      check(((cmd & DW_CMD_SEND_AUTO_STOP) != 0) == (index == 18 || index == 25),
            "auto stop for multiple blocks only");
      m.at = byte;
      m.left = m.reg[DW_BYTCNT / 4];
      m.multi = index == 18 || index == 25;
      m.fifo_n = m.fifo_head = 0;
      m.written = 0;
      respond(sd_r1());
      set_int(DW_INT_CMD_DONE);
      if ((m.reg[DW_CTRL / 4] & DW_CTRL_USE_IDMAC) != 0 &&
          (m.reg[DW_BMOD / 4] & DW_BMOD_DE) != 0) {
        run_dma(index >= 24);
        return;
      }
      if (index < 24) {
        m.reading = true;
        fill_fifo();
      } else {
        m.writing = true;
      }
      return;
    }
    default:
    unknown:
      set_int(DW_INT_RTO);
  }
  set_int(DW_INT_CMD_DONE);
}

uint32_t dw_test_read(unsigned at)
{
  switch (at) {
    case DW_STATUS:
      fill_fifo();
      return (m.fifo_n << 17) | (m.fifo_n == 0 ? DW_STATUS_FIFO_EMPTY : 0u) |
             (m.dat0_low ? DW_STATUS_CARD_BUSY : 0u);
    case DW_DATA_240A:
      m.fifo_accesses++;
      if (m.fifo_n == 0)
        return 0xDEADBEEFu;
      {
        uint32_t w = m.fifo[m.fifo_head];
        m.fifo_head = (m.fifo_head + 1u) % 8192u;
        m.fifo_n--;
        return w;
      }
    case DW_RINTSTS:
      fill_fifo();
      return m.reg[at / 4];
    default:
      return m.reg[at / 4];
  }
}

void dw_test_write(unsigned at, uint32_t v)
{
  switch (at) {
    case DW_RINTSTS:
      m.reg[at / 4] &= ~v;
      return;
    case DW_CTRL:
      m.reg[at / 4] = v & ~DW_CTRL_RESETS;   /* resets are done at once */
      if (v & DW_CTRL_RESET) {
        m.sm_stuck = false;
        if (uhs_model)
          m.need_update = true;
      }
      if (v & DW_CTRL_FIFO_RESET)
        m.fifo_n = m.fifo_head = 0;
      return;
    case DW_CLKDIV:
      if (m.nclk < 8)
        m.clkdiv_sets[m.nclk++] = v;
      m.reg[at / 4] = v;
      return;
    case DW_CLKENA:
      m.reg[at / 4] = v;
      if ((v & DW_CLKENA_ENABLE) != 0 && m.dat0_low && m.hal_mv == 1800u &&
          (m.reg[DW_UHS_REG / 4] & DW_UHS_VOLT_18) != 0) {
        m.dat0_low = false;
        m.card_v18 = true;
      }
      return;
    case DW_CTYPE:
      m.ctype = v;
      m.reg[at / 4] = v;
      return;
    case DW_CMD:
      m.reg[at / 4] = v & ~DW_CMD_START;     /* taken at once */
      if ((v & DW_CMD_START) && (v & DW_CMD_UPDATE_CLOCK))
        m.need_update = false;
      if ((v & DW_CMD_START) && !(v & DW_CMD_UPDATE_CLOCK) && m.need_update)
        return;                            /* not taken until the clock is updated */
      if ((v & DW_CMD_START) && !(v & DW_CMD_UPDATE_CLOCK)) {
        if (!uhs_model)
          check((v & DW_CMD_USE_HOLD_REG) != 0, "every command uses the hold register");
        run_command(v);
      }
      return;
    case DW_IDSTS:
      m.reg[at / 4] &= ~v;
      return;
    case DW_BMOD:
      m.reg[at / 4] = v & ~DW_BMOD_SWR;     /* the soft reset is done at once */
      return;
    case DW_PLDMND:
      m.polled = true;
      return;
    case DW_DATA_240A:
      m.fifo_accesses++;
      if (m.writing && m.left > 0) {
        memcpy(m.mem + m.at, &v, 4);
        m.at += 4;
        m.left -= 4;
        if (m.left == 0) {
          m.writing = false;
          set_int(DW_INT_DTO | (m.multi ? DW_INT_ACD : 0u));
        }
      }
      return;
    default:
      m.reg[at / 4] = v;
  }
}

static void model_reset(bool card, bool sdhc)
{
  uint8_t *mem = m.mem;
  memset(&m, 0, sizeof m);
  m.mem = mem;
  m.card = card;
  m.sdhc = sdhc;
  m.op_cond_busy = 3;
  m.hal_mv = 3300u;
  m.clk_sdmmc = 99000000u;
  m.reg[DW_VERID / 4] = 0x5342270Au;       /* 2.70a, as the RK3399's reads */
  m.reg[DW_FIFOTH / 4] = (DEPTH - 1u) << 16;
  m.reg[DW_HCON / 4] = (model_dma ? 0u : 3u << 16) | model_hcon_extra;
  for (uint32_t i = 0; i < SECTORS * 512u; i += 4) {
    uint32_t w = i * 2654435761u;
    memcpy(m.mem + i, &w, 4);
  }
}

/* --- the tests ------------------------------------------------------------ */

static void test_bring_up(void)
{
  const sdcard_t *c;

  model_reset(true, true);
  check(dwmmc_start(0, 24000000u) == NULL, "SDHC card comes up");
  c = dwmmc_card();
  check(c->present && c->high_capacity && c->version2, "SDHC, version 2, present");
  check(c->sectors == SECTORS, "size from the CSD");
  check(c->address == 0x12340000u, "relative address");
  check(c->cid[0] == 0x00112233u && c->cid[3] == 0x00CCDDEEu, "CID in the SDHCI layout");
  check(m.clkdiv_sets[0] == 15u, "400 kHz: 12 MHz CIU / (2 x 15)");
  check(m.clkdiv_sets[m.nclk - 1] == 0u, "data: CIU clock undivided (12 MHz)");
  check(c->clock == 12000000u, "card clock 12 MHz");
  check(m.ctype == DW_CTYPE_4BIT, "4-bit bus");
  check((m.reg[DW_INTMASK / 4]) == 0, "polled: no interrupts unmasked");
  check(m.reg[DW_PWREN / 4] == 1u, "card power on");
  check((m.reg[DW_FIFOTH / 4] & 0xFFFu) == DEPTH / 2u &&
        ((m.reg[DW_FIFOTH / 4] >> 16) & 0xFFFu) == DEPTH / 2u - 1u, "FIFO watermarks");
  check(m.commands[0] == 0 && m.commands[1] == 8 && m.commands[2] == 55 && m.commands[3] == 141,
        "CMD0, CMD8, CMD55, ACMD41 first");

  model_reset(true, false);
  check(dwmmc_start(0, 24000000u) == NULL, "standard card comes up");
  c = dwmmc_card();
  check(c->present && !c->high_capacity, "standard capacity");
  {
    bool saw16 = false;
    for (unsigned i = 0; i < m.ncmd; i++)
      saw16 |= m.commands[i] == 16;
    check(saw16, "CMD16 (512-byte blocks) for a standard card");
  }

  model_reset(false, false);
  check(dwmmc_start(0, 24000000u) != NULL, "no card: an error");
  check(!dwmmc_card()->present, "no card: not present");

  model_reset(true, true);
  check(dwmmc_start(0, 200000000u) == NULL, "a 200 MHz clk_sdmmc");
  check(m.clkdiv_sets[0] == 125u, "400 kHz from 100 MHz: divide by 250");
  check(m.clkdiv_sets[m.nclk - 1] == 2u, "25 MHz from 100 MHz: divide by 4");
  check(dwmmc_card()->clock == 25000000u, "25 MHz");
}

static void test_transfers(void)
{
  static uint8_t buf[600 * 512 + 4], want[600 * 512];

  model_reset(true, true);
  (void)dwmmc_start(0, 24000000u);

  check(dwmmc_read(10, 1, buf) == NULL, "read one sector");
  check(memcmp(buf, m.mem + 10 * 512, 512) == 0, "one sector's data");

  check(dwmmc_read(100, 600, buf) == NULL, "read 600 sectors (one command: up to 2048 a command)");
  check(memcmp(buf, m.mem + 100 * 512, 600 * 512) == 0, "600 sectors' data");

  check(dwmmc_read(7, 3, buf + 1) == NULL, "read into an unaligned buffer");
  check(memcmp(buf + 1, m.mem + 7 * 512, 3 * 512) == 0, "unaligned data");

  for (unsigned i = 0; i < sizeof want; i++)
    want[i] = (uint8_t)(i * 7u + 3u);
  check(dwmmc_write(2000, 600, want) == NULL, "write 600 sectors");
  check(memcmp(m.mem + 2000 * 512, want, 600 * 512) == 0, "written data on the card");
  check(dwmmc_write(50, 1, want + 1) == NULL, "write one from an unaligned buffer");
  check(memcmp(m.mem + 50 * 512, want + 1, 512) == 0, "unaligned write's data");

  m.crc_on = true;
  m.crc_sector = 5000;
  check(dwmmc_read(4990, 20, buf) != NULL, "a CRC error fails the read");
  check(dwmmc_why != NULL && strstr(dwmmc_why, "CRC") != NULL, "and says why");
  m.crc_on = false;
  check(dwmmc_read(4990, 20, buf) == NULL, "the next read works");
  check(memcmp(buf, m.mem + 4990 * 512, 20 * 512) == 0, "after recovery, the right data");
}

static void test_dma(void)
{
  static uint8_t buf[2100 * 512 + 4], want[2100 * 512];
  unsigned       inval, fifo;

  /* No IDMAC, or one with 64-bit descriptors: PIO, and said why. */
  model_dma = false;
  model_reset(true, true);
  check(dwmmc_start(0, 24000000u) == NULL, "no IDMAC: the card comes up");
  check(!dwmmc_dma() && strstr(dwmmc_dma_state(), "no internal DMA") != NULL,
        "no IDMAC: PIO, and the log says why");
  model_dma = true;
  model_hcon_extra = DW_HCON_ADDR_64;
  model_reset(true, true);
  (void)dwmmc_start(0, 24000000u);
  check(!dwmmc_dma() && strstr(dwmmc_dma_state(), "64-bit") != NULL,
        "64-bit descriptors: PIO, and the log says why");
  model_hcon_extra = 0;

  model_reset(true, true);
  check(dwmmc_start(0, 24000000u) == NULL, "with the IDMAC: the card comes up");
  check(dwmmc_dma() && strncmp(dwmmc_dma_state(), "DMA", 3) == 0, "DMA chosen and logged");
  check(claims == 1, "the IDMAC's memory claimed once");
  check(m.reg[DW_IDINTEN / 4] == 0, "IDMAC interrupts masked: polled");

  fifo = m.fifo_accesses;
  inval = m.invalidates;
  check(dwmmc_read(10, 1, buf) == NULL, "DMA: read one sector");
  check(memcmp(buf, m.mem + 10 * 512, 512) == 0, "DMA: one sector's data");
  check(m.max_descriptors == 1, "DMA: one sector, one descriptor");
  check(m.invalidates >= inval + 2, "DMA: the buffer invalidated before and after a read");

  check(dwmmc_read(100, 2048, buf) == NULL, "DMA: read 1 MB in one command");
  check(memcmp(buf, m.mem + 100 * 512, 2048 * 512) == 0, "DMA: 1 MB's data, over scattered pages");
  check(m.max_descriptors == 256, "DMA: 1 MB, 256 descriptors of 4 KB");

  check(dwmmc_read(7, 2100, buf + 1) == NULL, "DMA: 2100 sectors into an unaligned buffer");
  check(memcmp(buf + 1, m.mem + 7 * 512, 2100 * 512) == 0, "DMA: two commands' data, unaligned");
  check(dwmmc_read(30, 9, buf) == NULL, "DMA: 9 sectors: a short last descriptor");
  check(memcmp(buf, m.mem + 30 * 512, 9 * 512) == 0, "DMA: 4.5 KB's data");
  check(m.fifo_accesses == fifo, "DMA: the CPU never touched the FIFO for the data");

  for (unsigned i = 0; i < sizeof want; i++)
    want[i] = (uint8_t)(i * 13u + 5u);
  check(dwmmc_write(3000, 2100, want) == NULL, "DMA: write 2100 sectors");
  check(memcmp(m.mem + 3000 * 512, want, 2100 * 512) == 0, "DMA: written data on the card");
  check(dwmmc_write(60, 3, want + 3) == NULL, "DMA: write from an unaligned buffer");
  check(memcmp(m.mem + 60 * 512, want + 3, 3 * 512) == 0, "DMA: unaligned write's data");
  check(m.fifo_accesses == fifo, "DMA: writes never touched the FIFO either");
  check((m.reg[DW_CTRL / 4] & DW_CTRL_USE_IDMAC) == 0 && (m.reg[DW_BMOD / 4] & DW_BMOD_DE) == 0,
        "DMA: the IDMAC out of the way between transfers");

  /* A card's CRC error fails the read, as by PIO. */
  m.crc_on = true;
  m.crc_sector = 5000;
  check(dwmmc_read(4990, 20, buf) != NULL, "DMA: a CRC error fails the read");
  check(dwmmc_why != NULL && strstr(dwmmc_why, "CRC") != NULL, "DMA: and says why");
  check(dwmmc_dma_news == NULL && dwmmc_dma(), "DMA: a card's error is not the IDMAC's");
  m.crc_on = false;
  check(dwmmc_read(4990, 20, buf) == NULL, "DMA: the next read works");
  check(memcmp(buf, m.mem + 4990 * 512, 20 * 512) == 0, "DMA: after the error, the right data");

  /* No TI/RI, but OWN given back: done. */
  m.no_ri = true;
  check(dwmmc_read(200, 64, buf) == NULL && memcmp(buf, m.mem + 200 * 512, 64 * 512) == 0,
        "DMA: done by the last descriptor's OWN bit when IDSTS says nothing");
  check(dwmmc_dma_news == NULL, "DMA: and that is not a failure");
  m.no_ri = false;

  /* The IDMAC's error: done again by PIO, said once. */
  m.dma_faults_to_give = 1;
  fifo = m.fifo_accesses;
  check(dwmmc_read(400, 600, buf) == NULL, "IDMAC bus error: the read still works");
  check(memcmp(buf, m.mem + 400 * 512, 600 * 512) == 0, "IDMAC bus error: by PIO, right data");
  check(m.fifo_accesses > fifo, "IDMAC bus error: the data came through the FIFO");
  check(dwmmc_dma_news != NULL && strstr(dwmmc_dma_news, "PIO") != NULL &&
        strstr(dwmmc_dma_news, "bus error") != NULL, "IDMAC bus error: logged");
  check(dwmmc_dma(), "one failure: DMA stays on");
  dwmmc_dma_news = NULL;
  check(dwmmc_write(900, 5, want) == NULL && memcmp(m.mem + 900 * 512, want, 5 * 512) == 0,
        "after the failure, DMA writes again");
  check(m.fifo_accesses == fifo + 600 * 128, "and by DMA, not PIO");

  /* An IDMAC that never finishes: a timeout, and PIO. */
  m.dma_hang = true;
  check(dwmmc_read(1000, 16, buf) == NULL && memcmp(buf, m.mem + 1000 * 512, 16 * 512) == 0,
        "IDMAC hangs: timed out, done by PIO");
  check(dwmmc_dma_news == NULL, "second failure: not logged again");
  m.dma_hang = false;

  /* A third failure: PIO from then on. */
  m.dma_faults_to_give = 1;
  for (unsigned i = 0; i < sizeof want; i++)
    want[i] = (uint8_t)(i * 3u + 1u);
  check(dwmmc_write(1500, 100, want) == NULL && memcmp(m.mem + 1500 * 512, want, 100 * 512) == 0,
        "IDMAC error in a write: done by PIO");
  check(!dwmmc_dma() && dwmmc_dma_news != NULL && strstr(dwmmc_dma_news, "from now on") != NULL,
        "three failures: PIO from now on, and logged");
  dwmmc_dma_news = NULL;
  {
    unsigned runs = m.dma_runs;
    check(dwmmc_read(0, 50, buf) == NULL && memcmp(buf, m.mem, 50 * 512) == 0,
          "after DMA is given up, PIO reads");
    check(m.dma_runs == runs, "and the IDMAC is left alone");
  }

  /* Started again (a new card): DMA again, the memory not claimed twice. */
  model_reset(true, false);
  check(dwmmc_start(0, 24000000u) == NULL && dwmmc_dma(), "restarted: DMA again");
  check(claims == 1, "restarted: the memory kept, not claimed again");
  check(dwmmc_read(3, 40, buf) == NULL && memcmp(buf, m.mem + 3 * 512, 40 * 512) == 0,
        "DMA on a standard capacity card (byte addresses)");
  dwmmc_stop();
  check(!dwmmc_dma(), "stopped: DMA off");
}

/* --- UHS-I: the ladder, re-tuning and stepping down (17/12/2026) --------- */

static bool in(unsigned deg, unsigned lo, unsigned hi)
{
  return deg >= lo && deg <= hi;
}

/* SDR104 fine up to 150 MHz at drive 180; SDR50 fine at 74.25 MHz. */
static bool window_good(uint32_t hz, unsigned drive, unsigned deg)
{
  if (hz <= 75000000u)
    return in(deg, 60, 300);
  return hz <= 150000000u && drive == 2u && in(deg, 120, 260);
}

/* Nothing above 140 MHz: SDR104 at the HAL's next rate down. */
static bool window_not_top(uint32_t hz, unsigned drive, unsigned deg)
{
  return hz <= 140000000u && window_good(hz, drive, deg);
}

/* Only drive 90 works at SDR104. */
static bool window_drive90(uint32_t hz, unsigned drive, unsigned deg)
{
  if (hz <= 75000000u)
    return in(deg, 60, 300);
  return drive == 1u && in(deg, 100, 250);
}

/* SDR104 never tunes; SDR50 does. */
static bool window_sdr50_only(uint32_t hz, unsigned drive, unsigned deg)
{
  (void)drive;
  return hz <= 75000000u && in(deg, 60, 300);
}

static bool window_none(uint32_t hz, unsigned drive, unsigned deg)
{
  (void)hz; (void)drive; (void)deg;
  return false;
}

static char report[4096];

static const char *uhs_report(void)
{
  dwmmc_uhs_report(report, sizeof report);
  return report;
}

static bool uhs_start(bool (*w)(uint32_t, unsigned, unsigned), int want)
{
  model_reset(true, true);
  window = w;
  dwmmc_uhs_want = want;
  said[0] = 0;
  return dwmmc_start(0, 99000000u) == NULL;
}

static bool reads_right(uint64_t sector, uint32_t count)
{
  static uint8_t buf[256 * 512];
  return dwmmc_read(sector, count, buf) == NULL && memcmp(buf, m.mem + sector * 512u, count * 512u) == 0;
}

static void test_uhs(void)
{
  const sdcard_t *c;

  uhs_model = true;

  /* SDR104 at the top rate. */
  check(uhs_start(window_good, DWMMC_UHS_SDR104), "SDR104: the card comes up");
  c = dwmmc_card();
  check(c->v18 && m.card_v18 && m.hal_mv == 1800u, "SDR104: the card at 1.8 V");
  check(c->bus_mode == 3u && m.bus_fn == 3u, "SDR104: CMD6 group 1 function 3");
  check(c->clock == 148500000u && m.clk_sdmmc == 297000000u,
        "SDR104: 148.5 MHz, clk_sdmmc GPLL / 2");
  check(m.drive == 2u, "SDR104: drive phase 180 degrees");
  check(window_good(model_card_hz(), m.drive, sample_degrees()) &&
        in(sample_degrees(), 150, 230), "SDR104: the sample point in the middle of the window");
  check(m.reg[DW_CDTHRCTL / 4] == (DW_CDTHR_SIZE(512u) | DW_CDTHR_READ),
        "SDR104: the card read threshold on, 512 bytes");
  check(strstr(dwmmc_uhs_state(), "SDR104") != NULL, "SDR104: *SDSpeed says so");
  check(strstr(uhs_report(), "SDR104 at 148500 kHz proved") != NULL, "SDR104: the ladder in *SDSpeed");
  check(reads_right(1000, 200), "SDR104: reads by DMA");

  /* A CRC error once: re-tuned, done again, still SDR104. */
  m.crc_next = 1;
  said[0] = 0;
  check(reads_right(3000, 16), "re-tune: the failed read done again and right");
  check(dwmmc_card()->bus_mode == 3u, "re-tune: still SDR104");
  check(strstr(uhs_report(), "1 re-tunes") != NULL && strstr(uhs_report(), "0 steps down") != NULL,
        "re-tune: counted for *SDSpeed");
  check(strstr(said, "a transfer failed") != NULL && strstr(said, "tuning at 148500 kHz") != NULL,
        "re-tune: said later, not printed under the lock");

  /* A CRC error that a re-tune does not cure: down to SDR50. */
  m.crc_above_hz = 100000000u;
  check(reads_right(4000, 64), "step down: the read still comes back right");
  c = dwmmc_card();
  check(c->bus_mode == 2u && m.bus_fn == 2u && c->clock == 74250000u,
        "step down: SDR50 at 74.25 MHz");
  check(m.reg[DW_CDTHRCTL / 4] == 0, "step down: the read threshold off below SDR104");
  check(strstr(uhs_report(), "1 steps down") != NULL, "step down: counted");
  check(strstr(dwmmc_uhs_state(), "stepped down from SDR104") != NULL, "step down: *SDSpeed says so");
  check(reads_right(0, 128), "step down: reads go on at SDR50");

  /* Three failures within a minute at SDR104: down a step. */
  check(uhs_start(window_good, DWMMC_UHS_SDR104) && dwmmc_card()->bus_mode == 3u,
        "burst: SDR104 again");
  for (unsigned i = 0; i < 3u; i++) {
    m.crc_next = 1;
    check(reads_right(100 + i * 8u, 8), "burst: each read right");
  }
  check(dwmmc_card()->bus_mode == 2u, "burst: the third within a minute steps down to SDR50");

  /* A re-tune that finds no window: down a step. */
  check(uhs_start(window_good, DWMMC_UHS_SDR104), "no window: up");
  window = window_sdr50_only;
  m.crc_next = 1;
  check(reads_right(500, 8), "no window: the read right after stepping down");
  check(dwmmc_card()->bus_mode == 2u, "no window: SDR50");
  /* and from SDR50 a further failure that does not cure: SDR25 at 1.8 V */
  window = window_none;
  m.crc_next = 1;
  check(reads_right(600, 8), "SDR50 to SDR25: the read right");
  c = dwmmc_card();
  check(c->bus_mode == 1u && c->v18 && c->clock <= 50000000u, "SDR50 to SDR25 at 1.8 V, 49.5 MHz");
  m.crc_next = 1;
  check(dwmmc_read(700, 8, report) != NULL, "SDR25: no re-tuning, an error is an error");

  /* 23/12/2026: the card stops answering anything at SDR104 (the Pinebook
   * Pro under a 2 GB write): its power cycled, brought up again from CMD0
   * a mode lower, the read done again and right; never "nothing". */
  check(uhs_start(window_good, DWMMC_UHS_SDR104) && dwmmc_card()->bus_mode == 3u, "hang: SDR104");
  said[0] = 0;
  m.dead = true;
  check(reads_right(800, 64), "hang: the read comes back right");
  c = dwmmc_card();
  check(m.power_cycles >= 1u && !m.dead, "hang: the card's power cycled");
  check(c->present && c->v18 && c->bus_mode == 2u && c->clock == 74250000u,
        "hang: brought up again at SDR50, 74.25 MHz (one mode lower)");
  check(strstr(said, "does not answer") != NULL && strstr(said, "brought up again at SDR50") != NULL,
        "hang: said later, not printed under the lock");
  check(strstr(said, "nothing that worked") == NULL, "hang: never down to nothing");
  check(strstr(uhs_report(), "Brought up again from its power: 1 times (0 failed)") != NULL,
        "hang: counted for *SDSpeed");
  check(reads_right(0, 256), "hang: reads go on at SDR50");
  /* Again at SDR50: high speed at 3.3 V. */
  m.clock += 1000;                         /* past REINIT_GAP_CS */
  said[0] = 0;
  m.dead = true;
  check(reads_right(900, 16), "hang at SDR50: the read right");
  c = dwmmc_card();
  check(c->present && !c->v18 && m.hal_mv == 3300u && c->bus_mode == 1u && c->clock == 49500000u,
        "hang at SDR50: high speed at 3.3 V, 49.5 MHz");
  /* And again at high speed: brought up again at high speed. */
  m.clock += 1000;
  m.dead = true;
  check(reads_right(950, 16), "hang at high speed: the read right");
  check(dwmmc_card()->bus_mode == 1u && !dwmmc_card()->v18, "hang at high speed: still high speed");
  /* A card that a power cycle does not bring back: an error, not a wedge,
   * and tried again later. */
  m.clock += 1000;
  m.dead = m.dead_forever = true;
  check(dwmmc_read(10, 8, report) != NULL && !dwmmc_card()->present, "dead: the read fails, the slot empty");
  check(strstr(uhs_report(), "could not be brought up again") != NULL, "dead: said in *SDSpeed");
  check(dwmmc_read(10, 8, report) != NULL, "dead: within the gap, refused at once");
  m.clock += 1000;
  m.dead = m.dead_forever = false;
  check(reads_right(10, 8), "dead: the card back, and found again after the gap");
  /* CMD13 answered but CMD6 not (the re-tune finds no window, step_down's
   * CMD6 refused): brought up again, not left "stepped down to nothing". */
  check(uhs_start(window_good, DWMMC_UHS_SDR104) && dwmmc_card()->bus_mode == 3u, "no CMD6: SDR104");
  said[0] = 0;
  window = window_sdr50_only;
  m.no_cmd6 = true;
  m.crc_next = 1;
  check(reads_right(1200, 8), "no CMD6: the read right");
  c = dwmmc_card();
  check(c->present && c->v18 && c->bus_mode == 2u && c->clock == 74250000u && !m.no_cmd6,
        "no CMD6: power cycled, SDR50 at 74.25 MHz");
  check(strstr(said, "nothing that worked") == NULL && strstr(said, "would not step down") != NULL,
        "no CMD6: said why, never nothing");

  /* *SDSpeed Reset: the same path asked for on a card that works. */
  check(uhs_start(window_good, DWMMC_UHS_SDR104) && dwmmc_card()->bus_mode == 3u, "reset: SDR104");
  {
    unsigned before = m.power_cycles;
    check(dwmmc_card_reset() == NULL && m.power_cycles == before + 1u, "reset: the power cycled");
  }
  check(dwmmc_card()->bus_mode == 2u && dwmmc_card()->clock == 74250000u && reads_right(5, 50),
        "reset: SDR50 at 74.25 MHz, reads right");
  check(dwmmc_card_reset() == NULL && !dwmmc_card()->v18 && dwmmc_card()->bus_mode == 1u &&
        reads_right(5, 50), "reset again: high speed at 3.3 V, reads right");

  /* The top rate does not tune: the HAL's next rate down (CPLL / 3). */
  check(uhs_start(window_not_top, DWMMC_UHS_SDR104), "next rate: up");
  c = dwmmc_card();
  check(c->bus_mode == 3u && c->clock == 133333333u, "next rate: SDR104 at 133.3 MHz from CPLL");

  /* Drive 180 does not tune, drive 90 does. */
  check(uhs_start(window_drive90, DWMMC_UHS_SDR104), "drive 90: up");
  check(dwmmc_card()->bus_mode == 3u && m.drive == 1u && dwmmc_card()->clock == 148500000u,
        "drive 90: SDR104 at 148.5 MHz, drive 90 degrees");

  /* Tunes at every rate but the data is bad above 100 MHz: the proof
   * fails and the ladder goes down rate by rate. */
  model_reset(true, true);
  window = window_good;
  m.crc_above_hz = 100000000u;
  dwmmc_uhs_want = DWMMC_UHS_SDR104;
  check(dwmmc_start(0, 99000000u) == NULL, "proof: up");
  c = dwmmc_card();
  check(c->bus_mode == 3u && c->clock == 100000000u, "proof: SDR104 at 100 MHz, the first rate that proved");
  check(strstr(uhs_report(), "SDR104 148500 kHz: the 1 MB read") != NULL, "proof: each failure in the ladder");

  /* SDR104 never tunes: SDR50. */
  check(uhs_start(window_sdr50_only, DWMMC_UHS_SDR104), "SDR104 to SDR50: up");
  c = dwmmc_card();
  check(c->bus_mode == 2u && c->v18 && c->clock == 74250000u && m.bus_fn == 2u,
        "SDR104 to SDR50: SDR50 at 74.25 MHz");
  check(strstr(uhs_report(), "SDR50 at 74250 kHz proved") != NULL, "SDR104 to SDR50: in the ladder");
  check(reads_right(10, 100), "SDR104 to SDR50: reads");

  /* Nothing tunes: the full fallback, high speed at 3.3 V. */
  check(uhs_start(window_none, DWMMC_UHS_SDR104), "fallback: the card still comes up");
  c = dwmmc_card();
  check(!c->v18 && m.hal_mv == 3300u && c->bus_mode == 1u && c->clock == 49500000u,
        "fallback: high speed at 3.3 V, 49.5 MHz");
  check(m.clk_sdmmc == 99000000u, "fallback: clk_sdmmc as found");
  check(strstr(dwmmc_uhs_state(), "fell back to high speed") != NULL, "fallback: said");
  check(reads_right(10, 100), "fallback: reads");

  /* Capped at SDR50 (*Configure SDSpeed SDR50, sduhs=sdr50): no CMD6 to SDR104. */
  check(uhs_start(window_good, DWMMC_UHS_SDR50), "cap: up");
  check(dwmmc_card()->bus_mode == 2u, "cap: SDR50");
  {
    bool any104 = false;
    for (unsigned i = 0; i < m.nswitch; i++)
      any104 |= m.cmd6_switches[i] == 3u;
    check(!any104, "cap: SDR104 never asked");
  }

  /* *SDSpeed SDR104 on a card brought up at SDR50: the ladder again. */
  check(uhs_start(window_good, DWMMC_UHS_SDR50) && dwmmc_card()->bus_mode == 2u, "again: SDR50 first");
  said[0] = 0;
  check(dwmmc_uhs_again(DWMMC_UHS_SDR104) == NULL, "again: SDR104 tried");
  check(dwmmc_card()->bus_mode == 3u && dwmmc_card()->clock == 148500000u, "again: now SDR104");
  check(strstr(said, "asked for SDR104 again") != NULL, "again: said later");
  check(reads_right(77, 100), "again: reads at SDR104");
  window = window_sdr50_only;
  check(dwmmc_uhs_again(DWMMC_UHS_SDR104) == NULL && dwmmc_card()->bus_mode == 2u &&
        dwmmc_card()->clock == 74250000u, "again: SDR104 does not tune now: back to SDR50");
  check(reads_right(77, 100), "again: reads at SDR50");
  check(uhs_start(window_good, DWMMC_UHS_OFF) && dwmmc_uhs_again(DWMMC_UHS_SDR104) != NULL,
        "again: refused on a card at 3.3 V");

  /* A card without SDR104: SDR50, said. */
  card_offers_sdr104 = false;
  check(uhs_start(window_good, DWMMC_UHS_SDR104), "no SDR104 card: up");
  check(dwmmc_card()->bus_mode == 2u && strstr(uhs_report(), "does not offer it") != NULL,
        "no SDR104 card: SDR50, and why");
  card_offers_sdr104 = true;

  /* Off: never asked for 1.8 V. */
  check(uhs_start(window_good, DWMMC_UHS_OFF), "off: up");
  check(!dwmmc_card()->v18 && m.hal_mv == 3300u, "off: 3.3 V");

  uhs_model = false;
  dwmmc_uhs_want = DWMMC_UHS_OFF;
  window = NULL;
}

/* 24/12/2026: after Service_PreReset (dwmmc_going_down) a card that stops
 * answering is never power cycled: HAL_Reset's SAFE does that on another
 * CPU, and two cycles at once left the card unpowered at the reset. */
static void test_going_down(void)
{
  unsigned before;

  m.clock += 1000;                         /* past REINIT_GAP_CS */
  check(uhs_start(window_good, DWMMC_UHS_SDR104) && reads_right(20, 8), "going down: up and reading");
  dwmmc_going_down();
  check(reads_right(30, 8), "going down: a card that answers still reads");
  before = m.power_cycles;
  m.clock += 1000;
  m.dead = true;
  check(dwmmc_read(40, 8, report) != NULL, "going down: a card that stops answering is an error");
  check(m.power_cycles == before, "going down: its power never cycled");
  m.clock += 1000;
  check(dwmmc_read(40, 8, report) != NULL && m.power_cycles == before,
        "going down: nor after the gap");
  m.dead = false;
}

int main(void)
{
  m.mem = calloc(SECTORS, 512);
  if (m.mem == NULL)
    return 2;
  /* The controller without its IDMAC first: the PIO tests as they were. */
  model_dma = false;
  test_bring_up();
  test_transfers();
  /* Then with it: the same tests by DMA, and its own. */
  model_dma = true;
  test_bring_up();
  test_transfers();
  test_dma();
  test_uhs();
  test_going_down();                     /* last: it cannot be undone */
  printf("dwmmctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
