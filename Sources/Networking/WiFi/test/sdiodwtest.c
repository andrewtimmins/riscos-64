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

/* The host test of c.sdiodw: the DesignWare MMC SDIO host against a model
 * of the controller (self-clearing START and resets, write-1-to-clear
 * RINTSTS, a 256-word FIFO filled and drained as the card would) and of
 * an SDIO card answering CMD0, 5, 3, 7, 52 and 53.  No RK3399 here. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "kernel.h"
#include "wifi.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- what the module gives c.sdiodw --------------------------------------- */

static uint64_t clock_us;
bool wifi_verbose;

uint64_t wifi_now_us(void)
{
  return clock_us += 5;
}

void wifi_say(const char *fmt, ...)
{
  (void)fmt;
}

_kernel_oserror *sdio_rw_direct(bool write, unsigned fn, uint32_t addr, uint8_t in, uint8_t *out)
{
  (void)write; (void)fn; (void)addr; (void)in;
  if (out != NULL)
    *out = 0;
  return NULL;
}

/* --- the model --------------------------------------------------------------- */

#define FIFO 256u
static uint32_t r[0x80];               /* registers by word, up to &1FC */
static uint32_t fifo[FIFO];
static unsigned fifo_n;
static uint8_t  card_mem[8][0x20000];  /* each function's address space */
static uint32_t pending_bus[4096];     /* data the card has still to send (a read) */
static unsigned pending_n, pending_at, write_expect, write_got;
static bool     reading, writing, card_selected, card_ready;
static unsigned rca = 0x1234, ocr_tries;
static uint32_t write_fn, write_addr;
static bool     write_incr, absent;
static unsigned cmds_with_init, clock_updates, cmd53s;
static uint32_t last_cmd;

#define R(at) r[(at) / 4u]

static void finish_cmd(uint32_t resp, bool ok_crc)
{
  R(0x30) = resp;
  R(0x44) |= (1u << 2) | (ok_crc ? 0 : (1u << 6));
}

/* A command started: the card answers. */
static void run_cmd(uint32_t cmd)
{
  unsigned index = cmd & 0x3F;
  uint32_t arg = R(0x28);

  last_cmd = cmd;
  if ((cmd & (1u << 21)) != 0) {        /* update clock only */
    clock_updates++;
    return;
  }
  if ((cmd & (1u << 15)) != 0)
    cmds_with_init++;
  if (absent && index != 0) {
    R(0x44) |= 1u << 8;                 /* response timeout */
    return;
  }
  switch (index) {
  case 0:
    card_selected = false;
    R(0x44) |= 1u << 2;
    return;
  case 5:
    if (arg != 0 && ++ocr_tries >= 2)
      card_ready = true;
    finish_cmd((card_ready ? 0x80000000u : 0) | (1u << 28) | 0x00300000u, true);
    return;
  case 3:
    finish_cmd((uint32_t)rca << 16, true);
    return;
  case 7:
    card_selected = (arg >> 16) == rca;
    finish_cmd(0, true);
    return;
  case 52: {
    bool     wr = (arg >> 31) != 0;
    unsigned fn = (arg >> 28) & 7, addr = (arg >> 9) & 0x1FFFF;
    if (wr)
      card_mem[fn][addr] = (uint8_t)arg;
    finish_cmd(0x1000u | card_mem[fn][addr], true);
    return;
  }
  case 53: {
    bool     wr = (arg >> 31) != 0;
    unsigned fn = (arg >> 28) & 7, addr = (arg >> 9) & 0x1FFFF;
    bool     incr = (arg & (1u << 26)) != 0;
    unsigned total = R(0x20);
    cmd53s++;
    finish_cmd(0x1000u, true);
    if ((cmd & (1u << 9)) == 0 || ((cmd & (1u << 10)) != 0) != wr)
      check(false, "CMD53's data and direction bits agree with its argument");
    if (wr) {
      writing = true;
      write_expect = total;
      write_got = 0;
      write_fn = fn;
      write_addr = addr;
      write_incr = incr;
    } else {
      reading = true;
      pending_n = total / 4u;
      pending_at = 0;
      for (unsigned i = 0; i < pending_n; i++) {
        uint32_t w;
        memcpy(&w, &card_mem[fn][(incr ? addr + 4u * i : addr) & 0x1FFFF], 4);
        pending_bus[i] = w;
      }
    }
    return;
  }
  default:
    R(0x44) |= 1u << 8;
  }
}

/* The FIFO moved on, as the card unit would between reads of STATUS. */
static void advance(void)
{
  if (reading) {
    while (fifo_n < FIFO && pending_at < pending_n)
      fifo[fifo_n++] = pending_bus[pending_at++];
    if (pending_at == pending_n && fifo_n == 0) {
      reading = false;
      R(0x44) |= 1u << 3;               /* DTO */
    } else if (fifo_n != 0)
      R(0x44) |= 1u << 5;               /* RXDR */
  }
  if (writing) {
    while (fifo_n > 0) {
      uint32_t w = fifo[0];
      unsigned at = write_incr ? write_addr + write_got : write_addr;
      memcpy(&card_mem[write_fn][at & 0x1FFFF], &w, 4);
      memmove(fifo, fifo + 1, (fifo_n - 1) * 4);
      fifo_n--;
      write_got += 4;
    }
    if (write_got >= write_expect) {
      writing = false;
      R(0x44) |= 1u << 3;
    } else
      R(0x44) |= 1u << 4;               /* TXDR */
  }
}

uint32_t dw_model_read(unsigned at)
{
  if (at == 0x48) {
    advance();
    return (fifo_n << 17) | (fifo_n == 0 ? 1u << 2 : 0);
  }
  if (at == 0x200) {
    uint32_t w = fifo_n ? fifo[0] : 0;
    if (fifo_n) {
      memmove(fifo, fifo + 1, (fifo_n - 1) * 4);
      fifo_n--;
    }
    return w;
  }
  if (at == 0x44)
    advance();
  return R(at);
}

void dw_model_write(unsigned at, uint32_t v)
{
  switch (at) {
  case 0x00:                            /* CTRL: the resets clear themselves */
    if ((v & 2u) != 0)
      fifo_n = 0;
    R(at) = v & ~7u;
    return;
  case 0x44:
    R(at) &= ~v;
    return;
  case 0x2C:
    R(at) = v & ~(1u << 31);
    if ((v & (1u << 31)) != 0)
      run_cmd(v);
    return;
  case 0x200:
    if (fifo_n < FIFO)
      fifo[fifo_n++] = v;
    else
      check(false, "the FIFO overfilled");
    return;
  default:
    R(at) = v;
  }
}

/* --- the tests ------------------------------------------------------------------ */

int main(void)
{
  const sdio_host_t *h = &sdio_dwmmc;
  uint32_t           resp = 0, made = 0;
  uint8_t            buf[4096], back[4096];
  _kernel_oserror   *e;

  R(0x6C) = 0x5342270Au;                /* VERID 2.70a: the data port at &200 */
  e = h->start(0x1000, 24000000u);
  check(e == NULL, "the controller starts");
  check(R(0x08) == 15, "400 kHz from 12 MHz is CLKDIV 15");
  check(R(0x10) == 1, "the card clock on");
  check(clock_updates == 3, "three clock updates (off, divider, on)");
  check(R(0x14) == 0xFFFFFFFFu && R(0x24) == 0, "longest timeouts, nothing on the line");
  check(R(0x04) == 1, "the slot powered");

  e = h->command(0, 0, SDIO_R_NONE | SDIO_R_INIT, NULL);
  check(e == NULL && cmds_with_init == 1, "CMD0 with the initialisation clocks");
  check((last_cmd & (1u << 6)) == 0, "and no response expected");
  e = h->command(5, 0, SDIO_R_48, &resp);
  check(e == NULL && (resp >> 28 & 7) == 1, "CMD5 reads the OCR");
  check((last_cmd & (1u << 8)) == 0, "R4 has no CRC to check");
  for (unsigned i = 0; i < 4 && (resp & 0x80000000u) == 0; i++)
    (void)h->command(5, resp & 0xFFFFFF, SDIO_R_48, &resp);
  check((resp & 0x80000000u) != 0, "the card comes ready");
  e = h->command(3, 0, SDIO_R_48 | SDIO_R_CRC | SDIO_R_INDEX, &resp);
  check(e == NULL && (resp >> 16) == rca, "CMD3 gives the address");
  e = h->command(7, resp & 0xFFFF0000u, SDIO_R_48BUSY | SDIO_R_CRC | SDIO_R_INDEX, NULL);
  check(e == NULL && card_selected, "CMD7 selects it");

  /* CMD52 write then read back. */
  e = h->command(52, (1u << 31) | (1u << 28) | (0x1000Au << 9) | 0x5A, SDIO_R_48 | SDIO_R_CRC, &resp);
  check(e == NULL && card_mem[1][0x1000A] == 0x5A, "CMD52 writes a byte");
  e = h->command(52, (1u << 28) | (0x1000Au << 9), SDIO_R_48 | SDIO_R_CRC, &resp);
  check(e == NULL && (resp & 0xFF) == 0x5A, "and reads it back");

  h->set_wide();
  check(R(0x18) == 1, "4-bit bus");
  e = h->set_clock(25000000u, &made);
  check(e == NULL && R(0x08) == 0 && made == 12000000u, "25 MHz asked: 12 MHz, undivided");

  /* CMD53 block write of 8 blocks of 512 (more than the FIFO), then read. */
  for (unsigned i = 0; i < sizeof buf; i++)
    buf[i] = (uint8_t)(i * 13 + 1);
  e = h->data(true, (1u << 31) | (2u << 28) | (1u << 27) | (1u << 26) | (0x8000u << 9) | 8, buf, 8,
              512, &resp);
  check(e == NULL && memcmp(&card_mem[2][0x8000], buf, 4096) == 0,
        "4 KB written in blocks through the FIFO");
  check(R(0x1C) == 512 && R(0x20) == 4096, "BLKSIZ and BYTCNT set");
  memset(back, 0, sizeof back);
  e = h->data(false, (2u << 28) | (1u << 27) | (1u << 26) | (0x8000u << 9) | 8, back, 8, 512,
              &resp);
  check(e == NULL && memcmp(back, buf, 4096) == 0, "and read back");

  /* Byte mode: 64 bytes to a fixed address (a FIFO register of the chip). */
  e = h->data(false, (1u << 28) | (0x4000u << 9) | 64, back, 0, 64, &resp);
  check(e == NULL && R(0x20) == 64, "a 64-byte byte-mode read");

  /* The card interrupt: both possible bits on the line, cleared by ack. */
  h->card_interrupt(true);
  check(R(0x24) == ((1u << 16) | (1u << 24)) && (R(0x00) & (1u << 4)) != 0,
        "the card interrupt on the line (bits 16 and 24, INT_ENABLE)");
  R(0x44) |= 1u << 24;
  h->card_interrupt_ack();
  check((R(0x44) & (1u << 24)) == 0 && R(0x24) == ((1u << 16) | (1u << 24)),
        "acknowledged: cleared, the mask back");
  h->card_interrupt(false);
  check(R(0x24) == 0 && (R(0x00) & (1u << 4)) == 0, "and off");

  /* Nothing there: a response timeout is "did not answer". */
  absent = true;
  e = h->command(52, 0, SDIO_R_48 | SDIO_R_CRC, &resp);
  check(e != NULL && strstr(e->errmess, "did not answer") != NULL, "an absent card times out");
  absent = false;

  h->stop();
  check(R(0x10) == 0, "stopped: the clock off");

  /* clk_sdio from GPLL (HAL_RK3399 c.pbp, 06/12/2026): 594 MHz / 6 is
   * 99 MHz, 49.5 MHz after Rockchip's halving.  Identification just under
   * 400 kHz, default speed 24.75 MHz, high speed 49.5 MHz. */
  e = h->start(0x1000, 99000000u);
  check(e == NULL && R(0x08) == 62, "400 kHz from 49.5 MHz is CLKDIV 62 (399 kHz)");
  e = h->set_clock(25000000u, &made);
  check(e == NULL && R(0x08) == 1 && made == 24750000u, "25 MHz asked: 24.75 MHz, CLKDIV 1");
  e = h->set_clock(50000000u, &made);
  check(e == NULL && R(0x08) == 0 && made == 49500000u, "50 MHz asked: 49.5 MHz, undivided");
  e = h->set_clock(12000000u, &made);
  check(e == NULL && R(0x08) == 3 && made <= 12000000u, "12 MHz asked: 8.25 MHz, CLKDIV 3");
  h->stop();
  printf("sdiodwtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
