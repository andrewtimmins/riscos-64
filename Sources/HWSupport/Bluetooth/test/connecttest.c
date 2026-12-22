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

/* Bluetooth_Connect and Bluetooth_Disconnect (c.connect, 22/12/2026)
 * through their SWI entries, against a scripted link and profiles: what
 * each step calls, what the job says, the hold Disconnect leaves, and
 * that nothing touches the stored keys. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define kernel_h
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
typedef struct { long r[10]; } _kernel_swi_regs;

#include "../c/connect"

static int failures, checks;
#define CHECK(c_)                                                                  \
  do {                                                                             \
    checks++;                                                                      \
    if (!(c_)) {                                                                   \
      failures++;                                                                  \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c_);                         \
    }                                                                              \
  } while (0)

/* --- the stack under c.connect -------------------------------------------- */

bcm_info_t      bcm;
static uint64_t now_us;
static paired_t paired;
static bool     have_paired;
static lebond_t bond;
static bool     have_bond;
static conn_t   link_;
static bool     have_link;
static leconn_t le_link;
static bool     have_le;
static int      secure_calls, connect_calls, disconnect_calls, hid_opens, hid_closes, a2dp_opens,
                hfp_closes, stream_closes, le_connects, le_disconnects, keys_touched;
static unsigned kinds, channels;
static int      avdtp;
static bool     pan_chosen, pan_is_up;

void bt_log(const char *f, ...) { (void)f; }
void bt_wake(void) {}
uint64_t bt_now_us(void) { return now_us; }
void bt_addr_text(const bdaddr_t *a, char out[BDADDR_TEXT])
{
  snprintf(out, BDADDR_TEXT, "%02X:%02X:%02X:%02X:%02X:%02X", a->b[5], a->b[4], a->b[3], a->b[2], a->b[1], a->b[0]);
}
bool bt_addr_equal(const bdaddr_t *a, const bdaddr_t *b) { return memcmp(a->b, b->b, 6) == 0; }

paired_t *store_find(const bdaddr_t *a) { return have_paired && bt_addr_equal(a, &paired.addr) ? &paired : NULL; }
lebond_t *store_le_find(const bdaddr_t *a) { return have_bond && bt_addr_equal(a, &bond.addr) ? &bond : NULL; }

conn_t *conn_by_addr(const bdaddr_t *a)
{
  return have_link && link_.state != CONN_FREE && bt_addr_equal(a, &link_.addr) ? &link_ : NULL;
}
bool conn_connect(const bdaddr_t *a)
{
  connect_calls++;
  memset(&link_, 0, sizeof link_);
  link_.addr = *a;
  link_.state = CONN_CONNECTING;
  link_.outgoing = true;
  have_link = true;
  return true;
}
void conn_secure(conn_t *c) { (void)c; secure_calls++; }
void conn_disconnect(conn_t *c) { if (c->state == CONN_UP) c->state = CONN_CLOSING, disconnect_calls++; }

unsigned hid_kinds(const bdaddr_t *a) { (void)a; return kinds; }
bool hid_open(conn_t *c) { (void)c; hid_opens++; return true; }
void hid_close(const bdaddr_t *a) { (void)a; hid_closes++; }
int  avdtp_state(const bdaddr_t *a) { (void)a; return avdtp; }
bool a2dp_connect(conn_t *c) { (void)c; a2dp_opens++; avdtp = AVDTP_CONNECTING; return true; }
void avdtp_stream_close(const bdaddr_t *a) { (void)a; stream_closes++; }
hfp_link_t *hfp_index(unsigned i) { (void)i; return NULL; }
bool hfp_connect_headset(conn_t *c) { (void)c; return false; }
bool hfp_connect_phone(conn_t *c) { (void)c; return false; }
void hfp_disconnect(const bdaddr_t *a) { (void)a; hfp_closes++; }
bool pan_connect_now(const bdaddr_t *a) { (void)a; return pan_chosen; }
bool pan_up(const bdaddr_t *a) { (void)a; return pan_is_up; }
void pan_drop(const bdaddr_t *a) { (void)a; }
unsigned l2cap_channels(const conn_t *c) { (void)c; return channels; }
leconn_t *le_by_addr(const bdaddr_t *a) { (void)a; return have_le ? &le_link : NULL; }
bool le_connect_as(const leaddr_t *a, const leaddr_t *i) { (void)a; (void)i; le_connects++; return true; }
void le_disconnect(leconn_t *c, uint8_t r) { (void)c; (void)r; le_disconnects++; }
static int le_row;
int  hog_row_state(const bdaddr_t *a) { (void)a; return le_row; }
bool hog_bond_lost(const bdaddr_t *a) { (void)a; return false; }

/* --- helpers -------------------------------------------------------------- */

static const bdaddr_t dev = { { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 } };

static void reset(void)
{
  memset(&job, 0, sizeof job);
  memset(held, 0, sizeof held);
  memset(&link_, 0, sizeof link_);
  have_link = have_le = have_bond = false;
  have_paired = true;
  memset(&paired, 0, sizeof paired);
  paired.used = true;
  paired.addr = dev;
  memset(paired.key, 0x5A, 16);
  secure_calls = connect_calls = disconnect_calls = hid_opens = hid_closes = a2dp_opens = hfp_closes =
    stream_closes = le_connects = le_disconnects = keys_touched = 0;
  kinds = channels = 0;
  avdtp = AVDTP_IDLE;
  pan_chosen = pan_is_up = false;
  le_row = ROW_IDLE;
  bcm.state = BT_READY;
  now_us = 1000000u;
}

static _kernel_oserror *swi_connect(const bdaddr_t *a)
{
  _kernel_swi_regs r;
  memset(&r, 0, sizeof r);
  r.r[0] = 0;
  r.r[1] = (long)(uintptr_t)a->b;
  return connect_swi(&r);
}

static _kernel_oserror *swi_disconnect(const bdaddr_t *a)
{
  _kernel_swi_regs r;
  memset(&r, 0, sizeof r);
  r.r[1] = (long)(uintptr_t)a->b;
  return disconnect_swi(&r);
}

/* Bluetooth_Connect 1: the job's state, and its words in m. */
static long read_job(char *m, size_t n, long *kind)
{
  _kernel_swi_regs r;
  memset(&r, 0, sizeof r);
  r.r[0] = 1;
  (void)connect_swi(&r);
  snprintf(m, n, "%s", (const char *)(uintptr_t)r.r[2]);
  if (kind != NULL)
    *kind = r.r[3];
  return r.r[0];
}

static void link_up(void)
{
  link_.state = CONN_UP;
  link_.handle = 0x40;
  connect_link_up(&link_);
}

/* --- tests ---------------------------------------------------------------- */

static void test_keyboard(void)
{
  char m[96];
  long kind = -1;

  reset();
  paired.cod[1] = 5;                        /* peripheral: a keyboard */
  paired.cod[0] = 0x40;
  CHECK(swi_connect(&dev) == NULL);
  CHECK(connect_calls == 1);
  CHECK(read_job(m, sizeof m, &kind) == JOB_RUNNING && strcmp(m, "connecting") == 0 && kind == 0);
  link_up();
  CHECK(secure_calls == 1);
  CHECK(read_job(m, sizeof m, NULL) == JOB_RUNNING && strcmp(m, "securing the link") == 0);
  link_.encrypted = true;
  connect_secured(&link_, true);
  CHECK(hid_opens == 1 && a2dp_opens == 0);
  CHECK(read_job(m, sizeof m, NULL) == JOB_RUNNING && strstr(m, "keyboard") != NULL);
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_RUNNING);
  kinds = 0x10;                             /* its reports */
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_DONE && strcmp(m, "connected") == 0);
  CHECK(memcmp(paired.key, "\x5A\x5A\x5A\x5A", 4) == 0);
}

static void test_headphones(void)
{
  char m[96];

  reset();
  paired.cod[1] = 4;                        /* audio/video */
  paired.hid = HID_A2DP_SINK;
  CHECK(swi_connect(&dev) == NULL);
  link_up();
  connect_secured(&link_, true);
  CHECK(a2dp_opens == 1 && hid_opens == 0);
  CHECK(strcmp(job.message, "connecting its audio") == 0);
  avdtp = AVDTP_OPEN;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_DONE);
}

static void test_page_timeout(void)
{
  char m[96];

  reset();
  CHECK(swi_connect(&dev) == NULL);
  link_.state = CONN_FREE;                  /* as c.conn frees it */
  connect_link_failed(&dev, 0x04);
  CHECK(read_job(m, sizeof m, NULL) == JOB_FAILED && strstr(m, "switched on and in range") != NULL);
}

static void test_key_lost(void)
{
  char m[96];

  reset();
  paired.cod[1] = 5;
  CHECK(swi_connect(&dev) == NULL);
  link_up();
  connect_secured(&link_, false);
  CHECK(read_job(m, sizeof m, NULL) == JOB_FAILED && strstr(m, "pair it again") != NULL);
  CHECK(disconnect_calls == 1);
  CHECK(have_paired);                       /* the key is kept: Forget removes it */
}

static void test_nothing_offered(void)
{
  char m[96];

  reset();
  paired.cod[1] = 1;                        /* a computer: nothing this side uses */
  CHECK(swi_connect(&dev) == NULL);
  link_up();
  connect_secured(&link_, true);
  CHECK(read_job(m, sizeof m, NULL) == JOB_FAILED && strstr(m, "offers nothing") != NULL);
}

static void test_profile_timeout(void)
{
  char m[96];

  reset();
  paired.cod[1] = 5;
  CHECK(swi_connect(&dev) == NULL);
  link_up();
  connect_secured(&link_, true);
  now_us += PROFILES_TIMEOUT_US + 1;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_FAILED && strstr(m, "did not open") != NULL);
  CHECK(disconnect_calls == 1);
}

static void test_errors(void)
{
  bdaddr_t         other = { { 9, 9, 9, 9, 9, 9 } };
  _kernel_swi_regs r;

  reset();
  CHECK(swi_connect(&other) != NULL);       /* not paired */
  bcm.state = BT_OFF;
  CHECK(swi_connect(&dev) != NULL);
  bcm.state = BT_READY;
  memset(&r, 0, sizeof r);
  r.r[0] = 4;
  CHECK(connect_swi(&r) != NULL);           /* reserved flags */
  r.r[0] = 1;
  CHECK(disconnect_swi(&r) != NULL);
  CHECK(job.state == JOB_NONE);
}

static void test_disconnect(void)
{
  char m[96];
  long kind = 0;

  reset();
  paired.cod[1] = 5;
  CHECK(swi_connect(&dev) == NULL);
  link_up();
  connect_secured(&link_, true);
  kinds = 0x10;
  connect_after_pump();
  CHECK(job.state == JOB_DONE);

  channels = 2;
  CHECK(swi_disconnect(&dev) == NULL);
  CHECK(hid_closes == 1 && hfp_closes == 1);
  CHECK(read_job(m, sizeof m, &kind) == JOB_RUNNING && kind == 1 && strcmp(m, "disconnecting") == 0);
  CHECK(connect_held(&dev));
  connect_after_pump();
  CHECK(disconnect_calls == 0);             /* its channels first */
  channels = 0;
  connect_after_pump();
  CHECK(disconnect_calls == 1);             /* then the link */
  link_.state = CONN_FREE;
  connect_link_gone(&link_, 0x16);
  CHECK(read_job(m, sizeof m, NULL) == JOB_DONE && strcmp(m, "disconnected") == 0);
  CHECK(have_paired && paired.key[0] == 0x5A);
  CHECK(connect_held(&dev));

  /* the grace: a channel that does not close is not waited for */
  reset();
  link_.addr = dev;
  link_.state = CONN_UP;
  have_link = true;
  channels = 1;
  CHECK(swi_disconnect(&dev) == NULL);
  now_us += CLOSE_GRACE_US + 1;
  connect_after_pump();
  CHECK(disconnect_calls == 1);

  /* Connect lifts the hold; the device connecting itself does too */
  reset();
  CHECK(swi_disconnect(&dev) == NULL);
  CHECK(job.state == JOB_DONE && connect_held(&dev));
  CHECK(swi_connect(&dev) == NULL);
  CHECK(!connect_held(&dev));
  reset();
  CHECK(swi_disconnect(&dev) == NULL);
  memset(&link_, 0, sizeof link_);
  link_.addr = dev;
  link_.state = CONN_UP;
  link_.outgoing = false;
  have_link = true;
  connect_link_up(&link_);
  CHECK(!connect_held(&dev));
}

static void test_le(void)
{
  char m[96];

  reset();
  have_paired = false;
  have_bond = true;
  bond.used = true;
  bond.addr = dev;
  bond.addr_type = LE_ADDR_PUBLIC;
  CHECK(swi_connect(&dev) == NULL);
  CHECK(le_connects == 1);
  le_row = ROW_PAIRING;
  have_le = true;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_RUNNING);
  le_row = ROW_READY;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_DONE);
  CHECK(swi_disconnect(&dev) == NULL);
  CHECK(le_disconnects == 1 && connect_held(&dev));
  have_le = false;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_DONE && strcmp(m, "disconnected") == 0);

  /* a device known only by its private addresses: waited for */
  reset();
  have_paired = false;
  have_bond = true;
  bond.addr = dev;
  bond.addr_type = 1;
  bond.has_irk = true;
  CHECK(swi_connect(&dev) == NULL);
  CHECK(le_connects == 0 && strstr(job.message, "press a key") != NULL);
  now_us += LINK_TIMEOUT_US + 1;
  connect_after_pump();
  CHECK(read_job(m, sizeof m, NULL) == JOB_FAILED);
}

int main(void)
{
  test_keyboard();
  test_headphones();
  test_page_timeout();
  test_key_lost();
  test_nothing_offered();
  test_profile_timeout();
  test_errors();
  test_disconnect();
  test_le();
  printf("connecttest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
