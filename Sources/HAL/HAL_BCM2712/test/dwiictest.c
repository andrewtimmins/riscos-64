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

/* dwiictest.c: c.dwiic against a model of a DesignWare I2C block with a
 * CCI sensor behind it (16-bit register numbers, auto-increment, as the
 * imx219 and imx708 are reached), on this computer. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "halapi.h"
#include "dwiic.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* --- the model ------------------------------------------------------------------ */

typedef struct {
  uint32_t con, tar, enable, hcnt, lcnt, sda_hold, tx_tl, rx_tl, intr_mask;
  uint32_t raw, abort_src;
  uint8_t  rx[64];
  unsigned rx_in, rx_out;
  /* the bus */
  bool     started, addressed, nack;  /* in a transaction; address sent */
  uint8_t  dev_addr;
  uint8_t  dev_regs[65536];
  unsigned index_bytes;               /* register-number bytes taken */
  uint16_t index;
  bool     nack_data;                 /* the device refuses data bytes */
  unsigned stops, restarts, commands;
  uint64_t t;
  unsigned activity_polls;            /* STATUS reads that see ACTIVITY */
} model_t;

static model_t M;

static void command(uint32_t v)
{
  bool read = (v & DW_IC_CMD_READ) != 0;

  M.commands++;
  if (M.nack)
    return;                           /* the block drops the rest after an abort */
  if (!M.started || (v & DW_IC_CMD_RESTART) != 0) {
    if (M.started && (v & DW_IC_CMD_RESTART) != 0)
      M.restarts++;
    M.started = true;
    if ((M.tar & 0x7Fu) != M.dev_addr) {
      M.nack = true;
      M.raw |= DW_IC_INTR_TX_ABRT;
      M.abort_src = 1u;               /* ABRT_7B_ADDR_NOACK */
    }
    if (!read && (v & DW_IC_CMD_RESTART) == 0)
      M.index_bytes = 0;
    if (!read && (v & DW_IC_CMD_RESTART) != 0)
      M.index_bytes = 0;
  }
  if (!M.nack) {
    if (read) {
      M.rx[M.rx_in++ % sizeof M.rx] = M.dev_regs[M.index++];
    } else if (M.nack_data && M.index_bytes >= 2) {
      M.nack = true;
      M.raw |= DW_IC_INTR_TX_ABRT;
      M.abort_src = 1u << 3;          /* ABRT_TXDATA_NOACK */
    } else if (M.index_bytes < 2) {
      M.index = (uint16_t)((M.index << 8) | (v & 0xFFu));
      M.index_bytes++;
    } else
      M.dev_regs[M.index++] = (uint8_t)v;
  }
  if ((v & DW_IC_CMD_STOP) != 0) {
    M.stops++;
    M.started = false;
    M.raw |= DW_IC_INTR_STOP_DET;
  }
}

static uint32_t rd(void *ctx, unsigned r)
{
  (void)ctx;
  switch (r) {
  case DW_IC_COMP_TYPE:      return DW_IC_COMP_TYPE_VALUE;
  case DW_IC_COMP_VERSION:   return 0x3230312Au;              /* "201*" */
  case DW_IC_COMP_PARAM_1:   return (31u << 16) | (31u << 8);  /* 32-deep FIFOs */
  case DW_IC_ENABLE_STATUS:  return M.enable & 1u;
  case DW_IC_STATUS:
    if (M.activity_polls > 0) {
      M.activity_polls--;
      return DW_IC_STATUS_ACTIVITY;
    }
    return 0;
  case DW_IC_TXFLR:          return 0;
  case DW_IC_RXFLR:          return M.rx_in - M.rx_out;
  case DW_IC_DATA_CMD:       return M.rx[M.rx_out++ % sizeof M.rx];
  case DW_IC_RAW_INTR_STAT:  return M.raw;
  case DW_IC_TX_ABRT_SOURCE: return M.abort_src;
  case DW_IC_CLR_TX_ABRT:    M.raw &= ~DW_IC_INTR_TX_ABRT; M.nack = false; M.started = false; return 0;
  case DW_IC_CLR_STOP_DET:   M.raw &= ~DW_IC_INTR_STOP_DET; return 0;
  case DW_IC_CLR_INTR:       M.raw = 0; return 0;
  default:                   return 0;
  }
}

static void wr(void *ctx, unsigned r, uint32_t v)
{
  (void)ctx;
  switch (r) {
  case DW_IC_CON:         M.con = v; break;
  case DW_IC_TAR:         CHECK(!(M.enable & 1u)); M.tar = v; break;
  case DW_IC_ENABLE:      M.enable = v; break;
  case DW_IC_SS_SCL_HCNT: M.hcnt = v; break;
  case DW_IC_SS_SCL_LCNT: M.lcnt = v; break;
  case DW_IC_SDA_HOLD:    M.sda_hold = v; break;
  case DW_IC_TX_TL:       M.tx_tl = v; break;
  case DW_IC_RX_TL:       M.rx_tl = v; break;
  case DW_IC_INTR_MASK:   M.intr_mask = v; break;
  case DW_IC_DATA_CMD:    CHECK(M.enable & 1u); command(v); break;
  default: break;
  }
}

static uint64_t now_us(void *ctx)
{
  (void)ctx;
  return M.t += 10u;
}

/* --- CCI over it, as c.csi will use it --------------------------------------------- */

static int reg_read(dwiic_t *d, uint8_t addr, uint16_t reg, uint8_t *out, unsigned n)
{
  uint8_t     idx[2] = { (uint8_t)(reg >> 8), (uint8_t)reg };
  dwiic_msg_t m[2] = { { addr, false, idx, 2 }, { addr, true, out, n } };
  return dwiic_transfer(d, m, 2);
}

static int reg_write(dwiic_t *d, uint8_t addr, uint16_t reg, const uint8_t *v, unsigned n)
{
  uint8_t     b[18];
  dwiic_msg_t m = { addr, false, b, n + 2u };
  b[0] = (uint8_t)(reg >> 8);
  b[1] = (uint8_t)reg;
  memcpy(b + 2, v, n);
  return dwiic_transfer(d, &m, 1);
}

int main(void)
{
  dwiic_t  d = { rd, wr, now_us, NULL, 0, 0, 0, 0, 0, 0, 0 };
  uint32_t h, l;
  uint8_t  id[2], buf[40];

  /* Linux's clock_calc for RP1's camera buses: 200 MHz, 100 kHz, rise 65 ns,
   * fall 100 ns: high 801 cycles less 20, period 2000 less 801 and 13. */
  dwiic_counts(200000u, 100u, 65u, 100u, &h, &l);
  CHECK(h == 781u && l == 1186u);
  dwiic_counts(200000u, 400u, 65u, 100u, &h, &l);
  CHECK(h == 101u && l == 366u);          /* 600 ns: 121 cycles less 20; 500 less 121 and 13 */

  memset(&M, 0, sizeof M);
  M.dev_addr = 0x10;
  M.dev_regs[0] = 0x02;
  M.dev_regs[1] = 0x19;                   /* imx219: CHIP_ID &0000 = &0219 */
  CHECK(dwiic_setup(&d, 200000u, 100u, 65u, 100u));
  CHECK(d.tx_depth == 32u && d.rx_depth == 32u);
  CHECK(M.con == (DW_IC_CON_MASTER | DW_IC_CON_SLAVE_DISABLE | DW_IC_CON_RESTART_EN | DW_IC_CON_SPEED_STD));
  CHECK(M.hcnt == 781u && M.lcnt == 1186u && M.sda_hold == (593u | (1u << 16)));
  CHECK(M.tx_tl == 16u && M.rx_tl == 0u && M.intr_mask == 0u);

  /* The chip ID: a write of the register number, a restart, two reads, a stop. */
  CHECK(reg_read(&d, 0x10, 0x0000, id, 2) == HAL_IICStatus_Completed);
  CHECK(id[0] == 0x02 && id[1] == 0x19);
  CHECK(M.restarts == 1u && M.stops == 1u && M.commands == 4u && M.tar == 0x10u);
  CHECK(!(M.enable & 1u));

  /* Nobody at &1A: NoACK, and the block usable after. */
  CHECK(reg_read(&d, 0x1A, 0x0016, id, 2) == HAL_IICStatus_NoACK);
  CHECK(d.last_abort == 1u);
  CHECK(reg_read(&d, 0x10, 0x0000, id, 2) == HAL_IICStatus_Completed && id[1] == 0x19);

  /* A block write, then read back more than the FIFO holds at once. */
  for (unsigned i = 0; i < 16; i++)
    buf[i] = (uint8_t)(0xA0 + i);
  CHECK(reg_write(&d, 0x10, 0x0300, buf, 16) == HAL_IICStatus_Completed);
  CHECK(M.dev_regs[0x0300] == 0xA0 && M.dev_regs[0x030F] == 0xAF);
  for (unsigned i = 0; i < 40; i++)
    M.dev_regs[0x0400 + i] = (uint8_t)i;
  memset(buf, 0xEE, sizeof buf);
  CHECK(reg_read(&d, 0x10, 0x0400, buf, 40) == HAL_IICStatus_Completed);
  CHECK(buf[0] == 0 && buf[31] == 31 && buf[39] == 39);

  /* A refused data byte: NoACK (TXDATA_NOACK). */
  M.nack_data = true;
  CHECK(reg_write(&d, 0x10, 0x0100, buf, 1) == HAL_IICStatus_NoACK && d.last_abort == (1u << 3));
  M.nack_data = false;

  /* A bus that stays busy: Busy after 20 ms. */
  M.activity_polls = 100000u;
  CHECK(reg_read(&d, 0x10, 0x0000, id, 2) == HAL_IICStatus_Busy);
  M.activity_polls = 0;

  /* Nothing to do, and bad lists. */
  CHECK(dwiic_transfer(&d, NULL, 0) == HAL_IICStatus_Completed);
  {
    dwiic_msg_t z = { 0x10, false, buf, 0 };
    CHECK(dwiic_transfer(&d, &z, 1) == HAL_IICStatus_Error);
  }

  printf("dwiictest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
