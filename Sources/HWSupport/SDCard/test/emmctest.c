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

/* emmctest: c.emmc against a model of a standard SDHCI with an eMMC that
 * U-Boot has left selected in the transfer state.  Checks what it reads
 * and, above all, that it never sends a command that writes and never
 * touches the clock, the bus width or the controller's full reset. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "sd.h"
#include "sdcard.h"
#include "sdhci.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

#define SECTORS 40960u                     /* 20 MB */

static struct {
  uint32_t reg[0x100 / 4];
  long     clock;
  uint32_t state;                          /* card state for CMD13 */
  uint8_t  part_config;
  bool     responds;
  uint8_t *mem;
  uint8_t  ext[512];
  uint32_t buf[128 * 300];
  unsigned buf_n, buf_at, blocks_left;
  bool     reading;
  bool     writing;
  uint64_t wr_sector;
  unsigned writes, switches;
  bool     allow_writes;                   /* a test that writes */
  bool     forbidden;                      /* a write command, or a clock or bus change */
  unsigned cmds[64], ncmd;
  uint64_t crc_block;
  bool     crc_on;
  unsigned bad_after;
  /* emmc_speed_up: the bus as the card and the host see it, and the PHY. */
  bool     allow_bus;                      /* a test that changes the bus and clock */
  unsigned card_width;                     /* EXT_CSD BUS_WIDTH as the card took it */
  bool     no8;                            /* takes CMD6 BUS_WIDTH 2 but stays as it was */
  bool     phy_broken;                     /* the DLL never locks */
  uint32_t base_hz;
  uint32_t phy[0x24 / 4];
  unsigned phy_writes;
} m;

uint32_t emmc_test_phy_read(unsigned at)
{
  return m.phy[at / 4];
}

void emmc_test_phy_write(unsigned at, uint32_t v)
{
  uint32_t mask = v >> 16;

  m.phy_writes++;
  if (!m.allow_bus)
    m.forbidden = true;
  m.phy[at / 4] = (m.phy[at / 4] & ~mask) | (v & mask & 0xFFFFu);
  m.phy[0x20 / 4] = 0;
  if (m.phy[0x18 / 4] & 1u)
    m.phy[0x20 / 4] |= 1u << 6;            /* CALDONE */
  if ((m.phy[0x18 / 4] & 3u) == 3u && !m.phy_broken)
    m.phy[0x20 / 4] |= 1u << 5;            /* DLLRDY */
}

static uint32_t card_hz(void)
{
  uint32_t c1 = m.reg[SDHCI_CONTROL1 / 4];
  uint32_t n = ((c1 >> 8) & 0xFFu) | (((c1 >> 6) & 3u) << 8);
  return n == 0 ? m.base_hz : m.base_hz / (2u * n);
}

/* Whether data would come through: the host's width as the card's, the
 * clock within the timing's, and the PHY locked above 26 MHz. */
static bool bus_good(void)
{
  uint32_t c0 = m.reg[SDHCI_CONTROL0 / 4];
  unsigned host = (c0 & (1u << 5)) ? 2u : (c0 & (1u << 1)) ? 1u : 0u;
  uint32_t hz = card_hz();

  if (host != m.card_width)
    return false;
  if (hz > (m.ext[185] >= 2 ? 200000000u : m.ext[185] == 1 ? 52000000u : 26000000u))
    return false;
  if (hz > 26000000u && (m.phy[0x20 / 4] & (1u << 5)) == 0)
    return false;
  return true;
}

long emmc_test_now_cs(void)
{
  return m.clock++ / 4;
}

static void next_block(void)
{
  if (m.blocks_left > 0)
    m.reg[SDHCI_INTERRUPT / 4] |= INT_READ_RDY;
  else
    m.reg[SDHCI_INTERRUPT / 4] |= INT_DATA_DONE;
}

static void run(uint32_t cmdtm)
{
  unsigned idx = (cmdtm >> 24) & 0x3Fu;
  uint32_t arg = m.reg[SDHCI_ARG1 / 4];
  uint32_t count = cmdtm & CMDTM_MULTI_BLOCK ? m.reg[SDHCI_BLKSIZECNT / 4] >> 16 : 1u;

  if (m.ncmd < 64)
    m.cmds[m.ncmd++] = idx;
  if ((idx == 24 || idx == 25 || idx == 6) && !m.allow_writes)
    m.forbidden = true;
  if (idx == 0 || idx == 1 || idx == 3 || idx == 7 || idx == 38 || idx == 35 || idx == 36)
    m.forbidden = true;
  if (!m.responds) {
    m.reg[SDHCI_INTERRUPT / 4] |= INT_ERR | INT_CTO_ERR;
    return;
  }
  m.reg[SDHCI_RESP0 / 4] = m.state << 9 | (1u << 8);   /* READY_FOR_DATA */
  m.reg[SDHCI_INTERRUPT / 4] |= INT_CMD_DONE;
  if (idx == 6) {
    unsigned index = (arg >> 16) & 0xFFu, value = (arg >> 8) & 0xFFu;
    check(((arg >> 24) & 3u) == 3u, "CMD6 writes a byte");
    check((cmdtm & (3u << 16)) == (3u << 16), "CMD6 is R1b");
    if (index == 183 && !(m.no8 && value == 2))
      m.card_width = value;
    if (index != 183 || !(m.no8 && value == 2))
      m.ext[index] = (uint8_t)value;
    m.switches++;
    m.reg[SDHCI_INTERRUPT / 4] |= INT_DATA_DONE;          /* busy ended */
    return;
  }
  if (idx == 24 || idx == 25) {
    check((cmdtm & CMDTM_ISDATA) && !(cmdtm & CMDTM_DAT_DIR_READ), "writes go to the card");
    if (idx == 25)
      check((cmdtm & CMDTM_AUTO_CMD12) != 0, "CMD25 with automatic CMD12");
    check((uint64_t)arg + count <= SECTORS, "write inside the device");
    m.writing = true;
    m.wr_sector = arg;
    m.blocks_left = count;
    m.buf_at = 0;
    m.reg[SDHCI_INTERRUPT / 4] |= INT_WRITE_RDY;
    return;
  }
  if (idx == 8 || idx == 17 || idx == 18) {
    check((cmdtm & CMDTM_ISDATA) && (cmdtm & CMDTM_DAT_DIR_READ), "data commands read");
    check((cmdtm & 1u) == 0, "no DMA");
    if (idx == 18)
      check((cmdtm & CMDTM_AUTO_CMD12) != 0, "CMD18 with automatic CMD12");
    m.buf_n = 0;
    m.buf_at = 0;
    m.bad_after = 0;
    if (idx == 8) {
      memcpy(m.buf, m.ext, 512);
      m.buf_n = 128;
      m.blocks_left = 1;
    } else {
      check((uint64_t)arg + count <= SECTORS, "inside the device");
      for (uint32_t b = 0; b < count; b++) {
        if (m.crc_on && arg + b == m.crc_block && m.bad_after == 0)
          m.bad_after = b + 1;              /* blocks delivered before the error */
        memcpy(m.buf + b * 128, m.mem + (uint64_t)(arg + b) * 512, 512);
      }
      m.buf_n = count * 128;
      m.blocks_left = count;
    }
    if (!bus_good()) {
      m.reg[SDHCI_INTERRUPT / 4] |= INT_ERR | INT_DCRC_ERR;
      return;
    }
    m.reading = true;
    m.blocks_left--;
    m.reg[SDHCI_INTERRUPT / 4] |= INT_READ_RDY;
    m.blocks_left++;
  }
}

uint32_t emmc_test_read(unsigned at)
{
  if (at == SDHCI_DATA) {
    uint32_t w = m.buf_at < m.buf_n ? m.buf[m.buf_at] : 0xDEADBEEFu;
    m.buf_at++;
    if (m.buf_at % 128 == 0) {
      m.blocks_left--;
      if (m.bad_after != 0 && m.buf_at / 128 == m.bad_after - 1) {
        m.reg[SDHCI_INTERRUPT / 4] |= INT_ERR | INT_DCRC_ERR;
        m.blocks_left = 0;
        m.bad_after = 0;
      } else {
        next_block();
      }
    }
    return w;
  }
  return m.reg[at / 4];
}

void emmc_test_write(unsigned at, uint32_t v)
{
  if (at == SDHCI_DATA && m.writing) {
    memcpy(m.mem + m.wr_sector * 512 + (uint64_t)m.buf_at * 4, &v, 4);
    m.buf_at++;
    if (m.buf_at % 128 == 0) {
      m.blocks_left--;
      m.writes++;
      if (m.blocks_left > 0)
        m.reg[SDHCI_INTERRUPT / 4] |= INT_WRITE_RDY;
      else {
        m.writing = false;
        m.reg[SDHCI_INTERRUPT / 4] |= INT_DATA_DONE;
      }
    }
    return;
  }
  switch (at) {
    case SDHCI_INTERRUPT:
      m.reg[at / 4] &= ~v;
      return;
    case SDHCI_CMDTM:
      m.reg[at / 4] = v;
      run(v);
      return;
    case SDHCI_CONTROL1:
      if (((v & 0xFFFFu) != (m.reg[at / 4] & 0xFFFFu) && !m.allow_bus) || (v & CONTROL1_SRST_HC))
        m.forbidden = true;               /* the clock, or the whole controller */
      m.reg[at / 4] = v & ~(CONTROL1_SRST_HC | CONTROL1_SRST_CMD | CONTROL1_SRST_DATA);
      if (v & CONTROL1_CLK_INTLEN)
        m.reg[at / 4] |= CONTROL1_CLK_STABLE;
      return;
    case SDHCI_CONTROL0:
      if (!m.allow_bus)
        m.forbidden = true;               /* the bus width or speed */
      else
        m.reg[at / 4] = v;
      return;
    default:
      m.reg[at / 4] = v;
  }
}

static void model(bool clock_on, uint32_t state, uint8_t part)
{
  uint8_t *mem = m.mem;
  memset(&m, 0, sizeof m);
  m.mem = mem;
  m.responds = true;
  m.state = state;
  m.reg[SDHCI_CONTROL0 / 4] = (1u << 5) | (1u << 2);   /* 8-bit, high speed, as left */
  m.reg[SDHCI_CONTROL1 / 4] = clock_on ? (CONTROL1_CLK_INTLEN | CONTROL1_CLK_STABLE |
                                          CONTROL1_CLK_EN | (1u << 8)) : 0;
  m.ext[179] = part;
  m.ext[192] = 8;
  m.ext[185] = 2;
  m.ext[183] = 2;
  m.ext[212] = SECTORS & 0xFF;
  m.ext[213] = (SECTORS >> 8) & 0xFF;
  m.ext[214] = (SECTORS >> 16) & 0xFF;
  m.ext[215] = 0;
  m.ext[196] = 0x57;                       /* HS26, HS52, DDR, HS200 */
  m.card_width = 2;
  m.base_hz = 200000000u;
  m.phy[0x18 / 4] = 3u;                    /* PDB, ENDLL: as U-Boot leaves it */
  m.phy[0x20 / 4] = (1u << 6) | (1u << 5);
}

/* As the Pinebook Pro's U-Boot left it (23/11/2026): one line, legacy
 * timing, 25 MHz from 200 MHz. */
static void model_legacy(void)
{
  model(true, 4, 0);
  m.reg[SDHCI_CONTROL0 / 4] = 0xB00u;      /* power on, 1.8 V; one line, normal speed */
  m.reg[SDHCI_CONTROL1 / 4] = CONTROL1_CLK_INTLEN | CONTROL1_CLK_STABLE | CONTROL1_CLK_EN |
                              CONTROL1_CLK_FREQ8(4);
  m.ext[185] = 0;
  m.ext[183] = 0;
  m.card_width = 0;
}

int main(void)
{
  static uint8_t out[300 * 512 + 4];
  const emmc_t  *c;

  m.mem = malloc((size_t)SECTORS * 512);
  for (uint32_t i = 0; i < SECTORS * 512u; i++)
    m.mem[i] = (uint8_t)(i * 31u + (i >> 9));

  model(true, 4, 0);
  check(emmc_adopt(0) == NULL, "adopted in the transfer state");
  c = emmc_card();
  check(c->present && c->sectors == SECTORS, "size from EXT_CSD SEC_COUNT");
  check(c->ext_csd_rev == 8 && c->hs_timing == 2 && c->bus_width == 2, "EXT_CSD fields");
  check(m.ncmd == 2 && m.cmds[0] == 13 && m.cmds[1] == 8, "only CMD13 then CMD8");
  check(emmc_read(5, 1, out) == NULL && memcmp(out, m.mem + 5 * 512, 512) == 0, "one sector");
  check(emmc_read(100, 300, out) == NULL && memcmp(out, m.mem + 100 * 512, 300 * 512) == 0,
        "300 sectors (two commands)");
  check(emmc_read(9, 2, out + 1) == NULL && memcmp(out + 1, m.mem + 9 * 512, 1024) == 0,
        "unaligned buffer");
  check(emmc_read(SECTORS - 1, 2, out) != NULL, "refuses past the end");
  m.crc_on = true;
  m.crc_block = 2000;
  check(emmc_read(1990, 20, out) != NULL && emmc_why != NULL && strstr(emmc_why, "CRC"),
        "a CRC error fails and says so");
  m.crc_on = false;
  check(emmc_read(1990, 20, out) == NULL && memcmp(out, m.mem + 1990 * 512, 20 * 512) == 0,
        "recovers");
  check(!m.forbidden, "never a write, a clock change, a bus change or a full reset");

  model(false, 4, 0);
  check(emmc_adopt(0) != NULL && strstr(emmc_why, "clock is off"), "clock off: refused");
  check(m.ncmd == 0, "clock off: no command sent");

  model(true, 3, 0);
  check(emmc_adopt(0) != NULL && strstr(emmc_why, "transfer state"), "standby: refused");
  check(m.ncmd == 1, "standby: only CMD13 (no CMD7 to select it)");

  model(true, 4, 1);
  check(emmc_adopt(0) != NULL && strstr(emmc_why, "user area"), "boot partition: refused");

  model(true, 4, 0);
  m.responds = false;
  check(emmc_adopt(0) != NULL && strstr(emmc_why, "CMD13"), "no answer: refused");
  check(!emmc_card()->present && emmc_read(0, 1, out) != NULL, "not present: reads refused");
  check(!m.forbidden, "refusals touch nothing");

  /* Writing, read and write as ordinary storage (23/11/2026). */
  {
    static uint8_t data[300 * 512 + 4], back[300 * 512];
    for (unsigned i = 0; i < sizeof data; i++)
      data[i] = (uint8_t)(i * 7u + 3u);
    model(true, 4, 0);
    m.ext[33] = 1;                                   /* the cache on */
    m.ext[226] = 32;                                 /* boot partitions of 4 MB */
    m.allow_writes = true;
    check(emmc_adopt(0) == NULL && emmc_card()->cache_on, "adopted, cache on");
    /* Read only until c.sd allows writes (the bootarg emmcrw): refused,
     * nothing reaches the card, and no flush is sent. */
    memset(m.mem + 7 * 512, 0xA5, 512);
    m.switches = 0;
    check(emmc_write(7, 1, data) != NULL && m.mem[7 * 512] == 0xA5 && strstr(emmc_why, "emmcrw"),
          "read only by default: a write refused, the card untouched");
    check(emmc_flush() == NULL && m.switches == 0, "read only: no flush sent");
    emmc_set_writable(true);
    check(emmc_write(7, 1, data) == NULL && memcmp(m.mem + 7 * 512, data, 512) == 0,
          "one sector written");
    check(emmc_write(1000, 300, data) == NULL &&
          memcmp(m.mem + 1000 * 512, data, 300 * 512) == 0, "300 sectors written (two commands)");
    check(emmc_write(3000, 2, data + 1) == NULL && memcmp(m.mem + 3000 * 512, data + 1, 1024) == 0,
          "unaligned buffer written");
    check(emmc_read(1000, 300, back) == NULL && memcmp(back, data, 300 * 512) == 0,
          "read back what was written");
    check(emmc_write(SECTORS - 1, 2, data) != NULL, "a write past the end refused");
    m.switches = 0;
    check(emmc_flush() == NULL && m.switches == 1 && m.ext[32] == 1, "flush: FLUSH_CACHE set");
    m.switches = 0;
    check(emmc_flush() == NULL && m.switches == 0, "nothing written since: no flush");
    check(emmc_card()->boot_sectors == 32 * 256, "boot partition size from BOOT_SIZE_MULT");
    m.switches = 0;
    check(emmc_read_boot(1, 0, 1, back) == NULL && m.switches == 2 && (m.ext[179] & 7) == 0,
          "boot0 read, PARTITION_CONFIG switched there and back");
    check(emmc_read_boot(3, 0, 1, back) != NULL, "no third boot partition");
    m.ext[33] = 0;
  }

  /* Eight lines and high speed (emmc_speed_up, 23/11/2026). */
  {
    static uint8_t back[300 * 512];

    model(true, 4, 0);                       /* HS200, eight lines, 100 MHz: left alone */
    check(emmc_adopt(0) == NULL, "HS200: adopted");
    emmc_speed_up(1, 200000000u);
    check(emmc_card()->present && m.switches == 0 && m.phy_writes == 0 && !m.forbidden,
          "HS200 as U-Boot left it: nothing sent, nothing changed");

    model_legacy();
    check(emmc_adopt(0) == NULL, "legacy: adopted");
    m.allow_writes = m.allow_bus = true;
    emmc_speed_up(1, 200000000u);
    c = emmc_card();
    check(c->present, "legacy: still present");
    check(m.card_width == 2 && (m.reg[SDHCI_CONTROL0 / 4] & (1u << 5)) != 0 && c->bus_width == 2,
          "legacy: eight lines on both sides");
    check(m.ext[185] == 1 && (m.reg[SDHCI_CONTROL0 / 4] & CONTROL0_HCTL_HS_EN) != 0 &&
          c->hs_timing == 1, "legacy: high speed timing on both sides");
    check(card_hz() == 50000000u && c->clock == 50000000u, "legacy: 50 MHz (200 / 4)");
    check((m.phy[0x18 / 4] & 3u) == 3u && ((m.phy[0] >> 12) & 3u) == 1u &&
          (m.phy[0x20 / 4] & (1u << 5)) != 0, "legacy: PHY on, FREQSEL 50 MHz, DLL locked");
    check((m.reg[SDHCI_CONTROL0 / 4] & 0xF00u) == 0xB00u, "legacy: power control kept");
    check(emmc_read(100, 300, back) == NULL && memcmp(back, m.mem + 100 * 512, 300 * 512) == 0,
          "legacy: reads at the new speed");
    check(!m.forbidden, "legacy: no reset, no writes to the data");

    model_legacy();
    m.no8 = true;                            /* eight lines wired wrong */
    check(emmc_adopt(0) == NULL, "no eight lines: adopted");
    m.allow_writes = m.allow_bus = true;
    emmc_speed_up(1, 200000000u);
    c = emmc_card();
    check(c->present && m.card_width == 0 && (m.reg[SDHCI_CONTROL0 / 4] & 0x22u) == 0,
          "no eight lines: back on one line, both sides");
    check(c->hs_timing == 1 && card_hz() == 50000000u, "no eight lines: high speed on one line");
    check(emmc_read(100, 300, back) == NULL && memcmp(back, m.mem + 100 * 512, 300 * 512) == 0,
          "no eight lines: reads");

    model_legacy();
    m.phy_broken = true;                     /* the DLL never locks */
    check(emmc_adopt(0) == NULL, "PHY broken: adopted");
    m.allow_writes = m.allow_bus = true;
    emmc_speed_up(1, 200000000u);
    c = emmc_card();
    check(c->present && c->bus_width == 2 && c->hs_timing == 0 && m.ext[185] == 0,
          "PHY broken: eight lines kept, legacy timing put back");
    check(card_hz() == 25000000u && c->clock == 25000000u &&
          (m.reg[SDHCI_CONTROL0 / 4] & CONTROL0_HCTL_HS_EN) == 0, "PHY broken: 25 MHz put back");
    check(emmc_read(100, 300, back) == NULL && memcmp(back, m.mem + 100 * 512, 300 * 512) == 0,
          "PHY broken: reads at the old clock");

    model_legacy();
    check(emmc_adopt(0) == NULL, "no base clock: adopted");
    m.allow_writes = m.allow_bus = true;
    emmc_speed_up(0, 0);
    c = emmc_card();
    check(c->present && c->bus_width == 2 && c->hs_timing == 0 && card_hz() == 25000000u &&
          m.phy_writes == 0, "no base clock: eight lines, clock and timing left");

    model_legacy();
    m.ext[196] = 0;                          /* no high speed at all */
    check(emmc_adopt(0) == NULL, "no HS: adopted");
    m.allow_writes = m.allow_bus = true;
    emmc_speed_up(1, 200000000u);
    c = emmc_card();
    check(c->present && c->bus_width == 2 && m.ext[185] == 0 && card_hz() == 25000000u,
          "no HS in CARD_TYPE: eight lines only");
  }

  printf("emmctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
