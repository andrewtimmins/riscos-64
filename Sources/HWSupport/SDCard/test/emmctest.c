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
  bool     forbidden;                      /* a write command, or a clock or bus change */
  unsigned cmds[64], ncmd;
  uint64_t crc_block;
  bool     crc_on;
  unsigned bad_after;
} m;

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
  if (idx == 24 || idx == 25 || idx == 6 || idx == 0 || idx == 1 || idx == 3 || idx == 7 ||
      idx == 38 || idx == 35 || idx == 36)
    m.forbidden = true;
  if (!m.responds) {
    m.reg[SDHCI_INTERRUPT / 4] |= INT_ERR | INT_CTO_ERR;
    return;
  }
  m.reg[SDHCI_RESP0 / 4] = m.state << 9;
  m.reg[SDHCI_INTERRUPT / 4] |= INT_CMD_DONE;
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
  switch (at) {
    case SDHCI_INTERRUPT:
      m.reg[at / 4] &= ~v;
      return;
    case SDHCI_CMDTM:
      m.reg[at / 4] = v;
      run(v);
      return;
    case SDHCI_CONTROL1:
      if ((v & 0xFFFFu) != (m.reg[at / 4] & 0xFFFFu) || (v & CONTROL1_SRST_HC))
        m.forbidden = true;               /* the clock, or the whole controller */
      m.reg[at / 4] = v & ~(CONTROL1_SRST_HC | CONTROL1_SRST_CMD | CONTROL1_SRST_DATA);
      return;
    case SDHCI_CONTROL0:
      m.forbidden = true;                 /* the bus width or speed */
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

  printf("emmctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
