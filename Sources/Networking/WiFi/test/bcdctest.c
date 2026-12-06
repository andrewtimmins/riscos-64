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

/* The host test of c.bcdc's frame layer (06/12/2026): against a model of
 * the chip's side of SDPCM on function 2 (the SDIO core's interrupt
 * status and mailboxes, a queue of frames for the host, the window each
 * frame's header gives), that
 *
 *   - a frame carries the next sequence number and none is sent at the
 *     window's end (tx_max), as Linux's txctl_ok: until 06/12/2026 one
 *     more than the window was sent whenever it was full;
 *   - a header read that fails is handled as brcmf_sdio_rxfail(abort,
 *     rtx): function 2 aborted (CCCR &06), the read frame terminated, a
 *     NAK sent, and nothing read until the firmware says NAKHANDLED; or a
 *     second has gone with no answer;
 *   - a look stops at 50 frames and the next reads the rest whether or not
 *     the chip raises its status again (bcdc_more).
 *
 * No chip here, and no SDIO host: c.bcdc alone. */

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

/* --- the model ------------------------------------------------------------- */

#define SDIO_BASE        0x18002000u
#define REG_INTSTATUS    (SDIO_BASE + 0x20u)
#define REG_TOSBMAILBOX  (SDIO_BASE + 0x40u)
#define REG_TOHOSTMBDATA (SDIO_BASE + 0x4Cu)
#define FRAME_IND        (1u << 6)
#define HOST_INT         (1u << 7)
#define NAKHANDLED       0x0001u

chip_t   chip;
bool     wifi_verbose;
unsigned sdio_resets;

static long     now_cs;
static uint32_t intstatus, hmb;
static unsigned naks, int_acks, aborts, rf_terms, said;
static bool     fail_next_read;          /* the next function 2 read fails */
static uint8_t  window = 255;            /* the window each frame from the chip gives */

#define QUEUE 128
static uint8_t  queue[QUEUE][128];       /* frames for the host, whole */
static unsigned queue_len[QUEUE], q_head, q_tail, q_off;
static uint8_t  dropped[128];            /* the frame RF_TERM dropped, for a NAK to resend */
static unsigned dropped_len;

static uint8_t  sent_seq[64], sent_chan[64];
static unsigned sent;
static unsigned delivered;

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* A data frame from the chip: SDPCM header (window in the second word),
 * BCDC header, a 60-byte Ethernet frame of type &0800. */
static void queue_data(uint8_t seq)
{
  uint8_t *f = queue[q_tail % QUEUE];
  unsigned len = 12 + 4 + 60;

  memset(f, 0, 128);
  put16(f, len);
  put16(f + 2, ~len & 0xFFFFu);
  f[4] = seq;
  f[5] = 2;                              /* channel: data */
  f[7] = 12;                             /* data offset */
  f[9] = window;                         /* tx_max */
  f[12] = 2u << 4;                       /* BCDC version 2 */
  f[16 + 12] = 0x08;
  f[16 + 13] = 0x00;
  queue_len[q_tail % QUEUE] = len;
  q_tail++;
}

long wifi_now_cs(void) { return now_cs; }
uint64_t wifi_now_us(void) { return (uint64_t)now_cs * 10000u; }
void wifi_wait_chip(void) { now_cs++; }

void wifi_say(const char *fmt, ...)
{
  (void)fmt;
  said++;
}

unsigned wifi_limit(wifi_limit_t *l)
{
  (void)l;
  return 1;
}

uint32_t sdio_last_status(void) { return 0; }
unsigned sdio_block_size(unsigned fn) { (void)fn; return 512; }
uint32_t chip_backplane_base(void) { return 0x18000000u; }
_kernel_oserror *chip_set_window(uint32_t addr) { (void)addr; return NULL; }

static _kernel_oserror failed = { 0x81CC3, "WiFi: an SDIO data transfer failed" };

_kernel_oserror *sdio_rw_direct(bool write, unsigned fn, uint32_t addr, uint8_t in, uint8_t *out)
{
  if (write && fn == 0 && addr == 0x06 && in == 2)
    aborts++;
  if (out != NULL)
    *out = 0;
  return NULL;
}

uint8_t chip_readb(uint32_t f1addr, _kernel_oserror **ep)
{
  (void)f1addr;
  (void)ep;
  return 0;                              /* frame byte counts: 0 at once */
}

void chip_writeb(uint32_t f1addr, uint8_t v, _kernel_oserror **ep)
{
  (void)ep;
  if (f1addr == 0x1000Du && (v & 1u) != 0 && q_head != q_tail) {
    /* RF_TERM: the frame being read dropped (kept for a NAK) */
    rf_terms++;
    dropped_len = queue_len[q_head % QUEUE];
    memcpy(dropped, queue[q_head % QUEUE], sizeof dropped);
    q_head++;
    q_off = 0;
  }
}

uint32_t chip_readl(uint32_t addr, _kernel_oserror **ep)
{
  (void)ep;
  if (addr == REG_INTSTATUS)
    return intstatus;
  if (addr == REG_TOHOSTMBDATA)
    return hmb;
  return 0;
}

void chip_writel(uint32_t addr, uint32_t v, _kernel_oserror **ep)
{
  (void)ep;
  if (addr == REG_INTSTATUS)
    intstatus &= ~v;
  else if (addr == REG_TOSBMAILBOX) {
    if (v & 1u)
      naks++;
    if (v & 2u) {
      int_acks++;
      hmb = 0;
    }
  }
}

_kernel_oserror *sdio_rw_extended(bool write, unsigned fn, uint32_t addr, bool increment,
                                  void *buffer, uint32_t bytes)
{
  uint8_t *b = buffer;

  (void)addr;
  (void)increment;
  if (fn != 2)
    return NULL;
  if (write) {
    if (sent < sizeof sent_seq) {
      sent_seq[sent] = b[4];
      sent_chan[sent] = b[5] & 0x0Fu;
    }
    sent++;
    return NULL;
  }
  if (fail_next_read) {
    fail_next_read = false;
    return &failed;
  }
  memset(b, 0, bytes);
  if (q_head == q_tail)
    return NULL;                         /* length 0, check 0: no more */
  {
    unsigned len = queue_len[q_head % QUEUE];
    unsigned n = q_off + bytes > len ? (q_off < len ? len - q_off : 0) : bytes;
    memcpy(b, queue[q_head % QUEUE] + q_off, n);
    q_off += bytes;
    if (q_off >= len) {
      q_head++;
      q_off = 0;
    }
  }
  return NULL;
}

static void on_data(const uint8_t *frame, uint32_t len)
{
  (void)frame;
  if (len == 60)
    delivered++;
}

/* --- the tests ---------------------------------------------------------------- */

int main(void)
{
  uint8_t          eth[60];
  _kernel_oserror *e;

  chip.sdio_base = SDIO_BASE;
  bcdc_reset();
  bcdc_set_data_handler(on_data);
  memset(eth, 0, sizeof eth);

  /* The window.  Nothing heard yet (tx_max 0): one frame, carrying 255
   * (tx_seq starts at SDPCM_SEQ_WRAP - 1); then a frame from the chip says
   * the window runs to 2: frames 0 and 1 go, and 2 (tx_max itself) does
   * not; 2.5 s later the send is given up. */
  e = bcdc_send_data(eth, sizeof eth);
  check(e == NULL && sent == 1 && sent_seq[0] == 255 && sent_chan[0] == 2,
        "the first frame carries 255, on the data channel");
  window = 2;
  queue_data(0);
  intstatus = FRAME_IND;
  e = bcdc_send_data(eth, sizeof eth);
  check(e == NULL && sent == 2 && sent_seq[1] == 0 && delivered == 1,
        "the chip's frame read (delivered) while waiting, and the window then let 0 go");
  e = bcdc_send_data(eth, sizeof eth);
  check(e == NULL && sent == 3 && sent_seq[2] == 1, "and 1");
  said = 0;
  e = bcdc_send_data(eth, sizeof eth);
  check(e != NULL && sent == 3, "but not 2, the window's end (tx_max): given up after 2.5 s");
  check(bcdc_tx_stalls == 1 && said == 2, "the wait over a second and the giving up both said");
  window = 4;
  queue_data(1);
  intstatus = FRAME_IND;
  e = bcdc_send_data(eth, sizeof eth);
  check(e == NULL && sent == 4 && sent_seq[3] == 2, "a wider window: 2 goes, the same frame number");

  /* A header read that fails: aborted, terminated, NAKed; nothing read
   * until NAKHANDLED, then the frame the chip sends again and the next. */
  delivered = 0;
  queue_data(2);
  queue_data(3);
  intstatus = FRAME_IND;
  fail_next_read = true;
  (void)bcdc_poll();
  check(aborts == 1 && rf_terms == 1 && naks == 1 && delivered == 0 && bcdc_naks == 1,
        "a failed header read: function 2 aborted, the frame terminated, a NAK sent");
  intstatus = FRAME_IND;
  (void)bcdc_poll();
  check(delivered == 0, "nothing read while the NAK is outstanding");
  /* the firmware resends the dropped frame and says so */
  memmove(queue[(q_head - 1) % QUEUE], dropped, sizeof dropped);
  queue_len[(q_head - 1) % QUEUE] = dropped_len;
  q_head--;
  hmb = NAKHANDLED;
  intstatus = HOST_INT;
  (void)bcdc_poll();
  check(delivered == 2 && int_acks >= 1, "NAKHANDLED: the frame sent again, and the next, read");

  /* A NAK the firmware never answers: reading again after a second. */
  delivered = 0;
  queue_data(4);
  queue_data(5);
  intstatus = FRAME_IND;
  fail_next_read = true;
  (void)bcdc_poll();
  check(naks == 2 && delivered == 0, "another failed header read, another NAK");
  now_cs += 50;
  (void)bcdc_poll();
  check(delivered == 0, "half a second on: still waiting");
  now_cs += 60;
  said = 0;
  (void)bcdc_poll();
  check(delivered == 1 && bcdc_nak_timeouts == 1 && said == 1,
        "over a second with no NAKHANDLED: said, and reading again (the rest)");

  /* 60 frames waiting: a look reads 50 and says there are more; the next
   * reads the rest though the chip's status says nothing new. */
  delivered = 0;
  for (unsigned i = 0; i < 60; i++)
    queue_data((uint8_t)(6 + i));
  intstatus = FRAME_IND;
  (void)bcdc_poll();
  check(delivered == 50 && bcdc_more(), "a look stops at 50 frames, with more waiting");
  check(intstatus == 0, "the status it found cleared");
  (void)bcdc_poll();
  check(delivered == 60 && !bcdc_more(), "the next look reads the other 10 without a new status");
  (void)bcdc_poll();
  check(delivered == 60, "and then there is nothing");

  printf("bcdctest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
