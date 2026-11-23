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

/* c.uartdw against a model of a 16550/DesignWare UART: the divisor, the
 * line control written only with DLAB and while not busy, the FIFOs and
 * automatic RTS/CTS at open, bytes out through THR as the FIFO has room,
 * bytes in from RBR while LSR says ready, the overrun count, RTS by hand,
 * the busy-detect interrupt cleared by reading USR. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VECTOR_PASSON 1
#define VECTOR_CLAIM  0

#include "bt.h"
#include "uartdw.h"

void uartdw_test_regs(volatile uint32_t *r);

void    *bt_pw;
static uint64_t now;
void bt_log(const char *f, ...) { (void)f; }
uint64_t bt_now_us(void) { return now += 10; }
void bt_lock(bt_lock_t *l) { (void)l; }
void bt_unlock(bt_lock_t *l) { (void)l; }
uint64_t bt_lock_irq(bt_lock_t *l) { (void)l; return 0; }
void bt_unlock_irq(bt_lock_t *l, uint64_t d) { (void)l; (void)d; }
void bt_wake(void) {}
long bt_hal(long e, long a, long b, long c, long d, long f) { (void)e; (void)a; (void)b; (void)c; (void)d; (void)f; return 0; }

/* The model. */
static uint32_t lcr, mcr, ier, dll, dlh, fcr, usr_reads, busy_left;
static uint8_t  rx[64], tx[256];
static unsigned rx_n, rx_at, tx_n, tx_room = 64, lcr_writes_busy;
static bool     overrun, busy_irq;

uint32_t uartdw_model_rd(uint32_t off)
{
  switch (off) {
  case 0x00:
    if (lcr & 0x80u) return dll;
    return rx_at < rx_n ? rx[rx_at++] : 0;
  case 0x04: return (lcr & 0x80u) ? dlh : ier;
  case 0x08:
    if (busy_irq) return 0xC7u;
    return rx_at < rx_n ? 0xC4u : 0xC1u;
  case 0x0C: return lcr;
  case 0x10: return mcr;
  case 0x14: {
    uint32_t v = (rx_at < rx_n ? 1u : 0u) | (overrun ? 2u : 0u) | 0x60u;
    overrun = false;
    return v;
  }
  case 0x18: return 0x10u;
  case 0x7C:
    usr_reads++;
    busy_irq = false;
    if (busy_left) { busy_left--; return 1u; }
    return tx_room > 0 ? 2u : 0u;
  }
  return 0;
}

void uartdw_model_wr(uint32_t off, uint32_t v)
{
  switch (off) {
  case 0x00:
    if (lcr & 0x80u) dll = v;
    else if (tx_n < sizeof tx) { tx[tx_n++] = (uint8_t)v; if (tx_room) tx_room--; }
    break;
  case 0x04: if (lcr & 0x80u) dlh = v; else ier = v; break;
  case 0x08: fcr = v; break;
  case 0x0C: if (busy_left) lcr_writes_busy++; lcr = v; break;
  case 0x10: mcr = v; break;
  }
}

static unsigned checks, failed;
static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) { failed++; printf("FAILED: %s\n", what); }
}

int main(void)
{
  static uint32_t dummy[64];
  hal_bluetooth_t h = { .size = sizeof h, .kind = HAL_BT_UART_16550_DW, .base = 0xFF180000u,
                        .length = 0x100, .device = 131, .clock = 24000000u, .max_baud = 1500000u,
                        .flags = HAL_BT_FLOW };
  uint8_t buf[16];

  check(uartdw_divisor(24000000u, 115200u) == 13, "24 MHz, 115200: divisor 13");
  check(uartdw_divisor(24000000u, 1500000u) == 1, "24 MHz, 1500000: divisor 1");
  check(uartdw_divisor(24000000u, 3000000u) == 1, "24 MHz, 3000000 rounds to 1 (refused below)");

  uartdw_test_regs(dummy);
  check(uartdw_open(&h) == NULL, "open");
  check((fcr & 1u) && (fcr & 6u) == 6u, "open: FIFOs on and cleared");
  check((mcr & 0x22u) == 0x22u, "open: RTS with AFCE, automatic flow control");
  check((ier & 1u) != 0, "open: the receive interrupt on");
  check(dll == 13 && dlh == 0 && (lcr & 0x80u) == 0 && (lcr & 3u) == 3u,
        "open: 115200 baud, 8N1, DLAB off again");
  check(uartdw_rate() == 115200u, "the rate read back");

  busy_left = 3;
  lcr_writes_busy = 0;
  check(uartdw_set_rate(1500000u), "1500000 baud");
  check(lcr_writes_busy == 0, "the line control not written while busy");
  check(dll == 1 && dlh == 0, "1500000: divisor 1");
  check(!uartdw_set_rate(3000000u), "3000000 refused from 24 MHz (25% out)");
  check(uartdw_rate() == 1500000u, "and the rate left at 1500000");

  {
    const uint8_t cmd[4] = { 0x01, 0x03, 0x0C, 0x00 };
    tx_n = 0;
    tx_room = 64;
    check(uartdw_send(cmd, 4, 100000u), "HCI_Reset sent");
    check(tx_n == 4 && memcmp(tx, cmd, 4) == 0, "its four bytes through THR in order");
    tx_room = 0;
    check(!uartdw_send(cmd, 1, 1000u), "a full FIFO times out");
  }

  {
    const uint8_t evt[7] = { 0x04, 0x0E, 0x04, 0x01, 0x03, 0x0C, 0x00 };
    memcpy(rx, evt, 7);
    rx_n = 7;
    rx_at = 0;
    check(uartdw_irq() == VECTOR_CLAIM, "a receive interrupt is claimed");
    check(uartdw_read(buf, sizeof buf) == 7 && memcmp(buf, evt, 7) == 0,
          "the Command Complete read back from the ring");
    check(uartdw_irq() == VECTOR_PASSON, "no interrupt pending: passed on");
  }

  {
    uint64_t in, out, ov;
    rx[0] = 0xAA; rx_n = 1; rx_at = 0; overrun = true;
    (void)uartdw_irq();
    uartdw_counts(&in, &out, &ov);
    check(ov == 1, "an overrun in LSR is counted");
    (void)uartdw_read(buf, sizeof buf);
  }

  busy_irq = true;
  usr_reads = 0;
  check(uartdw_irq() == VECTOR_CLAIM && usr_reads > 0, "a busy-detect interrupt cleared by reading USR");

  uartdw_flow(false);
  check((mcr & 0x22u) == 0, "flow off: RTS deasserted, AFCE off");
  uartdw_flow(true);
  check((mcr & 0x22u) == 0x22u, "flow on: automatic again");
  uartdw_wiring(false);
  uartdw_flow(true);
  check((mcr & 0x20u) == 0 && (mcr & 2u) != 0, "no RTS/CTS wired: RTS on, AFCE off");

  printf("uartdwtest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
