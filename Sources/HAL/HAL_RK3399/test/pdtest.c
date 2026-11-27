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

/* pdtest: c.usbpd against a fake FUSB302 (its FIFOs, tokens and
 * read-to-clear interrupts, as the datasheet describes them) and a fake PD
 * source.  After every message sent the rule is checked: a Request never
 * names a PDO above 5 V or asks for more than 2.5 A. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "typec.h"
#include "usbpd.h"

static struct {
  uint8_t  reg[256];
  uint8_t  rx[512];
  unsigned rx_in, rx_out;
  uint8_t  tx[64];
  unsigned tx_n;
  uint64_t now;
  bool     ack;                         /* the source acknowledges what we send */
  bool     may_hard_reset;
  bool     rp_3a;                         /* the source's Rp says 3.0 A */
  unsigned hard_resets;
  /* what we sent last */
  unsigned sent, sent_type, sent_n, sent_id;
  uint32_t sent_obj[7];
  uint32_t caps[7];
  unsigned ncaps;
  unsigned src_id;
} f;

static unsigned failures, checks;
static char     lastlog[512];

void hlog(const char *format, ...)
{
  va_list a;
  va_start(a, format);
  vsnprintf(lastlog, sizeof lastlog, format, a);
  va_end(a);
  if (getenv("PD_VERBOSE"))
    printf("    log: %s\n", lastlog);
}

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); \
  printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t fixed(unsigned mv, unsigned ma)
{
  return ((uint32_t)(mv / 50u) << 10) | (ma / 10u);
}

/* The rule, on every Request. */
static void check_request(void)
{
  unsigned pos = (f.sent_obj[0] >> 28) & 7u, op = (f.sent_obj[0] >> 10) & 0x3FFu,
           max = f.sent_obj[0] & 0x3FFu;
  CHECK(pos >= 1 && pos <= f.ncaps, "Request names object %u of %u", pos, f.ncaps);
  if (pos >= 1 && pos <= f.ncaps) {
    uint32_t p = f.caps[pos - 1];
    CHECK((p >> 30) == 0 && ((p >> 10) & 0x3FFu) * 50u <= 5000u,
          "Request for a PDO above 5 V: &%08X", (unsigned)p);
    CHECK(op * 10u <= (p & 0x3FFu) * 10u, "Request above the PDO's current");
  }
  CHECK(op * 10u <= 2500u && max * 10u <= 2500u, "Request above 2.5 A: %u %u", op, max);
}

/* The FIFO written: one packet, parsed from its tokens. */
static void transmit(void)
{
  unsigned i = 0, len;
  uint16_t hdr;

  CHECK(f.tx_n >= 11 && f.tx[0] == 0x12 && f.tx[1] == 0x12 && f.tx[2] == 0x12 && f.tx[3] == 0x13,
        "TX: not an SOP packet");
  i = 4;
  CHECK((f.tx[i] & 0xE0) == 0x80, "TX: no PACKSYM");
  len = f.tx[i++] & 0x1Fu;
  hdr = (uint16_t)(f.tx[i] | f.tx[i + 1] << 8);
  f.sent_type = hdr & 0x1Fu;
  f.sent_n = (hdr >> 12) & 7u;
  f.sent_id = (hdr >> 9) & 7u;
  CHECK(len == 2 + 4 * f.sent_n, "TX: PACKSYM %u for %u objects", len, f.sent_n);
  CHECK((hdr & 0x0100) == 0 && (hdr & 0x0020) == 0, "TX: not sink/UFP: &%04X", hdr);
  CHECK(((hdr >> 6) & 3u) == 1u, "TX: not revision 2.0: &%04X", hdr);
  i += 2;
  for (unsigned o = 0; o < f.sent_n; o++, i += 4)
    f.sent_obj[o] = (uint32_t)f.tx[i] | (uint32_t)f.tx[i + 1] << 8 | (uint32_t)f.tx[i + 2] << 16 |
                    (uint32_t)f.tx[i + 3] << 24;
  CHECK(f.tx[i] == 0xFF && f.tx[i + 1] == 0x14 && f.tx[i + 2] == 0xFE && f.tx[i + 3] == 0xA1,
        "TX: tail not JAM_CRC EOP TXOFF TXON");
  f.sent++;
  if (f.sent_type == 2 && f.sent_n == 1)
    check_request();
  f.reg[0x3E] |= f.ack ? 0x04 : 0x10;    /* I_TXSENT or I_RETRYFAIL */
  f.tx_n = 0;
}

int typec_i2c_read(unsigned reg, uint8_t *value)
{
  if (reg == 0x43) {
    *value = f.rx_out < f.rx_in ? f.rx[f.rx_out++] : 0;
    return 0;
  }
  if (reg == 0x41)
    f.reg[0x41] = (uint8_t)(f.rx_out < f.rx_in ? 0x08 : 0x28);
  *value = f.reg[reg];
  if (reg == 0x3E || reg == 0x3F || reg == 0x42)
    f.reg[reg] = 0;
  return 0;
}

int typec_i2c_write(unsigned reg, uint8_t value)
{
  if (reg == 0x09 && (value & 0x40)) {
    f.hard_resets++;
    f.reg[0x3E] |= 0x08;                /* I_HARDSENT */
    value &= (uint8_t)~0x40;
  }
  if (reg == 0x06 && (value & 0x40)) {
    f.tx_n = 0;
    value &= (uint8_t)~0x40;
  }
  if (reg == 0x07 && (value & 0x04)) {
    f.rx_in = f.rx_out = 0;
    value &= (uint8_t)~0x04;
  }
  if (reg == 0x0C)
    value = 0;
  f.reg[reg] = value;
  return 0;
}

int typec_i2c_read_n(unsigned reg, uint8_t *to, unsigned n)
{
  for (unsigned i = 0; i < n; i++)
    (void)typec_i2c_read(reg == 0x43 ? reg : reg + i, &to[i]);
  return 0;
}

int typec_i2c_write_n(unsigned reg, const uint8_t *from, unsigned n)
{
  if (reg != 0x43)
    return -1;
  for (unsigned i = 0; i < n; i++) {
    if (f.tx_n < sizeof f.tx)
      f.tx[f.tx_n++] = from[i];
    if (from[i] == 0xA1 && i == n - 1)
      transmit();
  }
  return 0;
}

bool typec_int_asserted(void)
{
  return (f.reg[0x3E] & 0x1F) != 0 || f.reg[0x3F] != 0;
}

uint64_t typec_now_us(void)
{
  return f.now;
}

bool typec_source_3a(void)
{
  return f.rp_3a;
}

bool typec_may_hard_reset(int *percent, int *mv)
{
  *percent = f.may_hard_reset ? 50 : 2;
  *mv = f.may_hard_reset ? 3900 : 3500;
  return f.may_hard_reset;
}

/* The source sends a message: into the RX FIFO, GoodCRC sent for it. */
static void source_sends(unsigned type, unsigned n, const uint32_t *obj, int id)
{
  uint16_t hdr = (uint16_t)((n << 12) | ((id < 0 ? f.src_id : (unsigned)id) << 9) | 0x0100 |
                            (2u << 6) | 0x0020 | type);
  if (id < 0)
    f.src_id = (f.src_id + 1) & 7u;
  f.rx[f.rx_in++] = 0xE0;
  f.rx[f.rx_in++] = (uint8_t)hdr;
  f.rx[f.rx_in++] = (uint8_t)(hdr >> 8);
  for (unsigned o = 0; o < n; o++)
    for (unsigned k = 0; k < 4; k++)
      f.rx[f.rx_in++] = (uint8_t)(obj[o] >> (8 * k));
  for (unsigned k = 0; k < 4; k++)
    f.rx[f.rx_in++] = 0x5A;             /* the CRC */
  f.reg[0x3F] |= 0x01;
}

static void send_caps(void)
{
  source_sends(1, f.ncaps, f.caps, -1);
}

/* Time passing, the worker calling as often as asked. */
static void run_ms(unsigned ms)
{
  uint64_t end = f.now + ms * 1000ull;
  while (f.now < end) {
    unsigned us = usbpd_service();
    CHECK(us >= 1000 && us <= 100000, "interval %u us", us);
    f.now += us;
  }
}

/* Within the source's 24 ms. */
static void run_answer(void)
{
  unsigned before = f.sent;
  uint64_t start = f.now;
  while (f.sent == before && f.now - start < 24000) {
    unsigned us = usbpd_service();
    f.now += us;
  }
  CHECK(f.sent != before, "no answer within 24 ms");
}

static void fresh(void)
{
  usbpd_detach();
  memset(&f, 0, sizeof f);
  f.ack = true;
  f.now = 1000000;
  f.reg[0x06] = 0x24;
  f.caps[0] = fixed(5000, 3000) | (1u << 26);
  f.caps[1] = fixed(9000, 3000);
  f.caps[2] = fixed(15000, 3000);
  f.caps[3] = fixed(20000, 2250);
  f.ncaps = 4;
  CHECK(usbpd_attach(1), "attach");
}

static unsigned mv_now(void) { unsigned mv, ma; usbpd_contract(&mv, &ma); return mv; }
static unsigned ma_now(void) { unsigned mv, ma; usbpd_contract(&mv, &ma); return ma; }

static void test_contract(void)
{
  char line[300];

  fresh();
  CHECK((f.reg[0x03] & 0x07) == 0x05, "Switches1 &%02X: AUTO_CRC and TXCC1", f.reg[0x03]);
  run_ms(50);
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2 && f.sent_n == 1, "not a Request: %u/%u", f.sent_type, f.sent_n);
  CHECK(f.sent_obj[0] == ((1u << 28) | (1u << 25) | (1u << 24) | (250u << 10) | 250u),
        "RDO &%08X", (unsigned)f.sent_obj[0]);
  CHECK(f.sent_id == 0, "first message ID %u", f.sent_id);
  run_ms(5);
  source_sends(3, 0, NULL, -1);
  run_ms(30);
  CHECK(mv_now() == 0, "contract before PS_RDY");
  source_sends(6, 0, NULL, -1);
  run_ms(5);
  CHECK(mv_now() == 5000 && ma_now() == 2500, "contract %u %u", mv_now(), ma_now());
  usbpd_describe(line, sizeof line);
  CHECK(strncmp(line, "USB PD contract: 5.00 V at 2.50 A", 33) == 0, "describe: %s", line);

  /* Get_Sink_Cap: 5 V 2.5 A, with the next message ID. */
  source_sends(8, 0, NULL, -1);
  run_answer();
  CHECK(f.sent_type == 4 && f.sent_n == 1 && f.sent_obj[0] == ((1u << 26) | (100u << 10) | 250u),
        "Sink_Capabilities &%08X", (unsigned)f.sent_obj[0]);
  CHECK(f.sent_id == 1, "second message ID %u", f.sent_id);

  /* A retry of the same message (same ID) is dropped. */
  {
    unsigned before = f.sent;
    source_sends(8, 0, NULL, (int)((f.src_id - 1) & 7u));
    run_ms(30);
    CHECK(f.sent == before, "a repeated message ID was answered");
  }

  /* New capabilities: a new Request. */
  f.caps[0] = fixed(5000, 1500);
  f.ncaps = 2;
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2 && (f.sent_obj[0] & 0x3FF) == 150, "re-request &%08X",
        (unsigned)f.sent_obj[0]);
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  CHECK(mv_now() == 5000 && ma_now() == 1500, "contract %u %u", mv_now(), ma_now());
}

static void test_no_5v(void)
{
  fresh();
  f.caps[0] = fixed(9000, 3000);
  f.caps[1] = fixed(20000, 5000);
  f.ncaps = 2;
  send_caps();
  run_ms(100);
  CHECK(f.sent == 0, "something sent with no 5 V offer (type %u)", f.sent_type);
  CHECK((f.reg[0x03] & 0x04) == 0, "still acknowledging with no 5 V offer");
  CHECK(mv_now() == 0, "contract with no 5 V offer");
}

static void test_odd_pdos(void)
{
  fresh();
  f.caps[0] = fixed(5000, 900);
  f.caps[1] = (1u << 30) | (100u << 20) | (100u << 10) | 100u;     /* battery */
  f.caps[2] = (2u << 30) | (100u << 20) | (90u << 10) | 300u;      /* variable 4.5-5 V 3 A */
  f.caps[3] = (3u << 30) | 0x123456u;                              /* PPS */
  f.caps[4] = fixed(4000, 3000);                                   /* below 5 V: not ours */
  f.ncaps = 5;
  send_caps();
  run_answer();
  CHECK(((f.sent_obj[0] >> 28) & 7u) == 1 && (f.sent_obj[0] & 0x3FF) == 90,
        "odd PDOs: RDO &%08X", (unsigned)f.sent_obj[0]);
}

static void test_reject_wait(void)
{
  fresh();
  send_caps();
  run_answer();
  source_sends(4, 0, NULL, -1);
  run_ms(10);
  CHECK(mv_now() == 0, "contract after Reject");

  fresh();
  send_caps();
  run_answer();
  source_sends(12, 0, NULL, -1);         /* Wait */
  {
    unsigned before = f.sent;
    run_ms(50);
    CHECK(f.sent == before, "asked again too soon after Wait");
    run_ms(80);
    CHECK(f.sent == before + 1 && f.sent_type == 2, "not asked again after Wait");
  }
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  CHECK(mv_now() == 5000, "no contract after Wait then Accept");

  /* No Accept at all. */
  fresh();
  send_caps();
  run_answer();
  run_ms(300);
  CHECK(mv_now() == 0, "contract with no Accept");
  /* Not acknowledged. */
  fresh();
  f.ack = false;
  send_caps();
  run_answer();
  run_ms(20);
  CHECK(mv_now() == 0, "contract with the Request unacknowledged");
}

static void test_hard_reset(void)
{
  /* Silent source, battery too low: no Hard Reset. */
  fresh();
  run_ms(5000);
  CHECK(f.hard_resets == 0, "Hard Reset with the battery low (%u)", f.hard_resets);
  /* Battery fine: one after 620 ms, and at most two each attach. */
  fresh();
  f.may_hard_reset = true;
  run_ms(600);
  CHECK(f.hard_resets == 0, "Hard Reset before 620 ms");
  run_ms(50);
  CHECK(f.hard_resets == 1, "no Hard Reset after 620 ms (%u)", f.hard_resets);
  run_ms(5500);
  CHECK(f.hard_resets == 2, "Hard Resets: %u, not 2", f.hard_resets);
  /* Then a replug: Rd off both pins for 300 ms, then back. */
  run_ms(4600);
  CHECK((f.reg[0x02] & 0x03) == 0, "replug: Rd still on: &%02X", f.reg[0x02]);
  run_ms(320);
  CHECK((f.reg[0x02] & 0x03) == 0x03, "replug: Rd not back: &%02X", f.reg[0x02]);
  run_ms(20000);
  CHECK(f.hard_resets == 2 && (f.reg[0x02] & 0x03) == 0x03, "after the replug: %u &%02X",
        f.hard_resets, f.reg[0x02]);
  CHECK(mv_now() == 0, "contract from nothing");
  /* The Type-C layer sees our replug as a detach and attaches again
   * (27/11/2026: a plain Type-C charger was replugged every 11 s): that
   * attach must remember the failures and give up, not start over. */
  fresh();
  f.may_hard_reset = true;
  run_ms(650 + 5500 + 4600);              /* two Hard Resets, then Rd off */
  CHECK((f.reg[0x02] & 0x03) == 0, "replug (again): Rd still on: &%02X", f.reg[0x02]);
  run_ms(320);
  run_ms(600);                            /* the Type-C layer's attach, as on the board */
  CHECK(usbpd_attach(1), "attach after the replug");
  run_ms(30000);
  CHECK(f.hard_resets == 2 && (f.reg[0x02] & 0x03) == 0x03,
        "after our replug's attach: Hard Resets %u, not 2; Rd &%02X", f.hard_resets,
        f.reg[0x02]);
  /* A source whose Rp says 3.0 A already gives all the board takes: no
   * Hard Reset or replug, which would take VBUS away and wedge the
   * built-in keyboard (27/11/2026). */
  fresh();
  f.may_hard_reset = true;
  f.rp_3a = true;
  run_ms(30000);
  CHECK(f.hard_resets == 0 && (f.reg[0x02] & 0x03) == 0x03,
        "Rp 3.0 A: Hard Resets %u, Rd &%02X", f.hard_resets, f.reg[0x02]);
  CHECK(mv_now() == 0, "Rp 3.0 A: a contract from nothing");
  /* But capabilities sent at attach are still taken. */
  fresh();
  f.rp_3a = true;
  f.src_id = 0;
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2, "Rp 3.0 A with capabilities: no Request (type %u)", f.sent_type);
  /* A later attach (a person's replug) starts afresh. */
  fresh();
  f.may_hard_reset = true;
  run_ms(700);
  CHECK(f.hard_resets == 1, "a new attach: Hard Resets %u, not 1", f.hard_resets);
  /* After a Hard Reset, the source's capabilities: a contract, IDs from 0. */
  fresh();
  f.may_hard_reset = true;
  run_ms(700);
  f.src_id = 0;
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2 && f.sent_id == 0, "after Hard Reset: type %u ID %u", f.sent_type,
        f.sent_id);
  /* A Hard Reset from the source ends a contract. */
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  CHECK(mv_now() == 5000, "no contract");
  f.reg[0x3E] |= 0x01;
  run_ms(5);
  CHECK(mv_now() == 0, "contract kept over a Hard Reset");
  f.src_id = 0;
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2 && f.sent_id == 0, "after the source's Hard Reset: ID %u", f.sent_id);
}

static void test_soft_reset(void)
{
  fresh();
  send_caps();
  run_answer();
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  f.src_id = 0;
  source_sends(13, 0, NULL, -1);
  run_answer();
  CHECK(f.sent_type == 3 && f.sent_id == 0, "Soft_Reset: answered %u ID %u", f.sent_type,
        f.sent_id);
  send_caps();
  run_answer();
  CHECK(f.sent_type == 2 && f.sent_id == 1, "after Soft_Reset: %u ID %u", f.sent_type, f.sent_id);
}

static void test_detach(void)
{
  fresh();
  usbpd_detach();
  CHECK(!usbpd_on() && f.reg[0x03] == 0x20 && (f.reg[0x06] & 0x20) != 0 && f.reg[0x0B] == 0x07,
        "detach: Switches1 &%02X Control0 &%02X Power &%02X", f.reg[0x03], f.reg[0x06],
        f.reg[0x0B]);
  CHECK(usbpd_service() == 100000, "detached: interval");
}

int main(void)
{
  test_contract();
  test_no_5v();
  test_odd_pdos();
  test_reject_wait();
  test_hard_reset();
  test_soft_reset();
  test_detach();
  printf("pdtest: %u checks, %u failures\n", checks, failures);
  return failures != 0;
}
