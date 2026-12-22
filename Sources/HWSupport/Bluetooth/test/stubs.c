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

/* The OS under the host tests: the log to stdout, a clock that moves
 * when told, locks that do nothing (one thread), and HCI's sending
 * recorded for the tests to look at. */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "bt.h"
#include "conn.h"
#include "hci.h"
#include "input.h"
#include "pair.h"
#include "store.h"
#include "bcm.h"
#include "le.h"

void    *bt_pw;
uint64_t fake_now;
int      quiet = 1;

uint8_t  sent[64][1100];
size_t   sent_len[64];
unsigned sent_count;

void bt_log(const char *f, ...) { va_list ap; if (quiet) return; va_start(ap, f); vprintf(f, ap); va_end(ap); putchar('\n'); }
void bt_say(const char *f, ...) { (void)f; }
uint64_t bt_now_us(void) { return fake_now; }
void bt_sleep_us(uint64_t us) { fake_now += us; }
void bt_lock(bt_lock_t *l) { (void)l; }
bool bt_trylock(bt_lock_t *l) { (void)l; return true; }
void bt_unlock(bt_lock_t *l) { (void)l; }
void bt_wake(void) {}
/* c.connect's hold (connecttest.c tests it): nothing is held here. */
bool connect_held(const bdaddr_t *a) { (void)a; return false; }

void bt_addr_text(const bdaddr_t *a, char out[BDADDR_TEXT])
{
  snprintf(out, BDADDR_TEXT, "%02X:%02X:%02X:%02X:%02X:%02X", a->b[5], a->b[4], a->b[3], a->b[2], a->b[1], a->b[0]);
}
bool bt_addr_equal(const bdaddr_t *a, const bdaddr_t *b) { return memcmp(a->b, b->b, 6) == 0; }
/* As c.os's. */
static int hexdigit(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
bool bt_addr_parse(const char *s, bdaddr_t *a)
{
  for (int i = 5; i >= 0; i--) {
    int h = hexdigit((unsigned char)s[0]), l = h < 0 ? -1 : hexdigit((unsigned char)s[1]);
    if (h < 0 || l < 0)
      return false;
    a->b[i] = (uint8_t)(h << 4 | l);
    s += 2;
    if (i > 0 && (*s == ':' || *s == '-'))
      s++;
  }
  return *s <= ' ';
}

bool hci_acl(uint16_t handle, unsigned flags, const uint8_t *p, size_t n)
{
  if (flags == 1 && sent_count > 0) {       /* a continuing fragment: onto the frame before */
    if (sent_len[sent_count - 1] + n <= 1100) {
      memcpy(sent[sent_count - 1] + sent_len[sent_count - 1], p, n);
      sent_len[sent_count - 1] += n;
    }
    return true;
  }
  if (sent_count < 64) {
    sent[sent_count][0] = (uint8_t)handle; sent[sent_count][1] = (uint8_t)(handle >> 8 | flags << 4);
    memcpy(sent[sent_count] + 2, p, n);
    sent_len[sent_count++] = n + 2;
  }
  return true;
}
uint16_t cmds[64]; uint8_t cmd_params[64][64]; size_t cmd_lens[64]; unsigned cmd_count;
bool hci_cmd(uint16_t opcode, const void *params, size_t n)
{
  if (cmd_count < 64) {
    cmds[cmd_count] = opcode;
    cmd_lens[cmd_count] = n > 64 ? 64 : n;
    if (n != 0) memcpy(cmd_params[cmd_count], params, n > 64 ? 64 : n);
    cmd_count++;
  }
  return true;
}
/* Answers for the LE setup and LE Rand (a counter, not random: the tests
 * only need bytes that differ). */
static unsigned rand_counter;
int hci_cmd_sync(uint16_t opcode, const void *params, size_t n, uint8_t *reply, size_t most, size_t *got, unsigned t)
{
  (void)t;
  hci_cmd(opcode, params, n);
  if (got) *got = 0;
  if (opcode == 0x2018 && reply != NULL && most >= 9) {       /* LE Rand */
    reply[0] = 0;
    for (unsigned i = 1; i < 9; i++) reply[i] = (uint8_t)(0x31 * ++rand_counter + 7);
    if (got) *got = 9;
  } else if (opcode == 0x2002 && reply != NULL && most >= 4) { /* LE Read Buffer Size */
    reply[0] = 0; reply[1] = 0x1B; reply[2] = 0; reply[3] = 8;
    if (got) *got = 4;
  } else if (opcode == 0x2003 && reply != NULL && most >= 9) { /* LE Read Local Supported Features */
    memset(reply, 0, 9); reply[1] = 0x03; reply[2] = 0x01;      /* encryption, conn param req; secure connections */
    if (got) *got = 9;
  }
  return 0;
}
/* The last command with this opcode, or -1. */
int cmd_find(uint16_t opcode) { for (int i = (int)cmd_count - 1; i >= 0; i--) if (cmds[i] == opcode) return i; return -1; }

conn_t the_conn = { CONN_UP, { { 1, 2, 3, 4, 5, 6 } }, 0x0B, true, true, true, false, { 0xC0, 0x05, 0x00 } };
int    conn_present = 1;                    /* whether conn_by_* find the_conn */
conn_t *conn_by_handle(uint16_t h) { return conn_present && h == the_conn.handle ? &the_conn : NULL; }
conn_t *conn_by_addr(const bdaddr_t *a) { return conn_present && bt_addr_equal(a, &the_conn.addr) ? &the_conn : NULL; }
int disconnects;
void conn_disconnect(conn_t *c) { (void)c; disconnects++; }
int secures;
void conn_secure(conn_t *c) { (void)c; secures++; }
int connects;
bool conn_connect(const bdaddr_t *a) { (void)a; connects++; return true; }

bool paired = true;
paired_t the_pair;
paired_t *store_find(const bdaddr_t *a) { return paired && bt_addr_equal(a, &the_conn.addr) ? &the_pair : NULL; }
bool store_forget(const bdaddr_t *a) { (void)a; paired = false; return true; }
void store_note(const bdaddr_t *a, const uint8_t *cod, const char *name) { (void)a; (void)cod; (void)name; }
uint8_t noted_hid = 0xFF;
void store_note_hid(const bdaddr_t *a, uint8_t hid) { (void)a; noted_hid = hid; the_pair.hid = (uint8_t)(hid | HID_KNOWN); }
bool store_loaded(void) { return true; }
bool pair_wanted(const bdaddr_t *a) { (void)a; return false; }
int hid_done_ok = -1;
void pair_hid_done(const bdaddr_t *a, bool ok) { (void)a; hid_done_ok = ok; }

uint8_t  last_kbd[8]; int kbd_reports;
uint8_t  last_mouse[4]; int mouse_reports;
int  bt_keyboard_report(const uint8_t r[8]) { memcpy(last_kbd, r, 8); kbd_reports++; return r[2] == 0x39 ? 2 : -1; }
void bt_keyboard_release(void) {}
void bt_mouse_report(const uint8_t *r, size_t n) { memcpy(last_mouse, r, n > 4 ? 4 : n); mouse_reports++; }
void bt_mouse_release(void) {}
unsigned moved_buttons; int32_t moved_dx, moved_dy, moved_dz; int mouse_moves;
int32_t moved_dw;
void bt_mouse_move(unsigned b, int32_t dx, int32_t dy, int32_t dz, int32_t dw) { moved_buttons = b; moved_dx = dx; moved_dy = dy; moved_dz = dz; moved_dw = dw; mouse_moves++; }
/* The Joystick module (c.os bt_joystick_*): a descriptor with a Game Pad
 * collection (Generic Desktop 5, application) is taken as id 3. */
int joy_adds, joy_reports, joy_removes; uint8_t joy_last[64]; size_t joy_last_len;
unsigned bt_joystick_add(const uint8_t *d, size_t n, const char *name)
{
  (void)name;
  for (size_t i = 0; i + 5 < n; i++)
    if (d[i] == 0x05 && d[i + 1] == 0x01 && d[i + 2] == 0x09 && d[i + 3] == 0x05 && d[i + 4] == 0xA1 && d[i + 5] == 0x01) {
      joy_adds++;
      return 3;
    }
  return 0;
}
void bt_joystick_report(unsigned id, const uint8_t *r, size_t n) { if (id == 3) { joy_reports++; joy_last_len = n < sizeof joy_last ? n : sizeof joy_last; memcpy(joy_last, r, joy_last_len); } }
void bt_joystick_remove(unsigned id) { if (id == 3) joy_removes++; }
uint8_t kept_desc[1024]; size_t kept_len; int desc_keeps;
void store_descriptor_keep(const bdaddr_t *a, const uint8_t *d, size_t n) { (void)a; desc_keeps++; kept_len = d != NULL && n <= sizeof kept_desc ? n : 0; if (kept_len) memcpy(kept_desc, d, n); }
size_t store_descriptor_load(const bdaddr_t *a, uint8_t *d, size_t size) { (void)a; if (kept_len == 0 || kept_len > size) return 0; memcpy(d, kept_desc, kept_len); return kept_len; }
void store_blob_keep(const char *sub, const bdaddr_t *a, const void *d, size_t n) { (void)sub; (void)a; (void)d; (void)n; }
size_t store_blob_load(const char *sub, const bdaddr_t *a, void *d, size_t size) { (void)sub; (void)a; (void)d; (void)size; return 0; }
void hci_le_link_down(uint16_t handle) { (void)handle; }
void hci_le_credits(unsigned *free_now, unsigned *total, unsigned *in_flight, uint16_t handle, uint32_t *returned) { (void)handle; *free_now = *total = *in_flight = 0; *returned = 0; }
void hci_pump(void) {}

/* --- for the LE files ---------------------------------------------------- */
bcm_info_t bcm = { .state = BT_READY, .addr = { { 0xAC, 0x1F, 0x00, 0xC0, 0x45, 0x43 } } };
void hci_set_le_acl_limits(unsigned mtu, unsigned packets) { (void)mtu; (void)packets; }
lebond_t the_bond; bool le_bonded;
lebond_t *store_le_find(const bdaddr_t *a) { return le_bonded && bt_addr_equal(a, &the_bond.addr) ? &the_bond : NULL; }
lebond_t *store_le_index(unsigned i) { return i == 0 && le_bonded ? &the_bond : NULL; }
int bonds_kept;
void store_le_keep(const lebond_t *b) { the_bond = *b; the_bond.used = true; le_bonded = true; bonds_kept++; }
bool store_le_forget(const bdaddr_t *a) { (void)a; le_bonded = false; return true; }
void store_le_note(const bdaddr_t *a, uint8_t hid, uint16_t appearance, const char *name) { (void)a; (void)appearance; (void)name; the_bond.hid = hid; }

/* --- for c.avdtp ---------------------------------------------------------- */
int avdtp_states[16]; unsigned avdtp_nstates;
void a2dp_stream_state(const bdaddr_t *a, int state) { (void)a; if (avdtp_nstates < 16) avdtp_states[avdtp_nstates++] = state; }

unsigned hci_acl_mtu(void) { return 1021u; }
unsigned hci_acl_free(void) { return 8u; }

/* KernelLib h.machname (c.gatt's GAP Device Name). */
void machine_name(char *out, size_t size)
{
  snprintf(out, size, "Pi3B-test");
}
