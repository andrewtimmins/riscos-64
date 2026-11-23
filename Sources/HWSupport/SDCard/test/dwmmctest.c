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
} m;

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
    memcpy(&w, m.mem + m.at, 4);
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
  if (!m.card) {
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
          respond(0x80FF8000u | (m.sdhc && (arg & (1u << 30)) ? (1u << 30) : 0u));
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
    case 12:
      respond(sd_r1());
      m.reading = m.writing = false;
      break;
    case 17: case 18: case 24: case 25: {
      uint64_t byte = m.sdhc ? (uint64_t)arg * 512u : arg;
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
      if (index < 24) {
        m.reading = true;
        fill_fifo();
      } else {
        m.writing = true;
      }
      return;
    }
    default:
      set_int(DW_INT_RTO);
  }
  set_int(DW_INT_CMD_DONE);
}

uint32_t dw_test_read(unsigned at)
{
  switch (at) {
    case DW_STATUS:
      fill_fifo();
      return (m.fifo_n << 17) | (m.fifo_n == 0 ? DW_STATUS_FIFO_EMPTY : 0u);
    case DW_DATA_240A:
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
      if (v & DW_CTRL_FIFO_RESET)
        m.fifo_n = m.fifo_head = 0;
      return;
    case DW_CLKDIV:
      if (m.nclk < 8)
        m.clkdiv_sets[m.nclk++] = v;
      m.reg[at / 4] = v;
      return;
    case DW_CTYPE:
      m.ctype = v;
      m.reg[at / 4] = v;
      return;
    case DW_CMD:
      m.reg[at / 4] = v & ~DW_CMD_START;     /* taken at once */
      if ((v & DW_CMD_START) && !(v & DW_CMD_UPDATE_CLOCK)) {
        check((v & DW_CMD_USE_HOLD_REG) != 0, "every command uses the hold register");
        run_command(v);
      }
      return;
    case DW_DATA_240A:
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
  m.reg[DW_VERID / 4] = 0x5342270Au;       /* 2.70a, as the RK3399's reads */
  m.reg[DW_FIFOTH / 4] = (DEPTH - 1u) << 16;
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

int main(void)
{
  m.mem = calloc(SECTORS, 512);
  if (m.mem == NULL)
    return 2;
  test_bring_up();
  test_transfers();
  printf("dwmmctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
