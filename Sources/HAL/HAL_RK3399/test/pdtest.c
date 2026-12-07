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
  unsigned refuse_fifo;                 /* FIFO writes refused (I2C no ACK) from now */
  bool     refuse_after_ident;          /* ... starting once Discover Identity has gone */
  bool     vconn;                       /* c.typec supplies VCONN (typec_vconn) */
  unsigned vconn_ons, vconn_offs;
  /* what we sent last */
  unsigned sent, sent_type, sent_n, sent_id;
  uint32_t sent_obj[7];
  uint32_t caps[7];
  unsigned ncaps;
  unsigned src_id;
  /* A scripted partner for the alternate mode (Doc.Plans.USBPD): it
   * answers what we send at once, as a partner within its 24 ms would. */
  struct {
    bool     on;
    bool     dr_accept;                 /* our DR_Swap: Accept, else Reject */
    bool     modal;                     /* Discover Identity: modal operation supported */
    unsigned vid, pid;
    uint16_t svids[16];
    unsigned nsvids;
    uint32_t modes[6];
    unsigned nmodes;
    uint32_t status;                    /* the DP Status VDO it answers with */
    unsigned nak_cmd;                   /* NAK this command */
    unsigned busy_cmd, busy_n;          /* BUSY this command so many times */
    unsigned silent_cmd;                /* never answer this command */
    unsigned unack_cmd;                 /* no GoodCRC for this command */
    bool     sink;                      /* it is a sink: Requests our capabilities */
    unsigned req_pos, req_ma;
    unsigned seen[32];                  /* VDM commands we sent it */
    unsigned svid_asks;
    uint32_t conf;                      /* the Configure VDO we sent */
    unsigned dr_swaps, accepts, ps_rdys, rejects, src_caps, waits;
    uint32_t src_pdo;
  } p;
} f;

static unsigned failures, checks;
static char     lastlog[512];
static char     nonelog[512];           /* the last "acknowledged none" line */

void hlog(const char *format, ...)
{
  va_list a;
  va_start(a, format);
  vsnprintf(lastlog, sizeof lastlog, format, a);
  va_end(a);
  if (strstr(lastlog, "acknowledged none") != NULL)
    strcpy(nonelog, lastlog);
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

static void source_sends(unsigned type, unsigned n, const uint32_t *obj, int id);

/* The scripted partner's answer to what we just sent (f.sent_*). */
static void partner_answers(void)
{
  if (f.sent_n == 0) {
    if (f.sent_type == 9) {             /* DR_Swap */
      f.p.dr_swaps++;
      source_sends(f.p.dr_accept ? 3 : 4, 0, NULL, -1);
    } else if (f.sent_type == 3) {
      f.p.accepts++;
    } else if (f.sent_type == 6) {
      f.p.ps_rdys++;
    } else if (f.sent_type == 4) {
      f.p.rejects++;
    } else if (f.sent_type == 12) {
      f.p.waits++;
    }
    return;
  }
  if (f.sent_type == 1 && f.sent_n == 1) {   /* our Source_Capabilities */
    f.p.src_caps++;
    f.p.src_pdo = f.sent_obj[0];
    if (f.p.sink) {
      uint32_t rdo = ((uint32_t)f.p.req_pos << 28) | (1u << 25) | ((f.p.req_ma / 10u) << 10) |
                     (f.p.req_ma / 10u);
      source_sends(2, 1, &rdo, -1);
    }
    return;
  }
  if (f.sent_type != 15)
    return;
  {
    uint32_t h = f.sent_obj[0], o[7];
    unsigned cmd = h & 0x1Fu, n = 1, cmdt = 1;

    CHECK((h & 0x8000u) != 0 && ((h >> 6) & 3u) == 0 && ((h >> 13) & 3u) == 0,
          "VDM: not a structured version 1.0 request: &%08X", (unsigned)h);
    if (cmd < 32)
      f.p.seen[cmd]++;
    if (cmd == f.p.silent_cmd)
      return;
    if (cmd == f.p.busy_cmd && f.p.busy_n > 0) {
      f.p.busy_n--;
      cmdt = 3;
    } else if (cmd == f.p.nak_cmd) {
      cmdt = 2;
    } else {
      switch (cmd) {
      case 1:
        CHECK((h >> 16) == 0xFF00u, "Discover Identity not to the PD SID: &%08X", (unsigned)h);
        o[1] = (f.p.modal ? 1u << 26 : 0u) | (2u << 27) | f.p.vid;
        o[2] = 0;
        o[3] = (uint32_t)f.p.pid << 16;
        n = 4;
        break;
      case 2: {
        unsigned from = f.p.svid_asks * 12u, k;
        f.p.svid_asks++;
        for (k = 0; k < 6 && from + 2 * k < f.p.nsvids; k++)
          o[1 + k] = (uint32_t)f.p.svids[from + 2 * k] << 16 |
                     (from + 2 * k + 1 < f.p.nsvids ? f.p.svids[from + 2 * k + 1] : 0u);
        if (k < 6 && (from + 2 * k >= f.p.nsvids) && (f.p.nsvids % 2 == 0 || k == 0))
          o[1 + k++] = 0;                 /* the end */
        n = 1 + k;
        break;
      }
      case 3:
        CHECK((h >> 16) == 0xFF01u, "Discover Modes not for DisplayPort");
        for (unsigned k = 0; k < f.p.nmodes; k++)
          o[1 + k] = f.p.modes[k];
        n = 1 + f.p.nmodes;
        break;
      case 16:
        CHECK(f.sent_n == 2 && (f.sent_obj[1] & 3u) == 1u, "Status Update: our status &%08X",
              (unsigned)f.sent_obj[1]);
        o[1] = f.p.status;
        n = 2;
        break;
      case 17:
        f.p.conf = f.sent_n >= 2 ? f.sent_obj[1] : 0;
        break;
      default:
        break;
      }
    }
    o[0] = (h & 0xFFFF0000u) | 0x8000u | (h & 0x0700u) | (cmdt << 6) | cmd;
    source_sends(15, n, o, -1);
  }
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
  /* Our header's roles are the ones the automatic GoodCRC uses
   * (Switches1 POWERROLE bit 7, DATAROLE bit 4), always. */
  CHECK(((hdr >> 8) & 1u) == ((f.reg[0x03] >> 7) & 1u) &&
        ((hdr >> 5) & 1u) == ((f.reg[0x03] >> 4) & 1u),
        "TX: header roles &%04X against Switches1 &%02X", hdr, f.reg[0x03]);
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
  {
    bool ack = f.ack;
    if (f.p.on && f.sent_type == 15 && f.sent_n >= 1 && (f.sent_obj[0] & 0x1Fu) == f.p.unack_cmd)
      ack = false;
    f.reg[0x3E] |= ack ? 0x04 : 0x10;    /* I_TXSENT or I_RETRYFAIL */
    f.tx_n = 0;
    if (f.p.on && ack)
      partner_answers();
  }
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
  if (f.refuse_fifo > 0 && (!f.refuse_after_ident || f.p.seen[1] > 0)) {
    f.refuse_fifo--;
    return 2;                           /* HAL_IICStatus_NoACK */
  }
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

void typec_delay_us(unsigned us)
{
  f.now += us;
}

bool typec_source_3a(void)
{
  return f.rp_3a;
}

/* c.typec's VCONN, as c.typec does it: Switches0 rewritten too. */
bool typec_vconn(bool on)
{
  if (on && !f.vconn)
    f.vconn_ons++;
  if (!on && f.vconn)
    f.vconn_offs++;
  f.vconn = on;
  return true;
}

bool typec_vconn_on(void)
{
  return f.vconn;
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
  CHECK(f.hard_resets == 0 && f.sent_type == 13 && f.sent_n == 0 && f.sent_id == 0,
        "no Soft_Reset after 620 ms (type %u n %u ID %u, Hard Resets %u)", f.sent_type, f.sent_n,
        f.sent_id, f.hard_resets);
  run_ms(110);
  CHECK(f.hard_resets == 1, "no Hard Reset 100 ms after the unanswered Soft_Reset (%u)",
        f.hard_resets);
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
  run_ms(760 + 5500 + 4600);              /* Soft_Reset, two Hard Resets, then Rd off */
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
  /* A PD source that was up before we listened (07/12/2026, Andy's
   * Samsung monitor at boot: Rp 3.0 A, its capabilities unheard): the
   * Soft_Reset, its Accept, its capabilities again, a contract; VBUS
   * never touched. */
  fresh();
  f.rp_3a = true;
  run_ms(650);
  CHECK(f.sent_type == 13 && f.hard_resets == 0, "Rp 3.0 A, silent: no Soft_Reset (type %u)",
        f.sent_type);
  f.src_id = 0;
  source_sends(3, 0, NULL, -1);           /* Accept */
  run_ms(20);
  send_caps();
  run_answer();
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  CHECK(mv_now() == 5000 && f.hard_resets == 0 && (f.reg[0x02] & 0x03) == 0x03,
        "Soft_Reset then capabilities: %u mV, Hard Resets %u", mv_now(), f.hard_resets);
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
  run_ms(800);
  CHECK(f.hard_resets == 1, "a new attach: Hard Resets %u, not 1", f.hard_resets);
  /* After a Hard Reset, the source's capabilities: a contract, IDs from 0. */
  fresh();
  f.may_hard_reset = true;
  run_ms(800);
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


/* --- DisplayPort alternate mode ------------------------------------------- */

#define CAP_UFP_D(pins, receptacle) \
  ((receptacle) ? ((uint32_t)(pins) << 16) | (1u << 6) | (1u << 2) | 1u \
                : ((uint32_t)(pins) << 8) | (1u << 2) | 1u)
#define PINC (1u << 2)
#define PIND (1u << 3)
#define PINE (1u << 4)

static usbpd_dp_t dp_now(void)
{
  usbpd_dp_t d;
  memset(&d, 0, sizeof d);
  usbpd_dp_state(&d);
  return d;
}

/* A powered dock or monitor: a source with Dual-Role Data in its first
 * PDO, DisplayPort with pin assignments C and D. */
static void dock(void)
{
  fresh();
  f.caps[0] = fixed(5000, 3000) | (1u << 26) | (1u << 25);
  f.p.on = true;
  f.p.dr_accept = true;
  f.p.modal = true;
  f.p.vid = 0x1234;
  f.p.pid = 0x5678;
  f.p.svids[0] = 0x8087;
  f.p.svids[1] = 0xFF01;
  f.p.nsvids = 2;
  f.p.modes[0] = CAP_UFP_D(PINC | PIND, true);
  f.p.nmodes = 1;
  f.p.status = 0x1Au | (1u << 7);      /* connected UFP_D, enabled, multi-function; HPD high */
}

static void contract_now(void)
{
  send_caps();
  run_answer();
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
}

static void test_dp_dock(void)
{
  char line[600];
  usbpd_dp_t d;

  dock();
  contract_now();
  CHECK(mv_now() == 5000, "dock: no contract");
  d = dp_now();
  CHECK(d.state == USBPD_DP_DISCOVERING && f.p.dr_swaps == 0, "dock: DR_Swap too soon");
  run_ms(400);
  CHECK(f.p.dr_swaps == 1, "dock: DR_Swaps %u", f.p.dr_swaps);
  CHECK((f.reg[0x03] & 0x10) != 0 && (f.reg[0x03] & 0x80) == 0, "dock: Switches1 &%02X",
        f.reg[0x03]);
  CHECK(f.p.seen[1] == 1 && f.p.seen[2] == 1 && f.p.seen[3] == 1 && f.p.seen[4] == 1 &&
        f.p.seen[16] == 1 && f.p.seen[17] == 1, "dock: VDMs %u %u %u %u %u %u", f.p.seen[1],
        f.p.seen[2], f.p.seen[3], f.p.seen[4], f.p.seen[16], f.p.seen[17]);
  CHECK(f.p.conf == ((PIND << 8) | (1u << 2) | 2u), "dock: Configure &%08X", (unsigned)f.p.conf);
  d = dp_now();
  CHECK(d.state == USBPD_DP_CONFIGURED && d.pin == 'D' && d.lanes == 2 && d.hpd == 1 &&
        d.flip == 0 && d.vid == 0x1234 && d.pid == 0x5678, "dock: state %u pin %c lanes %u "
        "hpd %u vid %X pid %X", d.state, d.pin ? (char)d.pin : '-', d.lanes, d.hpd, d.vid, d.pid);
  usbpd_describe(line, sizeof line);
  CHECK(strncmp(line, "USB PD contract: 5.00 V at 2.50 A", 33) == 0 &&
        strstr(line, "USB-C DisplayPort: pin assignment D, 2 lanes, HPD high") != NULL,
        "dock: describe: %s", line);
  CHECK(usbpd_service() <= 4000, "dock: active interval");

  /* Attention: HPD low, then high with IRQ_HPD. */
  {
    unsigned before = d.changes;
    uint32_t o[2] = { 0xFF018106u, 0x1Au };       /* Attention, object 1, request */
    source_sends(15, 2, o, -1);
    run_ms(10);
    d = dp_now();
    CHECK(d.hpd == 0 && d.changes == before + 1, "Attention HPD low: hpd %u changes %u", d.hpd,
          d.changes - before);
    o[1] = 0x1Au | (1u << 7) | (1u << 8);
    source_sends(15, 2, o, -1);
    run_ms(10);
    d = dp_now();
    CHECK(d.hpd == 1 && d.irq_hpd == 1, "Attention HPD high + IRQ: hpd %u irq %u", d.hpd,
          d.irq_hpd);
    /* An exit request: Exit Mode sent, DP gone. */
    o[1] = 0x1Au | (1u << 6);
    source_sends(15, 2, o, -1);
    run_ms(10);
    d = dp_now();
    CHECK(f.p.seen[5] == 1 && d.state == USBPD_DP_NONE && d.pin == 0 && d.hpd == 0,
          "exit request: Exit Mode %u state %u", f.p.seen[5], d.state);
  }
  usbpd_detach();
  d = dp_now();
  CHECK(d.state == USBPD_DP_OFF, "detach: DP state %u", d.state);
}

/* A dock that swaps itself: we accept, and send no DR_Swap of our own. */
static void test_dp_dock_swaps(void)
{
  usbpd_dp_t d;

  dock();
  contract_now();
  source_sends(9, 0, NULL, -1);          /* DR_Swap from the dock */
  run_answer();
  CHECK(f.sent_type == 3, "DR_Swap from the partner: answered %u", f.sent_type);
  CHECK((f.reg[0x03] & 0x10) != 0, "DR_Swap accepted but not DFP: &%02X", f.reg[0x03]);
  run_ms(300);
  d = dp_now();
  CHECK(f.p.dr_swaps == 0 && d.state == USBPD_DP_CONFIGURED && d.pin == 'D',
        "dock that swaps: our DR_Swaps %u, state %u", f.p.dr_swaps, d.state);
  /* A second DR_Swap now we are the DFP: Reject. */
  source_sends(9, 0, NULL, -1);
  run_answer();
  CHECK(f.sent_type == 4 && (f.reg[0x03] & 0x10) != 0, "DR_Swap as DFP: answered %u",
        f.sent_type);

  /* Our DR_Swap refused. */
  dock();
  f.p.dr_accept = false;
  contract_now();
  run_ms(400);
  d = dp_now();
  CHECK(f.p.dr_swaps == 1 && d.state == USBPD_DP_NONE && (f.reg[0x03] & 0x10) == 0 &&
        f.p.seen[1] == 0, "DR_Swap refused: swaps %u state %u", f.p.dr_swaps, d.state);
}

/* A plain charger (no Dual-Role Data): exactly what happened before. */
static void test_dp_charger(void)
{
  char line[600];
  usbpd_dp_t d;

  fresh();
  f.p.on = true;
  contract_now();
  {
    unsigned before = f.sent;
    run_ms(2000);
    CHECK(f.sent == before && f.p.dr_swaps == 0 && f.p.seen[1] == 0,
          "charger: sent %u more (DR_Swaps %u)", f.sent - before, f.p.dr_swaps);
  }
  d = dp_now();
  CHECK(d.state == USBPD_DP_OFF, "charger: DP state %u", d.state);
  usbpd_describe(line, sizeof line);
  CHECK(strstr(line, "DisplayPort") == NULL, "charger: describe mentions DP: %s", line);
}

/* An unpowered USB-C to HDMI adaptor: we are the source; it is a plug
 * whose assignments are in bits 15-8 (C only). */
static void adaptor_vconn(unsigned pin, bool vconn)
{
  usbpd_detach();
  memset(&f, 0, sizeof f);
  f.vconn = vconn;
  f.ack = true;
  f.now = 1000000;
  f.reg[0x06] = 0x24;
  f.p.on = true;
  f.p.sink = true;
  f.p.req_pos = 1;
  f.p.req_ma = 900;
  f.p.modal = true;
  f.p.vid = 0x2109;
  f.p.svids[0] = 0xFF01;
  f.p.nsvids = 1;
  f.p.modes[0] = CAP_UFP_D(PINC, false) | ((uint32_t)PINE << 16);   /* E as a DFP_D: not ours */
  f.p.nmodes = 1;
  f.p.status = 0x1Au | (1u << 7);
  CHECK(usbpd_attach_source(pin), "attach as source");
}

static void adaptor(unsigned pin)
{
  adaptor_vconn(pin, false);
}

static void test_dp_adaptor(void)
{
  char line[600];
  usbpd_dp_t d;
  unsigned mv, ma;

  adaptor(1);
  CHECK((f.reg[0x03] & 0x90) == 0x90 && (f.reg[0x02] & 0xC4) == 0xC4,
        "source: Switches1 &%02X Switches0 &%02X", f.reg[0x03], f.reg[0x02]);
  run_ms(200);
  CHECK(f.p.src_caps == 1 && f.p.src_pdo == ((1u << 26) | (100u << 10) | 140u),
        "source: capabilities %u, PDO &%08X", f.p.src_caps, (unsigned)f.p.src_pdo);
  CHECK(f.p.accepts == 1 && f.p.ps_rdys == 1, "source: Accept %u PS_RDY %u", f.p.accepts,
        f.p.ps_rdys);
  usbpd_contract(&mv, &ma);
  CHECK(mv == 5000 && ma == 900, "source: contract %u %u", mv, ma);
  run_ms(200);
  d = dp_now();
  CHECK(f.p.dr_swaps == 0 && d.state == USBPD_DP_CONFIGURED && d.pin == 'C' && d.lanes == 4 &&
        d.flip == 0 && d.hpd == 1, "adaptor: swaps %u state %u pin %c lanes %u",
        f.p.dr_swaps, d.state, d.pin ? (char)d.pin : '-', d.lanes);
  CHECK(f.p.conf == ((PINC << 8) | (1u << 2) | 2u), "adaptor: Configure &%08X",
        (unsigned)f.p.conf);
  usbpd_describe(line, sizeof line);
  CHECK(strncmp(line, "USB PD contract: we give 5.00 V at 0.90 A", 41) == 0 &&
        strstr(line, "pin assignment C, 4 lanes") != NULL, "adaptor: describe: %s", line);

  /* Upside down: flip. */
  adaptor(2);
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_CONFIGURED && d.flip == 1, "flipped: state %u flip %u", d.state,
        d.flip);

  /* Too much asked for: Reject, no contract. */
  adaptor(1);
  f.p.req_ma = 1500;
  run_ms(300);
  usbpd_contract(&mv, &ma);
  CHECK(f.p.rejects >= 1 && mv == 0 && f.p.seen[1] == 0, "1.5 A asked: rejects %u contract %u",
        f.p.rejects, mv);

  /* Not PD at all (a USB stick in an adaptor): 50 offers, then quiet. */
  adaptor(1);
  f.ack = false;
  run_ms(10000);
  CHECK(f.p.src_caps == 0 && f.sent == 50, "not PD: %u offers", f.sent);
  {
    unsigned before = f.sent;
    run_ms(5000);
    CHECK(f.sent == before, "not PD: still offering");
  }
  usbpd_contract(&mv, &ma);
  CHECK(mv == 0 && dp_now().state == USBPD_DP_OFF, "not PD: contract %u", mv);
  CHECK(!usbpd_on() && (f.reg[0x02] & 0xC3) == 0xC0 && usbpd_service() == 100000,
        "not PD: PD still on, or Rp gone (Switches0 &%02X)", f.reg[0x02]);
}

/* What goes wrong on the way. */
static void test_dp_failures(void)
{
  usbpd_dp_t d;
  char line[600];

  /* No DisplayPort SVID. */
  adaptor(1);
  f.p.svids[0] = 0x1234;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && f.p.seen[3] == 0 && strstr(d.why, "not DisplayPort"),
        "no &FF01: state %u why %s", d.state, d.why);
  /* Not modal. */
  adaptor(1);
  f.p.modal = false;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && f.p.seen[2] == 0, "not modal: state %u", d.state);
  /* NAK to Discover Identity. */
  adaptor(1);
  f.p.nak_cmd = 1;
  run_ms(400);
  CHECK(dp_now().state == USBPD_DP_NONE && f.p.seen[2] == 0, "Identity NAK");
  /* NAK to Enter Mode. */
  adaptor(1);
  f.p.nak_cmd = 4;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && f.p.seen[16] == 0 && d.pin == 0, "Enter NAK: state %u",
        d.state);
  /* BUSY twice, then fine; four times, given up. */
  adaptor(1);
  f.p.busy_cmd = 3;
  f.p.busy_n = 2;
  for (unsigned guard = 0; guard < 400 && f.p.seen[3] == 0; guard++)
    run_ms(1);
  run_ms(30);
  CHECK(f.p.seen[3] == 1, "BUSY: asked again too soon (%u)", f.p.seen[3]);
  run_ms(400);
  CHECK(dp_now().state == USBPD_DP_CONFIGURED && f.p.seen[3] == 3, "BUSY x2: state %u asks %u",
        dp_now().state, f.p.seen[3]);
  adaptor(1);
  f.p.busy_cmd = 3;
  f.p.busy_n = 9;
  run_ms(800);
  CHECK(dp_now().state == USBPD_DP_NONE && f.p.seen[3] == 4, "BUSY x4: state %u asks %u",
        dp_now().state, f.p.seen[3]);
  /* No answer to Discover SVIDs. */
  adaptor(1);
  f.p.silent_cmd = 2;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && strstr(d.why, "no answer to Discover SVIDs"),
        "silent: %s", d.why);
  /* No GoodCRC for Discover Identity (an adaptor wanting VCONN). */
  adaptor(1);
  f.p.unack_cmd = 1;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && strstr(d.why, "VCONN"), "unacknowledged: %s", d.why);
  /* No usable mode: a DFP_D only, or pin assignment A/B only. */
  adaptor(1);
  f.p.modes[0] = ((uint32_t)PINC << 8) | 2u;                 /* DFP_D capable only */
  f.p.modes[1] = CAP_UFP_D(1u | 2u, true);                   /* A and B only */
  f.p.nmodes = 2;
  run_ms(400);
  CHECK(dp_now().state == USBPD_DP_NONE && f.p.seen[4] == 0, "no usable mode");
  /* The second mode is the usable one: its object position is entered. */
  adaptor(1);
  f.p.modes[0] = ((uint32_t)PINC << 8) | 2u;
  f.p.modes[1] = CAP_UFP_D(PINC | PINE, true);
  f.p.nmodes = 2;
  run_ms(400);
  d = dp_now();
  CHECK(d.state == USBPD_DP_CONFIGURED && d.pin == 'C' && d.caps == f.p.modes[1],
        "second mode: state %u pin %c", d.state, d.pin ? (char)d.pin : '-');
  /* More than twelve SVIDs, DP in the second batch. */
  adaptor(1);
  for (unsigned k = 0; k < 13; k++)
    f.p.svids[k] = (uint16_t)(0x1000 + k);
  f.p.svids[13] = 0xFF01;
  f.p.nsvids = 14;
  run_ms(400);
  CHECK(f.p.svid_asks == 2 && dp_now().state == USBPD_DP_CONFIGURED, "14 SVIDs: asks %u state %u",
        f.p.svid_asks, dp_now().state);
  /* A Hard Reset ends it, and it starts again after the new contract. */
  {
    unsigned before = dp_now().changes;
    f.reg[0x3E] |= 0x01;
    run_ms(5);
    d = dp_now();
    CHECK(d.state == USBPD_DP_OFF && d.changes > before && (f.reg[0x03] & 0x90) == 0x90,
          "Hard Reset: state %u Switches1 &%02X", d.state, f.reg[0x03]);
    memset(f.p.seen, 0, sizeof f.p.seen);
    f.p.svid_asks = 0;
    run_ms(600);
    CHECK(dp_now().state == USBPD_DP_CONFIGURED, "after Hard Reset: state %u", dp_now().state);
  }
  usbpd_describe(line, sizeof line);
  CHECK(strstr(line, "USB-C DisplayPort: pin assignment C") != NULL, "describe: %s", line);
}

/* 07/12/2026, the Samsung monitor: the FUSB302 refused the FIFO write of
 * Discover SVIDs right after the Identity ACK.  Refused five times (one
 * send's three tries, then two of dp_send's again): discovery goes on.
 * Refused for ever: it ends, naming the step and the I2C status. */
static void test_dp_fifo_refused(void)
{
  usbpd_dp_t d;

  dock();
  f.refuse_fifo = 5;
  f.refuse_after_ident = true;
  contract_now();
  run_ms(500);
  d = dp_now();
  CHECK(d.state == USBPD_DP_CONFIGURED && f.p.seen[2] == 1 && f.refuse_fifo == 0,
        "FIFO refused 5: state %u SVIDs %u left %u (%s)", d.state, f.p.seen[2], f.refuse_fifo, d.why);
  usbpd_detach();

  dock();
  f.refuse_fifo = 1000;
  f.refuse_after_ident = true;
  contract_now();
  run_ms(500);
  d = dp_now();
  CHECK(d.state == USBPD_DP_NONE && strstr(d.why, "Discover SVIDs") != NULL &&
        strstr(d.why, "no ACK") != NULL, "FIFO refused always: state %u why %s", d.state, d.why);
  CHECK(mv_now() == 5000, "FIFO refused always: contract kept");
  usbpd_detach();
  f.refuse_fifo = 0;
  f.refuse_after_ident = false;
}

/* 07/12/2026, tusbc: as the source with c.typec supplying VCONN (Ra on the
 * other pin): Rp on our pin only and VCONN on the other in every Switches0
 * PD writes; a partner that never acknowledges is said with VCONN; and
 * VCONN_Swap as Linux's tcpm takes it. */
static void test_vconn(void)
{
  usbpd_dp_t d;
  unsigned   mv, ma;

  adaptor_vconn(1, true);
  CHECK(f.reg[0x02] == (0x40 | 0x20 | 0x04), "vconn: Switches0 &%02X", f.reg[0x02]);
  CHECK(strstr(lastlog, "VCONN on CC2") != NULL, "vconn: said %s", lastlog);
  run_ms(400);
  d = dp_now();
  usbpd_contract(&mv, &ma);
  CHECK(mv == 5000 && d.state == USBPD_DP_CONFIGURED && f.vconn,
        "vconn: contract %u, DP state %u, VCONN %d", mv, d.state, f.vconn);
  CHECK(f.reg[0x02] == (0x40 | 0x20 | 0x04), "vconn: Switches0 moved: &%02X", f.reg[0x02]);

  /* VCONN_Swap while we supply it: Accept, ours stays until its PS_RDY. */
  {
    unsigned acc = f.p.accepts;
    source_sends(11, 0, NULL, -1);
    run_ms(20);
    CHECK(f.p.accepts == acc + 1 && f.vconn, "vconn swap: Accept %u, VCONN %d",
          f.p.accepts - acc, f.vconn);
    source_sends(6, 0, NULL, -1);
    run_ms(5);
    CHECK(!f.vconn && f.vconn_offs == 1, "vconn swap: ours still on after its PS_RDY");
  }
  /* And back: Accept, ours on, then our PS_RDY (not from inside the drain). */
  {
    unsigned acc = f.p.accepts, rdy = f.p.ps_rdys;
    source_sends(11, 0, NULL, -1);
    run_ms(1);
    CHECK(f.p.accepts == acc + 1 && f.p.ps_rdys == rdy && !f.vconn,
          "vconn swap back: PS_RDY with the Accept");
    run_ms(20);
    CHECK(f.vconn && f.p.ps_rdys == rdy + 1, "vconn swap back: VCONN %d PS_RDY %u", f.vconn,
          f.p.ps_rdys - rdy);
  }
  /* While we supply it, no PS_RDY: ours stays on. */
  source_sends(11, 0, NULL, -1);
  run_ms(300);
  CHECK(f.vconn && strstr(lastlog, "stays on") != NULL, "vconn swap, no PS_RDY: %s", lastlog);
  CHECK(dp_now().state == USBPD_DP_CONFIGURED, "vconn swap: DP lost");

  /* A Hard Reset after the partner took VCONN: ours back on. */
  source_sends(11, 0, NULL, -1);
  run_ms(5);
  source_sends(6, 0, NULL, -1);
  run_ms(5);
  CHECK(!f.vconn, "vconn: swap before the Hard Reset");
  f.reg[0x3E] |= 0x01;
  run_ms(5);
  CHECK(f.vconn, "vconn: not back after a Hard Reset");

  /* During discovery: Wait, as tcpm under PD 2.0. */
  adaptor_vconn(1, true);
  f.p.silent_cmd = 2;
  for (unsigned guard = 0; guard < 400 && f.p.seen[2] == 0; guard++)
    run_ms(1);
  source_sends(11, 0, NULL, -1);
  run_ms(3);
  CHECK(f.p.waits == 1 && f.vconn, "vconn swap in discovery: Wait %u VCONN %d", f.p.waits,
        f.vconn);

  /* Detach with VCONN: PD's Switches0 keeps it (c.typec takes it off). */
  usbpd_detach();
  CHECK(f.reg[0x02] == (0x40 | 0x20), "vconn: detach Switches0 &%02X", f.reg[0x02]);

  /* Not PD (no GoodCRC): 50 offers, said with VCONN, VCONN kept. */
  adaptor_vconn(2, true);
  CHECK(f.reg[0x02] == (0x80 | 0x10 | 0x08), "vconn CC2: Switches0 &%02X", f.reg[0x02]);
  f.ack = false;
  run_ms(10000);
  CHECK(f.sent == 50 && !usbpd_on() && strstr(nonelog, "with VCONN on") != NULL,
        "vconn, not PD: %u offers, said %s", f.sent, nonelog);
  CHECK(f.reg[0x02] == (0x80 | 0x10) && f.vconn, "vconn, not PD: Switches0 &%02X", f.reg[0x02]);
  adaptor(1);
  f.ack = false;
  nonelog[0] = 0;
  run_ms(10000);
  CHECK(strstr(nonelog, "no VCONN") != NULL, "not PD, no VCONN: said %s", nonelog);

  /* As the sink, a VCONN_Swap is refused: VCONN stays the source's. */
  fresh();
  send_caps();
  run_answer();
  source_sends(3, 0, NULL, -1);
  source_sends(6, 0, NULL, -1);
  run_ms(10);
  {
    unsigned before = f.sent;
    source_sends(11, 0, NULL, -1);
    run_ms(5);
    CHECK(f.sent == before + 1 && f.sent_type == 4 && f.vconn_ons == 0,
          "sink: VCONN_Swap not rejected (type %u)", f.sent_type);
  }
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
  test_dp_dock();
  test_dp_dock_swaps();
  test_dp_charger();
  test_dp_adaptor();
  test_dp_failures();
  test_dp_fifo_refused();
  test_vconn();
  printf("pdtest: %u checks, %u failures\n", checks, failures);
  return failures != 0;
}
