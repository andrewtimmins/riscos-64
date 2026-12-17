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

/* The HCI core's command queue on the host (c.hci): queued commands go
 * out one at a time as the controller gives credits back, and a command
 * whose Command Complete never comes is sent again once after 2 s, then
 * given up with the credit restored, so that one lost event cannot stop
 * every later command (26/11/2026, tticker: page scan and the LE scan
 * stayed queued and nothing reconnected). */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bcm.h"
#include "bt.h"
#include "h4.h"
#include "hci.h"

static int failures;

#define CHECK(c)                                                                     \
  do {                                                                               \
    if (!(c)) {                                                                      \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                            \
      failures++;                                                                    \
    }                                                                                \
  } while (0)

/* --- what c.hci calls -------------------------------------------------------- */

bcm_info_t bcm;
static uint64_t now_us = 1000000u;
static uint8_t  sent[4096];
static size_t   sent_n;
static uint8_t  incoming[1024];
static size_t   in_n, in_at;
static int      logs;

uint64_t bt_now_us(void) { return now_us; }
void     bt_sleep_us(uint64_t us) { now_us += us; }
void     bt_log(const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  printf("  log: ");
  vprintf(format, ap);
  printf("\n");
  va_end(ap);
  logs++;
}
void bt_say(const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  vprintf(format, ap);
  printf("\n");
  va_end(ap);
}
void bt_hardware(void (*out)(const char *format, ...)) { (void)out; }
void bt_lock(bt_lock_t *l) { l->word = 1; }
bool bt_trylock(bt_lock_t *l)
{
  if (l->word)
    return false;
  l->word = 1;
  return true;
}
void bt_unlock(bt_lock_t *l) { l->word = 0; }

bool uart_send(const uint8_t *p, size_t n, uint64_t timeout_us)
{
  (void)timeout_us;
  memcpy(sent + sent_n, p, n);
  sent_n += n;
  return true;
}
size_t uart_read(uint8_t *p, size_t n)
{
  size_t k = in_n - in_at < n ? in_n - in_at : n;
  memcpy(p, incoming + in_at, k);
  in_at += k;
  return k;
}
/* c.hci sends and reads through c.usbhci's switch: the UART's here. */
bool   xport_send(const uint8_t *p, size_t n, uint64_t timeout_us) { return uart_send(p, n, timeout_us); }
size_t xport_read(uint8_t *p, size_t n) { return uart_read(p, n); }

/* H4 as c.h4 frames it, enough for events: type, code, length, data. */
void h4_reset(void) {}
void h4_feed(const uint8_t *p, size_t n, h4_packet_fn *fn)
{
  size_t i = 0;
  while (i + 3 <= n && p[i] == H4_EVENT) {
    size_t len = p[i + 2];
    fn(H4_EVENT, p + i + 1, len + 2);
    i += 3 + len;
  }
}

void conn_event(uint8_t code, const uint8_t *e, size_t n) { (void)code; (void)e; (void)n; }
void conn_command_done(uint16_t o, int s, const uint8_t *p, size_t n) { (void)o; (void)s; (void)p; (void)n; }
void conn_command_status(uint16_t o, int s) { (void)o; (void)s; }
void conn_after_pump(void) {}
void le_command_status(uint16_t o, uint8_t s) { (void)o; (void)s; }
void le_event(uint8_t s, const uint8_t *e, size_t n) { (void)s; (void)e; (void)n; }
bool le_is_handle(uint16_t h) { (void)h; return false; }
void inquiry_event(uint8_t c, const uint8_t *e, size_t n) { (void)c; (void)e; (void)n; }
void pair_event(uint8_t c, const uint8_t *e, size_t n) { (void)c; (void)e; (void)n; }
void l2cap_acl_in(uint16_t h, unsigned f, const uint8_t *p, size_t n) { (void)h; (void)f; (void)p; (void)n; }
static uint16_t sco_handle_in;
static size_t   sco_len_in;
static uint8_t  sco_first_in;
static unsigned sync_events;
void sco_data_in(uint16_t h, const uint8_t *p, size_t n) { sco_handle_in = h; sco_len_in = n; sco_first_in = n ? p[0] : 0; }
void sco_event(uint8_t c, const uint8_t *e, size_t n) { (void)e; (void)n; if (c == 0x2C || c == 0x2D) sync_events++; }
void sco_command_status(uint16_t o, uint8_t s) { (void)o; (void)s; }

/* --- helpers ------------------------------------------------------------------- */

/* The opcodes sent since the last call, in order. */
static unsigned sent_opcodes(uint16_t *out, unsigned most)
{
  unsigned k = 0;
  size_t   i = 0;
  while (i + 4 <= sent_n && k < most) {
    CHECK(sent[i] == H4_COMMAND);
    out[k++] = (uint16_t)(sent[i + 1] | sent[i + 2] << 8);
    i += 4u + sent[i + 3];
  }
  sent_n = 0;
  return k;
}

static void complete(uint16_t opcode, uint8_t status)
{
  uint8_t e[] = { H4_EVENT, 0x0E, 4, 1, (uint8_t)opcode, (uint8_t)(opcode >> 8), status };
  memcpy(incoming + in_n, e, sizeof e);
  in_n += sizeof e;
}

/* --- the tests ----------------------------------------------------------------- */

static void test_answered(void)
{
  uint16_t op[8];
  uint8_t  scan = 2;

  hci_reset_state();
  bcm.state = BT_READY;
  CHECK(hci_cmd(0x0C1A, &scan, 1));         /* Write Scan Enable */
  CHECK(hci_cmd(0x200B, NULL, 0));          /* then LE Set Scan Parameters */
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x0C1A);  /* one at a time */
  complete(0x0C1A, 0);
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x200B);
  complete(0x200B, 0);
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 0);
}

static void test_lost_answer(void)
{
  uint16_t op[8];
  uint8_t  scan = 2;
  int      before;

  hci_reset_state();
  bcm.state = BT_READY;
  CHECK(hci_cmd(0x0C1A, &scan, 1));
  CHECK(hci_cmd(0x200C, NULL, 0));
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x0C1A);
  /* Its Command Complete is lost: nothing more goes out within 2 s... */
  now_us += 1500000u;
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 0);
  /* ...then it is sent again, once, and said. */
  before = logs;
  now_us += 600000u;
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x0C1A);
  CHECK(logs == before + 1);
  /* Answered this time: the queue moves on. */
  complete(0x0C1A, 0);
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x200C);
  complete(0x200C, 0);
  hci_pump();
}

static void test_never_answered(void)
{
  uint16_t op[8];

  hci_reset_state();
  bcm.state = BT_READY;
  CHECK(hci_cmd(0x0C1A, NULL, 0));
  CHECK(hci_cmd(0x200C, NULL, 0));
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1);
  now_us += 2100000u;
  hci_pump();                               /* sent again */
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x0C1A);
  now_us += 2100000u;
  hci_pump();                               /* given up: the next one goes */
  CHECK(sent_opcodes(op, 8) == 1 && op[0] == 0x200C);
  complete(0x200C, 0);
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 0);
}

static void test_not_while_starting(void)
{
  uint16_t op[8];

  /* During the bring-up its own waits time commands out (c.bcm): a patch
   * command is never sent twice. */
  hci_reset_state();
  bcm.state = BT_STARTING;
  CHECK(hci_cmd(0xFC4C, NULL, 0));
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 1);
  now_us += 5000000u;
  hci_pump();
  CHECK(sent_opcodes(op, 8) == 0);
}

static void test_refusal_said(void)
{
  uint16_t op[8];
  int      before;

  hci_reset_state();
  bcm.state = BT_READY;
  CHECK(hci_cmd(0x200C, NULL, 0));
  hci_pump();
  (void)sent_opcodes(op, 8);
  before = logs;
  complete(0x200C, 0x0C);                   /* Command Disallowed */
  hci_pump();
  CHECK(logs == before + 1);
  hci_info(bt_say);
}

/* SCO: H4 type 3, the handle (packet status in bits 12-13 dropped), a
 * one-byte length (Core Vol 4 Part E 5.4.3); ours framed the same. */
bool packet_for_test(uint8_t type, const uint8_t *p, size_t n);
void event_for_test(const uint8_t *p, size_t n);

static void test_sco(void)
{
  static const uint8_t pkt[] = { 0x41, 0x30, 4, 0xAA, 1, 2, 3 };
  uint8_t ev[19] = { 0x2C, 17 };

  sco_len_in = 0;
  (void)packet_for_test(H4_SCO, pkt, sizeof pkt);
  CHECK(sco_handle_in == 0x041 && sco_len_in == 4 && sco_first_in == 0xAA);
  sync_events = 0;
  event_for_test(ev, sizeof ev);
  CHECK(sync_events == 1);
  sent_n = 0;
  CHECK(hci_sco(0x041, pkt + 3, 4) && sent_n == 8 && sent[0] == H4_SCO && sent[1] == 0x41 && sent[2] == 0x00 &&
        sent[3] == 4 && sent[4] == 0xAA);
  sent_n = 0;
}

int main(void)
{
  test_sco();
  test_answered();
  test_lost_answer();
  test_never_answered();
  test_not_while_starting();
  test_refusal_said();
  if (failures != 0) {
    printf("hcitest: %d failed\n", failures);
    return 1;
  }
  printf("hcitest: all passed\n");
  return 0;
}
