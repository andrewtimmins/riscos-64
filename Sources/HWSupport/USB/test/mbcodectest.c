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

/* mbcodectest: c.mbcodec against byte strings worked out by hand from the
 * specifications (Doc.Plans.MobileBroadband): CDC NCM 1.0's NTB16, the
 * RNDIS 1.0 messages, MBIM 1.0's OPEN, COMMAND and CONNECT, and QMUX as
 * libqmi documents it.  No device was at hand on 04/12/2026; this is what
 * says the bytes are right until one is. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "mbcodec.h"
#include "mobile.h"

static unsigned checks, failures;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("mbcodectest: FAILED: %s\n", what);
  }
}

static bool same(const uint8_t *a, const uint8_t *b, size_t n, const char *what)
{
  if (memcmp(a, b, n) == 0)
    return true;
  printf("mbcodectest: %s differs:\n  got ", what);
  for (size_t i = 0; i < n; i++)
    printf("%02x", a[i]);
  printf("\n  want ");
  for (size_t i = 0; i < n; i++)
    printf("%02x", b[i]);
  printf("\n");
  return false;
}

/* --- NTB16 ------------------------------------------------------------------ */

static unsigned got_count, got_len[4], got_session;
static uint8_t  got_first[8];

static void got(void *ctx, unsigned session, const uint8_t *d, size_t n)
{
  (void)ctx;
  if (got_count == 0)
    memcpy(got_first, d, n < 8 ? n : 8);
  if (got_count < 4)
    got_len[got_count] = (unsigned)n;
  got_session = session;
  got_count++;
}

static void test_ntb(void)
{
  uint8_t       buf[256];
  ntb_builder_t b;
  const uint8_t d1[5] = { 1, 2, 3, 4, 5 }, d2[3] = { 9, 8, 7 };
  size_t        n;
  /* NCM 1.0 3.2.1 and 3.3.1, by hand: NTH16 "NCMH", 12, sequence 7,
   * block 44, NDP at 24; datagram 1 at 12 (5 bytes), datagram 2 at 20
   * (the next multiple of 4 after 17; 3 bytes), NDP16 "NCM0" at 24
   * (after 23, rounded to 4), length 8 + 3 entries * 4 = 20, next 0,
   * (12,5) (20,3) (0,0).  Total 24 + 20 = 44. */
  static const uint8_t want[44] = {
    'N', 'C', 'M', 'H', 12, 0, 7, 0, 44, 0, 24, 0,
    1, 2, 3, 4, 5, 0, 0, 0,
    9, 8, 7, 0,
    'N', 'C', 'M', '0', 20, 0, 0, 0, 12, 0, 5, 0, 20, 0, 3, 0, 0, 0, 0, 0 };

  ntb_begin(&b, buf, sizeof buf, 4, NDP16_NCM_NOCRC);
  check(ntb_add(&b, d1, sizeof d1), "NTB: first datagram fits");
  check(ntb_add(&b, d2, sizeof d2), "NTB: second datagram fits");
  n = ntb_finish(&b, 7);
  check(n == sizeof want, "NTB: block length 44");
  check(same(buf, want, sizeof want, "NTB16 block"), "NTB16 block bytes");

  got_count = 0;
  check(ntb_parse(want, sizeof want, NDP16_NCM_NOCRC, got, NULL) == 2, "NTB parse: two datagrams");
  check(got_count == 2 && got_len[0] == 5 && got_len[1] == 3 && got_first[0] == 1,
        "NTB parse: their lengths and bytes");

  /* MBIM's: the NDP16 "IPS" with session 0 in its top byte. */
  ntb_begin(&b, buf, sizeof buf, 4, NDP16_MBIM_IPS(0));
  (void)ntb_add(&b, d1, sizeof d1);
  n = ntb_finish(&b, 1);
  check(buf[n - 16] == 'I' && buf[n - 15] == 'P' && buf[n - 14] == 'S' && buf[n - 13] == 0,
        "MBIM NDP16 signature IPS0");
  got_count = 0;
  got_session = 99;
  check(ntb_parse(buf, n, NDP16_MBIM_IPS(0), got, NULL) == 1 && got_session == 0,
        "MBIM NTB parse: one datagram, session 0");

  /* Damage: a datagram past the block's end, a bad signature. */
  {
    uint8_t bad[44];
    memcpy(bad, want, sizeof bad);
    bad[33] = 0x01;                                   /* datagram 1 at 12 + 256 */
    check(ntb_parse(bad, sizeof bad, NDP16_NCM_NOCRC, NULL, NULL) == -1, "NTB: datagram out of the block");
    memcpy(bad, want, sizeof bad);
    bad[0] = 'X';
    check(ntb_parse(bad, sizeof bad, 0, NULL, NULL) == -1, "NTB: bad NTH16 signature");
  }
  /* Full: no room for a datagram and the NDP16 it needs. */
  ntb_begin(&b, buf, 36, 4, NDP16_NCM_NOCRC);
  check(ntb_add(&b, d1, sizeof d1) && !ntb_add(&b, d2, sizeof d2), "NTB: refuses what will not fit");
}

/* --- RNDIS ------------------------------------------------------------------ */

static unsigned frames;
static size_t   frame_len;

static void frame_fn(void *ctx, const uint8_t *f, size_t n)
{
  (void)ctx;
  (void)f;
  frames++;
  frame_len = n;
}

static void test_rndis(void)
{
  uint8_t buf[128];
  /* RNDIS 1.0 "REMOTE_NDIS_INITIALIZE_MSG": type 2, length 24, request
   * 1, version 1.0, MaxTransferSize 0x4000. */
  static const uint8_t init[24] = { 2, 0, 0, 0, 24, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
                                    0, 0x40, 0, 0 };
  /* QUERY of OID_802_3_PERMANENT_ADDRESS (01 01 01 01), request 2: 28
   * bytes, no buffer, its offset 20. */
  static const uint8_t query[28] = { 4, 0, 0, 0, 28, 0, 0, 0, 2, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
                                     20, 0, 0, 0, 0, 0, 0, 0 };
  /* SET of OID_GEN_CURRENT_PACKET_FILTER (0E 01 01 00) to 0x0D, request 3. */
  static const uint8_t set[32] = { 5, 0, 0, 0, 32, 0, 0, 0, 3, 0, 0, 0, 0x0E, 1, 1, 0, 4, 0, 0, 0,
                                   20, 0, 0, 0, 0, 0, 0, 0, 0x0D, 0, 0, 0 };
  /* A QUERY_CMPLT as a device sends it: request 2, success, a 6-byte MAC
   * at offset 16 from RequestId (byte 24). */
  static const uint8_t qc[30] = { 4, 0, 0, 0x80, 30, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0,
                                  16, 0, 0, 0, 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
  uint8_t       ic[52];
  rndis_reply_t r;
  uint32_t      filter = 0x0D;
  const uint8_t frame[60] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  size_t        n;

  check(rndis_initialize(buf, sizeof buf, 1, 0x4000) == 24 && same(buf, init, 24, "RNDIS INITIALIZE"),
        "RNDIS INITIALIZE bytes");
  check(rndis_query(buf, sizeof buf, 2, OID_802_3_PERMANENT_ADDRESS) == 28 &&
        same(buf, query, 28, "RNDIS QUERY"), "RNDIS QUERY bytes");
  check(rndis_set(buf, sizeof buf, 3, OID_GEN_CURRENT_PACKET_FILTER, &filter, 4) == 32 &&
        same(buf, set, 32, "RNDIS SET"), "RNDIS SET bytes");

  check(rndis_parse_reply(qc, sizeof qc, &r) && r.type == (RNDIS_QUERY_MSG | RNDIS_COMPLETION) &&
        r.request_id == 2 && r.status == 0 && r.info_length == 6 && r.info == qc + 24 &&
        r.info[0] == 0x02 && r.info[5] == 0x55, "RNDIS QUERY_CMPLT: the MAC found");

  memset(ic, 0, sizeof ic);
  mb_put32(ic, 0x80000002u);
  mb_put32(ic + 4, 52);
  mb_put32(ic + 8, 1);
  mb_put32(ic + 36, 0x4000);
  check(rndis_parse_reply(ic, sizeof ic, &r) && r.max_transfer == 0x4000 && r.status == 0,
        "RNDIS INITIALIZE_CMPLT read");
  check(!rndis_parse_reply(ic, 40, &r), "RNDIS: a short INITIALIZE_CMPLT refused");

  /* PACKET_MSG: 44 bytes of header, DataOffset 36, the frame. Two in a
   * transfer, then zero padding. */
  n = rndis_packet(buf, sizeof buf, frame, sizeof frame);
  check(n == 104 && mb_get32(buf) == 1 && mb_get32(buf + 4) == 104 && mb_get32(buf + 8) == 36 &&
        mb_get32(buf + 12) == 60 && buf[44] == 0xFF, "RNDIS PACKET_MSG header");
  {
    uint8_t two[220];
    memset(two, 0, sizeof two);
    memcpy(two, buf, n);
    memcpy(two + n, buf, n);
    frames = 0;
    check(rndis_parse_packets(two, sizeof two, frame_fn, NULL) == 2 && frames == 2 && frame_len == 60,
          "RNDIS: two packets in one transfer");
    two[4] = 200;                                       /* a length past the transfer */
    check(rndis_parse_packets(two, 120, frame_fn, NULL) == -1, "RNDIS: bad packet length refused");
  }
}

/* --- MBIM -------------------------------------------------------------------- */

static void test_mbim(void)
{
  uint8_t      buf[256], info[200];
  mbim_reply_t r;
  size_t       n;
  /* MBIM 1.0 9.3.1 MBIM_OPEN_MSG: type 1, length 16, transaction 1,
   * MaxControlTransfer 4096. */
  static const uint8_t open[16] = { 1, 0, 0, 0, 16, 0, 0, 0, 1, 0, 0, 0, 0, 0x10, 0, 0 };
  /* 9.3.3 MBIM_COMMAND_MSG: a query of SIGNAL_STATE (11), transaction 5,
   * no buffer: 48 bytes, one fragment, the BASIC_CONNECT UUID. */
  static const uint8_t cmd[48] = {
    3, 0, 0, 0, 48, 0, 0, 0, 5, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
    0xa2, 0x89, 0xcc, 0x33, 0xbc, 0xbb, 0x8b, 0x4f, 0xb6, 0xb0, 0x13, 0x3e, 0xc2, 0xaa, 0xe6, 0xdf,
    11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

  check(mbim_open(buf, sizeof buf, 1, 4096) == 16 && same(buf, open, 16, "MBIM OPEN"), "MBIM OPEN bytes");
  check(mbim_command(buf, sizeof buf, 5, MBIM_CID_SIGNAL_STATE, MBIM_QUERY, NULL, 0) == 48 &&
        same(buf, cmd, 48, "MBIM COMMAND"), "MBIM COMMAND bytes");

  /* CONNECT (10.5.12.4): session 0, activate, APN "web", no user or
   * password, PAP, IPv4, Internet.  The APN is "w\0e\0b\0" padded to 8
   * at offset 60; total 68. */
  n = mbim_connect_info(info, sizeof info, 0, true, "web", "", NULL, MBIM_AUTH_PAP);
  check(n == 68, "MBIM CONNECT: 68 bytes");
  check(mb_get32(info + 4) == 1 && mb_get32(info + 8) == 60 && mb_get32(info + 12) == 6 &&
        mb_get32(info + 16) == 0 && mb_get32(info + 20) == 0 && mb_get32(info + 36) == 1 &&
        mb_get32(info + 40) == 1, "MBIM CONNECT: the fixed part");
  {
    static const uint8_t apn[8] = { 'w', 0, 'e', 0, 'b', 0, 0, 0 };
    check(same(info + 60, apn, 8, "MBIM APN") && same(info + 44, mbim_uuid_context_internet, 16,
          "MBIM context"), "MBIM CONNECT: APN as UTF-16LE, the Internet context");
  }

  /* A COMMAND_DONE for REGISTER_STATE: home, provider "Op". */
  memset(info, 0, sizeof info);
  mb_put32(info + 4, MBIM_REGISTER_HOME);
  mb_put32(info + 28, 48);
  mb_put32(info + 32, 4);
  info[48] = 'O';
  info[50] = 'p';
  n = mbim_command(buf, sizeof buf, 9, MBIM_CID_REGISTER_STATE, MBIM_QUERY, info, 52);
  mb_put32(buf, MBIM_COMMAND_DONE);                     /* the same layout, a status for the type */
  mb_put32(buf + 40, 0);
  {
    mbim_register_t reg;
    check(mbim_parse(buf, n, &r) && r.type == MBIM_COMMAND_DONE && r.tid == 9 && r.basic_connect &&
          r.cid == MBIM_CID_REGISTER_STATE && r.status == 0 && r.info_length == 52,
          "MBIM COMMAND_DONE read");
    check(mbim_parse_register(r.info, r.info_length, &reg) && reg.register_state == 3 &&
          strcmp(reg.provider, "Op") == 0, "MBIM REGISTER_STATE: home, Op");
  }
  {
    uint8_t s[20] = { 20, 0, 0, 0 };
    int     dbm = 0;
    check(mbim_parse_signal(s, sizeof s, &dbm) && dbm == -73, "MBIM SIGNAL_STATE 20: -73 dBm");
    s[0] = 99;
    check(mbim_parse_signal(s, sizeof s, &dbm) && dbm == 99, "MBIM SIGNAL_STATE 99: unknown");
  }
  /* IP_CONFIGURATION: address 10.64.1.2/30 at 60, gateway 10.64.1.1 at
   * 68, DNS 8.8.8.8 at 72, MTU 1500. */
  memset(info, 0, sizeof info);
  mb_put32(info + 4, 0x0F);
  mb_put32(info + 12, 1);
  mb_put32(info + 16, 60);
  mb_put32(info + 28, 68);
  mb_put32(info + 36, 1);
  mb_put32(info + 40, 72);
  mb_put32(info + 52, 1500);
  mb_put32(info + 60, 30);
  info[64] = 10; info[65] = 64; info[66] = 1; info[67] = 2;
  info[68] = 10; info[69] = 64; info[70] = 1; info[71] = 1;
  info[72] = 8; info[73] = 8; info[74] = 8; info[75] = 8;
  {
    mb_ipv4_t ip;
    check(mbim_parse_ip(info, 76, &ip) && ip.addr == 0x0A400102u && ip.prefix == 30 &&
          ip.gateway == 0x0A400101u && ip.ndns == 1 && ip.dns[0] == 0x08080808u && ip.mtu == 1500,
          "MBIM IP_CONFIGURATION read");
  }
  /* OPEN_DONE and a truncated message. */
  mb_put32(buf, MBIM_OPEN_DONE);
  mb_put32(buf + 4, 16);
  mb_put32(buf + 8, 1);
  mb_put32(buf + 12, 0);
  check(mbim_parse(buf, 16, &r) && r.type == MBIM_OPEN_DONE && r.status == 0, "MBIM OPEN_DONE read");
  check(!mbim_parse(buf, 10, &r), "MBIM: a short message refused");
}

/* --- QMUX --------------------------------------------------------------------- */

static void test_qmi(void)
{
  uint8_t     buf[128];
  qmi_msg_t   m;
  qmi_reply_t r;
  size_t      n, tl;
  /* CTL Get Client ID for WDS: QMUX 01, length 0x0F (16 bytes less the
   * I/F byte), flags 00, service 00 (CTL), client 00; SDU flags 00,
   * transaction 01, message 0x0022, TLV length 4; TLV 01 length 1 value
   * 01 (WDS). */
  static const uint8_t ctl[16] = { 0x01, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x22, 0x00, 0x04,
                                   0x00, 0x01, 0x01, 0x00, 0x01 };
  /* WDS Start Network Interface, client 5, transaction 2, APN "ab"
   * (TLV 0x14), IP family 4 (TLV 0x19). */
  static const uint8_t wds[22] = { 0x01, 0x15, 0x00, 0x00, 0x01, 0x05, 0x00, 0x02, 0x00, 0x20, 0x00,
                                   0x09, 0x00, 0x14, 0x02, 0x00, 'a', 'b', 0x19, 0x01, 0x00, 0x04 };
  /* Its reply: from the service (flags 80), response (02), result
   * success, packet data handle 0x11223344 (TLV 01). */
  static const uint8_t rep[27] = { 0x01, 0x1A, 0x00, 0x80, 0x01, 0x05, 0x02, 0x02, 0x00, 0x20, 0x00,
                                   0x0E, 0x00, 0x02, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x01, 0x04, 0x00, 0x44, 0x33, 0x22, 0x11 };

  qmi_begin(&m, buf, sizeof buf, QMI_CTL, 0, 1, QMI_CTL_GET_CLIENT_ID);
  qmi_tlv8(&m, 0x01, QMI_WDS);
  n = qmi_finish(&m);
  check(n == 16 && same(buf, ctl, 16, "QMI CTL"), "QMI CTL Get Client ID bytes");

  qmi_begin(&m, buf, sizeof buf, QMI_WDS, 5, 2, QMI_WDS_START_NETWORK);
  qmi_tlv(&m, 0x14, "ab", 2);
  qmi_tlv8(&m, 0x19, 4);
  n = qmi_finish(&m);
  check(n == 22 && same(buf, wds, 22, "QMI WDS"), "QMI WDS Start Network bytes");

  check(qmi_parse(rep, sizeof rep, &r) && r.service == QMI_WDS && r.client == 5 && r.tid == 2 &&
        r.flags == 2 && r.message == QMI_WDS_START_NETWORK && r.has_result && r.result == 0,
        "QMI WDS reply read");
  {
    const uint8_t *h = qmi_find_tlv(&r, 0x01, &tl);
    check(h != NULL && tl == 4 && mb_get32(h) == 0x11223344u, "QMI: the packet data handle");
  }
  check(!qmi_parse(rep, 20, &r), "QMI: a truncated reply refused");
  qmi_begin(&m, buf, 16, QMI_WDS, 5, 2, QMI_WDS_START_NETWORK);
  qmi_tlv(&m, 0x14, "internet", 8);
  check(qmi_finish(&m) == 0, "QMI: a message too big for its buffer refused");
}

/* --- the settings file (c.mobileset) ------------------------------------------ */

static void test_settings(void)
{
  mobile_settings_t s, t;
  char              text[512];
  size_t            n;

  mobile_settings_parse(&s, "# a comment\nAPN:  three.co.uk \r\nuser:\nPIN: 1234\nAuth: chap\n"
                            "Roaming: yes\nAuto: No\nNonsense\n");
  check(strcmp(s.apn, "three.co.uk") == 0 && s.user[0] == 0 && strcmp(s.pin, "1234") == 0 &&
        s.auth == MOBILE_AUTH_CHAP && s.roaming && !s.autoconnect, "settings read");
  mobile_settings_parse(&s, "");
  check(s.apn[0] == 0 && s.auth == MOBILE_AUTH_NONE && !s.roaming && s.autoconnect,
        "settings: the defaults (no roaming, connect automatically)");
  strcpy(s.apn, "internet");
  strcpy(s.password, "web");
  s.auth = MOBILE_AUTH_PAP;
  n = mobile_settings_format(&s, text, sizeof text);
  mobile_settings_parse(&t, text);
  check(n != 0 && memcmp(&s, &t, sizeof s) == 0, "settings written and read back the same");
  check(mobile_settings_format(&s, text, 20) == 0, "settings: too small a buffer refused");
}

int main(void)
{
  test_settings();
  test_ntb();
  test_rndis();
  test_mbim();
  test_qmi();
  printf("mbcodectest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
