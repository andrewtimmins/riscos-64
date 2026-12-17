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

/* The hands-free tests (voicetest.h): both roles' service level
 * connections against a scripted headset and a scripted phone over a
 * fake RFCOMM, the voice link's commands byte for byte against
 * hci_conn.c's and sco.c's, the fallbacks, mSBC's resynchronisation and
 * OS_SerialOp's mappings. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bcm.h"
#include "conn.h"
#include "hci.h"
#include "hfp.h"
#include "hid.h"
#include "msbc.h"
#include "rfcomm.h"
#include "sbc.h"
#include "sco.h"
#include "spp.h"
#include "store.h"
#include "voice.h"
#include "voicetest.h"

/* --- the stubs -------------------------------------------------------------- */

bcm_info_t bcm;
static uint64_t now_us = 1000000;
void bt_log(const char *f, ...) { (void)f; }
void bt_say(const char *f, ...) { (void)f; }
uint64_t bt_now_us(void) { return now_us; }
void bt_sleep_us(uint64_t us) { now_us += us; }
void bt_lock(bt_lock_t *l) { (void)l; }
void bt_unlock(bt_lock_t *l) { (void)l; }
void bt_wake(void) {}
void bt_addr_text(const bdaddr_t *a, char out[BDADDR_TEXT])
{
  snprintf(out, BDADDR_TEXT, "%02X:%02X:%02X:%02X:%02X:%02X", a->b[5], a->b[4], a->b[3], a->b[2], a->b[1], a->b[0]);
}
bool bt_addr_equal(const bdaddr_t *a, const bdaddr_t *b) { return memcmp(a->b, b->b, 6) == 0; }
void hci_pump(void) {}
/* no USB adapter here (c.usbhci) */
bool usbhci_active(void) { return false; }
void usbhci_sco(bool on, bool transparent) { (void)on; (void)transparent; }

static conn_t   the_conn = { .state = CONN_UP, .addr = { { 1, 2, 3, 4, 5, 6 } }, .handle = 0x0040, .encrypted = true };
conn_t *conn_by_addr(const bdaddr_t *a) { return bt_addr_equal(a, &the_conn.addr) ? &the_conn : NULL; }
paired_t *store_find(const bdaddr_t *a) { (void)a; return NULL; }
void store_note_hid(const bdaddr_t *a, uint8_t hid) { (void)a; (void)hid; }

/* RFCOMM: what we write is gathered; the owners listened are kept. */
static char                  said[4096];
static size_t                said_n;
static const rfcomm_owner_t *listened[32];
static int                   opened_dlc = -1;
bool rfcomm_write(int dlc, const uint8_t *p, size_t n)
{
  (void)dlc;
  if (said_n + n < sizeof said) { memcpy(said + said_n, p, n); said_n += n; said[said_n] = 0; }
  return true;
}
unsigned rfcomm_mtu(int dlc) { (void)dlc; return 127; }
int rfcomm_state(int dlc) { (void)dlc; return DLC_CONNECTED; }
void rfcomm_close(int dlc) { (void)dlc; }
void rfcomm_listen(unsigned ch, const rfcomm_owner_t *o) { if (ch < 32) listened[ch] = o; }
int rfcomm_open(conn_t *c, unsigned ch, const rfcomm_owner_t *o) { (void)c; (void)ch; (void)o; return opened_dlc = 9; }

static sdp_channel_fn *sdp_cb;
bool sdp_find_channel(conn_t *c, uint16_t uuid, sdp_channel_fn *done) { (void)c; (void)uuid; sdp_cb = done; return true; }

/* HCI: the commands we send, the last one's parameters. */
static uint16_t last_op;
static uint8_t  last_p[32];
static size_t   last_n;
static unsigned ncmds;
bool hci_cmd(uint16_t op, const void *p, size_t n)
{
  last_op = op;
  last_n = n < sizeof last_p ? n : sizeof last_p;
  memcpy(last_p, p, last_n);
  ncmds++;
  return true;
}
static int pcm_read_status = 0;
int hci_cmd_sync(uint16_t op, const void *p, size_t n, uint8_t *reply, size_t most, size_t *got, unsigned t)
{
  (void)t;
  hci_cmd(op, p, n);
  if (op == BCM_OP_READ_PCM_INT && reply != NULL && most >= 6) {
    static const uint8_t r[6] = { 0, 0, 4, 0, 1, 1 };   /* PCM pins, 512 kHz, short, slave, slave */
    memcpy(reply, r, 6);
    if (got) *got = 6;
  }
  return pcm_read_status;
}

/* c.voice's side. */
static unsigned links_up, last_codec, slcs;
void voice_link_up(const bdaddr_t *a, uint16_t h, unsigned codec, unsigned packet) { (void)a; (void)h; (void)packet; links_up++; last_codec = codec; }
void voice_link_down(const bdaddr_t *a) { (void)a; }
void voice_sco_in(const uint8_t *p, size_t n) { (void)p; (void)n; }
void voice_slc(const bdaddr_t *a, int role, bool up) { (void)a; (void)role; if (up) slcs++; }
void voice_changed(void) {}

/* --- helpers ---------------------------------------------------------------- */

static void from_device(const rfcomm_owner_t *o, int dlc, const char *text)
{
  o->data(dlc, (const uint8_t *)text, strlen(text));
}

static bool said_is(const char *want)
{
  bool same = strcmp(said, want) == 0;
  if (!same)
    printf("  said \"%s\", wanted \"%s\"\n", said, want);
  said_n = 0;
  said[0] = 0;
  return same;
}

/* Synchronous Connection Complete for the link being made. */
static void sync_complete(uint8_t status, uint8_t link_type)
{
  uint8_t e[17] = { 0 };
  e[0] = status;
  e[1] = 0x41; e[2] = 0x00;
  memcpy(e + 3, the_conn.addr.b, 6);
  e[9] = link_type;
  e[10] = 12; e[11] = 2;
  e[12] = 60; e[14] = 60;
  e[16] = link_type == 2 ? 3 : 2;
  sco_event(HCI_EV_SYNC_CONN_COMPLETE, e, sizeof e);
}

static bool setup_is(uint16_t pkt, uint16_t latency, uint16_t voice, uint8_t retrans)
{
  return last_op == HCI_OP_SETUP_SYNC_CONN && last_n == 17 && get16(last_p) == the_conn.handle &&
         get16(last_p + 2) == 0x1F40 && get16(last_p + 6) == 0x1F40 && get16(last_p + 10) == latency &&
         get16(last_p + 12) == voice && last_p[14] == retrans && get16(last_p + 15) == pkt;
}

/* --- the tests --------------------------------------------------------------- */

static void test_routing(void)
{
  memset(&bcm, 0, sizeof bcm);
  bcm.features[1] = 0x38;                   /* HV2, HV3 (and SCO) */
  bcm.features[3] = 0x80;                   /* eSCO */
  bcm.features[5] = 0x60;                   /* EDR eSCO 2M and 3M */
  sco_reset();
  sco_set_limits(64, 2);
  sco_route_to_host();
  CHECK(sco_available() && last_op == BCM_OP_WRITE_PCM_INT && last_n == 5 && last_p[0] == 1 && last_p[1] == 4 &&
        last_p[2] == 0 && last_p[3] == 1 && last_p[4] == 1,
        "SCO: Write PCM Int Params routing 1 (transport), the chip's other four bytes kept");
  sco_reset();
  pcm_read_status = -1;                     /* no answer to the read, nor the write */
  sco_route_to_host();
  CHECK(!sco_available() && last_op == BCM_OP_WRITE_PCM_INT && last_p[1] == 2 && last_p[2] == 0 &&
        last_p[3] == 1 && last_p[4] == 1, "SCO: the binding's example [01 02 00 01 01] when the read fails; refused: no voice");
  pcm_read_status = 0;
  sco_reset();
  sco_route_to_host();
}

static void test_params(void)
{
  uint8_t  p[21];
  uint8_t  f2m[8] = { 0, 0x38, 0, 0x80, 0x03, 0x60, 0, 0 }, fno[8] = { 0, 0x38, 0, 0x80, 0, 0, 0, 0 };
  bdaddr_t a = the_conn.addr;

  /* hci_conn.c's tables */
  CHECK(sco_setup_params(0x40, VOICE_MSBC, 1, true, p) && get16(p + 15) == 0x0380 && get16(p + 10) == 0x000D &&
        p[14] == 2 && get16(p + 12) == 0x0003, "SCO: mSBC T2 (&0380, 13 ms, 2 retransmissions, transparent)");
  CHECK(sco_setup_params(0x40, VOICE_MSBC, 2, true, p) && get16(p + 15) == 0x03C8 && get16(p + 10) == 0x0008,
        "SCO: mSBC T1 (&03C8, 8 ms)");
  CHECK(!sco_setup_params(0x40, VOICE_MSBC, 3, true, p), "SCO: mSBC has two sets");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 1, true, p) && get16(p + 15) == 0x0380 && get16(p + 10) == 0x000A &&
        p[14] == 1 && get16(p + 12) == 0x0060, "SCO: CVSD S3 (&0380, 10 ms, 1, CVSD)");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 2, true, p) && get16(p + 10) == 0x0007 && get16(p + 15) == 0x0380, "SCO: CVSD S2");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 3, true, p) && get16(p + 15) == 0x03C8 && get16(p + 10) == 0x0007, "SCO: CVSD S1");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 4, true, p) && get16(p + 15) == 0x03C4 && get16(p + 10) == 0xFFFF &&
        p[14] == 1, "SCO: CVSD D1");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 5, true, p) && get16(p + 15) == 0x03C1, "SCO: CVSD D0");
  CHECK(!sco_setup_params(0x40, VOICE_CVSD, 6, true, p), "SCO: five CVSD eSCO sets");
  CHECK(sco_setup_params(0x40, VOICE_CVSD, 1, false, p) && get16(p + 15) == 0x03C4 && p[14] == 0xFF,
        "SCO: no eSCO: SCO D1, retransmission &FF");
  /* sco.c sco_conn_defer_accept */
  CHECK(sco_accept_params(&a, VOICE_MSBC, 0, f2m, p) == 21 && get16(p + 14) == 0x0008 && get16(p + 16) == 0x0003 &&
        p[18] == 2 && get16(p + 19) == (0x0007 | 0x00C0), "SCO: accepting mSBC on a SCO request with 2-EV3: 8 ms");
  CHECK(sco_accept_params(&a, VOICE_MSBC, 2, f2m, p) == 21 && get16(p + 14) == 0x000D && get16(p + 19) == 0x003F,
        "SCO: on an eSCO request: EDR allowed (bits clear), so 13 ms as sco.c");
  CHECK(sco_accept_params(&a, VOICE_MSBC, 0, fno, p) == 21 && get16(p + 14) == 0x000D, "SCO: without 2-EV3: 13 ms");
  CHECK(sco_accept_params(&a, VOICE_CVSD, 2, fno, p) == 21 && get16(p + 14) == 0xFFFF && p[18] == 0xFF &&
        get16(p + 16) == 0x0060 && get16(p + 19) == 0x000F, "SCO: accepting CVSD: don't care, &FF; HV1-3, EV3");
  CHECK(sco_esco_type(f2m) == (0x0001 | 0x0002 | 0x0004 | 0x0008 | 0x0010 | 0x0020 | 0x0040 | 0x0080),
        "SCO: esco_type from the features as hci_event.c");
  {
    uint8_t req[10];
    memcpy(req, the_conn.addr.b, 6);
    req[6] = req[7] = req[8] = 0;
    req[9] = 2;
    sco_expect(&a, 0);
    CHECK(sco_conn_request(req, 10) && last_op == HCI_OP_REJECT_SYNC_CONN_REQ && last_p[6] == 0x0F,
          "SCO: an eSCO request with no hands-free connection rejected, &0F");
    req[9] = 1;
    CHECK(!sco_conn_request(req, 10), "SCO: an ACL request is c.conn's");
  }
}

static void test_ag(void)
{
  const rfcomm_owner_t *o = listened[HFP_CH_AG];
  hfp_link_t           *l;

  CHECK(o != NULL && listened[HFP_CH_HSP_AG] != NULL && listened[HFP_CH_HF] != NULL,
        "HFP: channels 12, 13 and 14 listened on");
  if (o == NULL)
    return;
  CHECK(o->accept(&the_conn, HFP_CH_AG), "HFP AG: a headset's channel taken");
  o->opened(4, &the_conn, HFP_CH_AG);
  said_n = 0;
  from_device(o, 4, "AT+BRSF=191\r");
  CHECK(said_is("\r\n+BRSF: 3936\r\n\r\nOK\r\n"), "HFP AG: +BRSF with ours (reject, ECS, ext error, codec "
        "negotiation, HF indicators, eSCO S4)");
  from_device(o, 4, "AT+BAC=1,2\r");
  CHECK(said_is("\r\nOK\r\n"), "HFP AG: AT+BAC taken");
  from_device(o, 4, "AT+CIND=?\r");
  CHECK(said_is("\r\n+CIND: (\"service\",(0,1)),(\"call\",(0,1)),(\"callsetup\",(0-3)),(\"callheld\",(0-2)),"
                "(\"signal\",(0-5)),(\"roam\",(0,1)),(\"battchg\",(0-5))\r\n\r\nOK\r\n"),
        "HFP AG: the indicators, HFP's order");
  from_device(o, 4, "AT+CIND?\r");
  CHECK(said_is("\r\n+CIND: 1,0,0,0,5,0,5\r\n\r\nOK\r\n"), "HFP AG: their values: no call");
  slcs = 0;
  from_device(o, 4, "AT+CMER=3,0,0,1\r");
  CHECK(said_is("\r\nOK\r\n") && slcs == 1 && (l = hfp_headset()) != NULL, "HFP AG: SLC up after AT+CMER");
  from_device(o, 4, "AT+VGS=9\r");
  l = hfp_headset();
  CHECK(said_is("\r\nOK\r\n") && l != NULL && l->vgs == 9, "HFP AG: the headset's speaker volume");
  from_device(o, 4, "ATD123;\r");
  CHECK(said_is("\r\nERROR\r\n"), "HFP AG: no calls from here: ERROR");
  /* audio: codec selection, then the link */
  CHECK(hfp_audio(true) && said_is("\r\n+BCS: 2\r\n"), "HFP AG: audio asked: +BCS: 2 (mSBC)");
  ncmds = 0;
  from_device(o, 4, "AT+BCS=2\r");
  CHECK(said_is("\r\nOK\r\n") && setup_is(0x0380, 0x000D, 0x0003, 2), "HFP AG: AT+BCS=2, then eSCO T2");
  sync_complete(0x1A, 2);
  CHECK(setup_is(0x03C8, 0x0008, 0x0003, 2), "SCO: refused (&1A): T1 next");
  sync_complete(0x1A, 2);
  CHECK(said_is("\r\n+BCS: 1\r\n"), "HFP AG: mSBC failed both sets: CVSD offered instead");
  from_device(o, 4, "AT+BCS=1\r");
  CHECK(said_is("\r\nOK\r\n") && setup_is(0x0380, 0x000A, 0x0060, 1), "HFP AG: then CVSD S3");
  links_up = 0;
  sync_complete(0, 2);
  CHECK(links_up == 1 && last_codec == VOICE_CVSD, "SCO: the link up, c.voice told: CVSD");
  CHECK(sco_disconnected(0x41, 0x13) && !sco_link(NULL, NULL, NULL, NULL), "SCO: the link's disconnection");
  o->closed(4, &the_conn, HFP_CH_AG, false);
  CHECK(hfp_headset() == NULL, "HFP AG: the channel closed: no headset");
}

static void test_hsp(void)
{
  const rfcomm_owner_t *o = listened[HFP_CH_HSP_AG];

  if (o == NULL)
    return;
  CHECK(o->accept(&the_conn, HFP_CH_HSP_AG), "HSP AG: a headset's channel taken");
  o->opened(6, &the_conn, HFP_CH_HSP_AG);
  said_n = 0;
  from_device(o, 6, "AT+CKPD=200\r");
  CHECK(said_is("\r\nOK\r\n") && hfp_headset() != NULL && setup_is(0x0380, 0x000A, 0x0060, 1),
        "HSP AG: the button: OK, then a CVSD link");
  sync_complete(0, 2);
  o->closed(6, &the_conn, HFP_CH_HSP_AG, false);
  (void)sco_disconnected(0x41, 0x13);
}

static void test_hf(void)
{
  const rfcomm_owner_t *o = listened[HFP_CH_HF];
  hfp_link_t           *l;

  if (o == NULL)
    return;
  CHECK(o->accept(&the_conn, HFP_CH_HF), "HFP HF: a phone's channel taken");
  said_n = 0;
  o->opened(7, &the_conn, HFP_CH_HF);
  CHECK(said_is("AT+BRSF=948\r"), "HFP HF: AT+BRSF with ours (CLI, volume, ECS, codec negotiation, HF "
        "indicators, eSCO S4)");
  from_device(o, 7, "\r\n+BRSF: 3943\r\n\r\nOK\r\n");
  CHECK(said_is("AT+BAC=1,2\r"), "HFP HF: both negotiate codecs: AT+BAC=1,2");
  from_device(o, 7, "\r\nOK\r\n");
  CHECK(said_is("AT+CIND=?\r"), "HFP HF: AT+CIND=?");
  from_device(o, 7, "\r\n+CIND: (\"call\",(0,1)),(\"callsetup\",(0-3)),(\"service\",(0,1)),(\"signal\",(0-5)),"
                    "(\"roam\",(0,1)),(\"battchg\",(0-5)),(\"callheld\",(0-2))\r\n\r\nOK\r\n");
  CHECK(said_is("AT+CIND?\r"), "HFP HF: AT+CIND?");
  from_device(o, 7, "\r\n+CIND: 0,0,1,4,0,3,0\r\n\r\nOK\r\n");
  CHECK(said_is("AT+CMER=3,0,0,1\r"), "HFP HF: AT+CMER");
  from_device(o, 7, "\r\nOK\r\n");
  CHECK(said_is("AT+BIND=2\r"), "HFP HF: both have HF indicators: AT+BIND=2 (battery)");
  from_device(o, 7, "\r\nOK\r\n");
  CHECK(said_is("AT+BIND=?\r"), "HFP HF: AT+BIND=?");
  from_device(o, 7, "\r\n+BIND: (1,2)\r\n\r\nOK\r\n");
  CHECK(said_is("AT+BIND?\r"), "HFP HF: AT+BIND?");
  slcs = 0;
  from_device(o, 7, "\r\n+BIND: 2,1\r\n\r\nOK\r\n");
  l = hfp_phone();
  CHECK(slcs == 1 && l != NULL && said_is("AT+CLIP=1\r"), "HFP HF: SLC up; caller ID asked for");
  if (l == NULL)
    return;
  CHECK(hfp_indicator(l, "signal") == 4 && hfp_indicator(l, "battchg") == 3 && hfp_indicator(l, "service") == 1,
        "HFP HF: the phone's indicators by name, in its order");
  from_device(o, 7, "\r\nOK\r\n");          /* CLIP */
  from_device(o, 7, "\r\nOK\r\n");          /* CCWA */
  from_device(o, 7, "\r\nOK\r\n");          /* CMEE */
  from_device(o, 7, "\r\nOK\r\n");          /* COPS=3,0 */
  said_n = 0;
  from_device(o, 7, "\r\n+COPS: 0,0,\"EE\"\r\n\r\nOK\r\n");
  CHECK(strcmp(l->operator_name, "EE") == 0 && said_n == 0, "HFP HF: the operator's name; the dialogue done");
  from_device(o, 7, "\r\n+CIEV: 2,1\r\n\r\nRING\r\n\r\n+CLIP: \"+447700900123\",145\r\n");
  CHECK(l->call_state == CALL_INCOMING && strcmp(l->number, "+447700900123") == 0,
        "HFP HF: an incoming call, its number from +CLIP");
  CHECK(hfp_answer() && said_is("ATA\r"), "HFP HF: answered: ATA");
  from_device(o, 7, "\r\nOK\r\n\r\n+CIEV: 1,1\r\n\r\n+CIEV: 2,0\r\n");
  CHECK(l->call_state == CALL_ACTIVE, "HFP HF: the call active (call 1, callsetup 0)");
  from_device(o, 7, "\r\n+BCS: 2\r\n");
  CHECK(said_is("AT+BCS=2\r") && l->codec == VOICE_MSBC, "HFP HF: the phone selects mSBC: confirmed");
  from_device(o, 7, "\r\n+VGS: 11\r\n");
  CHECK(l->vgs == 11, "HFP HF: the phone sets our speaker volume");
  CHECK(hfp_hangup() && said_is("AT+CHUP\r"), "HFP HF: hung up: AT+CHUP");
  from_device(o, 7, "\r\nOK\r\n\r\n+CIEV: 1,0\r\n");
  CHECK(l->call_state == CALL_NONE && l->number[0] == 0, "HFP HF: the call over");
  CHECK(hfp_dial("01632960001") && said_is("ATD01632960001;\r"), "HFP HF: dialling: ATD<number>;");
  CHECK(!hfp_dial("0163;AT"), "HFP HF: a number with other characters refused");
  hfp_battery(80);
  CHECK(said_is("AT+BIEV=2,80\r"), "HFP HF: our battery to the phone (HF indicator 2)");
  o->closed(7, &the_conn, HFP_CH_HF, false);
  CHECK(hfp_phone() == NULL, "HFP HF: the channel closed: no phone");
}

static unsigned frames_seen;
static void count_frame(void *ctx, const uint8_t f[57]) { (void)ctx; if (f[0] == 0xAD) frames_seen++; }

static void test_msbc_stream(void)
{
  uint8_t   frame[57], pkts[4 * MSBC_PACKET], cut[4 * MSBC_PACKET];
  msbc_rx_t rx;

  memset(frame, 0x5A, sizeof frame);
  frame[0] = 0xAD; frame[1] = 0; frame[2] = 0;
  for (unsigned i = 0; i < 4; i++)
    msbc_pack(i, frame, pkts + i * MSBC_PACKET);
  CHECK(pkts[0] == 0x01 && pkts[1] == 0x08 && pkts[61] == 0x38 && pkts[121] == 0xC8 && pkts[181] == 0xF8,
        "mSBC: H2 headers 01 08, 01 38, 01 C8, 01 F8 (HFP 1.9 5.7.4)");
  memset(&rx, 0, sizeof rx);
  frames_seen = 0;
  for (unsigned i = 0; i < sizeof pkts; i += 24)        /* in odd-sized SCO packets */
    msbc_feed(&rx, pkts + i, sizeof pkts - i < 24 ? sizeof pkts - i : 24, count_frame, NULL);
  CHECK(frames_seen == 4, "mSBC: four frames out of 24-byte packets");
  memcpy(cut, pkts, 30);
  memcpy(cut + 30, pkts + 31, sizeof pkts - 31);      /* a byte lost in the first frame */
  memset(&rx, 0, sizeof rx);
  frames_seen = 0;
  msbc_feed(&rx, cut, sizeof pkts - 1, count_frame, NULL);
  CHECK(frames_seen == 3 && rx.resyncs >= 1, "mSBC: a lost byte: that frame dropped, back in step at the next H2");
}

static void test_serial_maps(void)
{
  CHECK(spp_rate_bps(0) == 19200 && spp_rate_bps(7) == 19200 && spp_rate_bps(11) == 269 && spp_rate_bps(16) == -1,
        "BTSerial: OS_SerialOp rate codes (x2: 9600, 9600, 134.5; 16 none)");
  CHECK(spp_rpn_rate(7) == 3 && spp_rpn_rate(8) == 4 && spp_rpn_rate(5) == 0 && spp_rpn_rate(6) == 1 &&
        spp_rpn_rate(15) == 2 && spp_rpn_rate(1) == 0, "BTSerial: RPN rates 9600 3, 19200 4, 2400 0, 4800 1, 7200 2");
  CHECK(spp_rpn_line(0) == 3 && spp_rpn_line(3) == 0 && spp_rpn_line(0x08 | 0x10) == (3 | 0x18) &&
        spp_rpn_line(4) == (3 | 4), "BTSerial: data format to RPN line settings");
  for (unsigned f = 0; f < 64; f++)
    if (spp_format_from_rpn(spp_rpn_line(f)) != f) {
      CHECK(false, "BTSerial: format and line settings round trip");
      break;
    }
  CHECK(spp_status(0x01, 0, false, false) == (0x01u | 1u << 18 | 1u << 19 | 1u << 21),
        "BTSerial: no link: no carrier, not ready, not clear");
  CHECK(spp_status(0, RFCOMM_V24_RTC | RFCOMM_V24_RTR | RFCOMM_V24_DV, true, true) == (1u << 23),
        "BTSerial: connected, all signals: only the threshold bit");
  CHECK(spp_status(0, RFCOMM_V24_RTC | RFCOMM_V24_RTR | RFCOMM_V24_DV | RFCOMM_V24_IC | RFCOMM_V24_FC, true, false) ==
        (1u << 20 | 1u << 21), "BTSerial: ring and flow stopped");
}

void voice_tests(void)
{
  hfp_start();
  test_routing();
  test_params();
  test_ag();
  test_hsp();
  test_hf();
  test_msbc_stream();
  test_serial_maps();
  CHECK(voice_mix(1000, -3000) == -1000 && voice_mix(32767, 32767) == 32767, "voice: the stereo mix to mono");
}
