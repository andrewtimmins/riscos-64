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

/* Bluetooth's host tests (GNUmakefile): what a controller and a HID
 * device send, through the module's own parsing, and what it must send
 * back by the Core Specification (Vol 3 Part A for L2CAP, Part B for
 * SDP; Vol 4 Part A for H4) and the HID Profile. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bt.h"
#include "conn.h"
#include "h4.h"
#include "hci.h"
#include "hid.h"
#include "hidparse.h"
#include "inquiry.h"
#include "l2cap.h"
#include "store.h"
#include "storeline.h"
#include "storeset.h"
#include "crypto.h"
#include "le.h"
#include "smp.h"
#include "gatt.h"
#include "a2dpcodec.h"
#include "aptx.h"
#include "hog.h"
#include "pair.h"
#include "sbc.h"
#include "avdtp.h"
#include "avrcp.h"
#include "rfcomm.h"
#include "blemidi.h"
#include "midiport.h"
#include "obex.h"
#include "bnep.h"
#include "usbhci.h"
#include "usbfw.h"
#include <dlfcn.h>
#include <math.h>

extern uint8_t  sent[64][1100];
extern size_t   sent_len[64];
extern unsigned sent_count;
extern conn_t   the_conn;
extern uint8_t  last_kbd[8], last_mouse[4];
extern int      kbd_reports, mouse_reports, hid_done_ok;
extern uint64_t fake_now;
extern int      conn_present, disconnects, secures, connects;
extern paired_t the_pair;
extern uint8_t  noted_hid;
extern bool     paired;
extern uint16_t cmds[64]; extern uint8_t cmd_params[64][64]; extern size_t cmd_lens[64]; extern unsigned cmd_count;
extern int      cmd_find(uint16_t opcode);
extern unsigned moved_buttons; extern int32_t moved_dx, moved_dy, moved_dz; extern int mouse_moves;
extern uint8_t kept_desc[1024]; extern size_t kept_len; extern int desc_keeps;
extern lebond_t the_bond; extern bool le_bonded; extern int bonds_kept;
extern int avdtp_states[16]; extern unsigned avdtp_nstates;

static int failures, checks;

#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what); } } while (0)

/* --- H4 ------------------------------------------------------------------- */

static uint8_t  got_type[8];
static uint8_t  got_pkt[8][300];
static size_t   got_len[8];
static unsigned got_n;

static void on_packet(uint8_t type, const uint8_t *p, size_t n)
{
  if (got_n < 8) {
    got_type[got_n] = type;
    memcpy(got_pkt[got_n], p, n);
    got_len[got_n++] = n;
  }
}

static void test_h4(void)
{
  uint8_t s[200];
  size_t  n = 0;
  static const uint8_t cc[] = { 0x04, 0x0E, 0x04, 0x01, 0x03, 0x0C, 0x00 };
  static const uint8_t acl[] = { 0x02, 0x0B, 0x20, 0x05, 0x00, 0x01, 0x00, 0x01, 0x00, 0xAA };

  s[n++] = 0x00;                            /* BCM_NULL_PKT */
  memcpy(s + n, cc, sizeof cc); n += sizeof cc;
  s[n++] = 0x07;                            /* BCM_LM_DIAG_PKT, 63 bytes */
  memset(s + n, 0x04, 63); n += 63;         /* bytes that look like events, inside it */
  s[n++] = 0xFF;                            /* nobody's */
  memcpy(s + n, acl, sizeof acl); n += sizeof acl;
  h4_reset();
  got_n = 0;
  for (size_t i = 0; i < n; i += 3)         /* in pieces, as a UART gives them */
    h4_feed(s + i, n - i < 3 ? n - i : 3, on_packet);
  CHECK(got_n == 2, "H4: two packets");
  CHECK(got_type[0] == H4_EVENT && got_len[0] == 6 && got_pkt[0][0] == 0x0E && got_pkt[0][3] == 0x03,
        "H4: Command Complete for HCI_Reset");
  CHECK(got_type[1] == H4_ACL && got_len[1] == 9 && got_pkt[1][8] == 0xAA, "H4: the ACL packet whole");
  CHECK(h4_skipped() == 1, "H4: one byte skipped");
}

/* --- HID report descriptors ---------------------------------------------- */

/* A keyboard with a pointer, laid out as the boot reports are: report 1
 * the keyboard (modifiers, reserved, six keys; five lights out), report
 * 2 the mouse (three buttons, X, Y and wheel as signed bytes). */
static const uint8_t desc_combo[] = {
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x08, 0x81, 0x01,
  0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02,
  0x95, 0x01, 0x75, 0x03, 0x91, 0x01,
  0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
  0xC0,
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00,
  0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03,
  0x81, 0x06,
  0xC0, 0xC0,
};

/* A mouse whose report-mode report is not the boot one, as Logitech's
 * are: report 2, sixteen buttons, X and Y 12 bits each (-2047 to 2047),
 * wheel, and AC Pan on the Consumer page. */
static const uint8_t desc_12bit[] = {
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00,
  0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01, 0x95, 0x10, 0x75, 0x01, 0x81, 0x02,
  0x05, 0x01, 0x16, 0x01, 0xF8, 0x26, 0xFF, 0x07, 0x75, 0x0C, 0x95, 0x02, 0x09, 0x30, 0x09, 0x31,
  0x81, 0x06,
  0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x01, 0x09, 0x38, 0x81, 0x06,
  0x05, 0x0C, 0x0A, 0x38, 0x02, 0x95, 0x01, 0x81, 0x06,
  0xC0, 0xC0,
};

/* A keyboard with no report IDs whose keys are a bitmap (n-key
 * rollover): modifiers, then usages 4 to &65 one bit each. */
static const uint8_t desc_bitmap[] = {
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
  0x19, 0x04, 0x29, 0x65, 0x95, 0x62, 0x81, 0x02,
  0x95, 0x06, 0x81, 0x01,
  0xC0,
};

/* QEMU's usb-mouse, as it gave its descriptor on 18/12/2026 (USB serial
 * log, device 3): five buttons, three bits of padding, X, Y and the
 * wheel relative, no report IDs. */
static const uint8_t desc_qemu_mouse[] = {
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x05,
  0x15, 0x00, 0x25, 0x01, 0x95, 0x05, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x03, 0x81, 0x01,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03,
  0x81, 0x06, 0xC0, 0xC0,
};

/* QEMU's usb-tablet, as QEMU 8.2 gave its descriptor on 18/12/2026 (USB
 * serial log, device 4): five buttons, three bits of padding, X and Y
 * absolute 0 to 32767 in 16 bits each, the wheel relative. */
static const uint8_t desc_qemu_tablet[] = {
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x05,
  0x15, 0x00, 0x25, 0x01, 0x95, 0x05, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x03, 0x81, 0x01,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00, 0x26, 0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x7F,
  0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0x05, 0x01, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00,
  0x45, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xC0, 0xC0,
};

static void test_hidparse_qemu(void)
{
  hid_layout_t l;
  unsigned     b;
  int32_t      dx, dy, dz;
  uint32_t     fx, fy;

  CHECK(hid_parse(desc_qemu_mouse, sizeof desc_qemu_mouse, &l) && l.mouse && !l.tablet &&
        !l.numbered && l.x.offset == 8 && l.y.offset == 16 && l.wheel.offset == 24 &&
        l.button[0].offset == 0 && l.button[4].offset == 4, "HID parse: QEMU's usb-mouse");
  {
    const uint8_t press[] = { 0x01, 0x00, 0x00, 0x00 }, up[] = { 0x00, 0x00, 0x00, 0x00 };
    const uint8_t menu[] = { 0x04, 0x00, 0x00, 0x00 };
    CHECK(hid_mouse_from(&l, press, sizeof press, &b, &dx, &dy, &dz) && b == 1 && dx == 0 &&
          dy == 0, "HID parse: QEMU's usb-mouse, the left button pressed alone");
    CHECK(hid_mouse_from(&l, up, sizeof up, &b, &dx, &dy, &dz) && b == 0,
          "HID parse: QEMU's usb-mouse, let go");
    CHECK(hid_mouse_from(&l, menu, sizeof menu, &b, &dx, &dy, &dz) && b == 4,
          "HID parse: QEMU's usb-mouse, the middle button");
  }

  CHECK(!hid_parse(desc_qemu_tablet, sizeof desc_qemu_tablet, &l) && !l.mouse && l.tablet &&
        l.mouse_absolute && !l.numbered, "HID parse: QEMU's usb-tablet is an absolute pointer");
  CHECK(l.ax.offset == 8 && l.ax.size == 16 && l.ay.offset == 24 && l.ay.size == 16 &&
        l.ax_min == 0 && l.ax_max == 0x7FFF && l.ay_max == 0x7FFF && l.wheel.offset == 40 &&
        l.wheel.size == 8 && l.button[0].offset == 0 && l.button[2].offset == 2 &&
        l.button[4].offset == 4, "HID parse: the tablet's X and Y 16 bits from bit 8, the wheel at 40");
  {
    const uint8_t r[] = { 0x01, 0xFF, 0x7F, 0x00, 0x00, 0xFF };
    CHECK(hid_tablet_from(&l, r, sizeof r, &b, &fx, &fy, &dz) && b == 1 && fx == 65535 &&
          fy == 0 && dz == -1, "HID parse: the tablet at the top right, pressed, wheel -1");
  }
  {
    const uint8_t r[] = { 0x02, 0x00, 0x40, 0x00, 0x20, 0x00 };
    CHECK(hid_tablet_from(&l, r, sizeof r, &b, &fx, &fy, &dz) && b == 2 &&
          fx == (uint32_t)(0x4000LL * 65535 / 0x7FFF) && fy == (uint32_t)(0x2000LL * 65535 / 0x7FFF) &&
          dz == 0, "HID parse: the tablet half way across, a quarter down");
  }
  {
    hid_layout_t m;
    const uint8_t r[] = { 0x01, 0x00, 0x00, 0x00 };
    (void)hid_parse(desc_qemu_mouse, sizeof desc_qemu_mouse, &m);
    CHECK(!hid_tablet_from(&m, r, sizeof r, &b, &fx, &fy, &dz),
          "HID parse: a relative mouse is no tablet");
  }
}

static void test_hidparse(void)
{
  hid_layout_t l;
  unsigned     b;
  int32_t      dx, dy, dz;
  uint8_t      boot[8], out[8];

  CHECK(hid_parse(desc_combo, sizeof desc_combo, &l) && l.numbered && l.mouse && l.keyboard,
        "HID parse: a keyboard with a pointer");
  CHECK(l.mouse_id == 2 && l.x.offset == 8 && l.x.size == 8 && l.x.sign && l.y.offset == 16 &&
        l.wheel.offset == 24 && l.button[0].offset == 0 && l.button[2].offset == 2 &&
        l.button[3].size == 0, "HID parse: the pointer's report 2 laid out as the boot one");
  CHECK(l.keyboard_id == 1 && l.modifier[1].offset == 1 && l.keys.offset == 16 &&
        l.keys.size == 8 && l.keys_count == 6 && l.keys_usage_min == 0 && l.output_id == 1 &&
        l.output_bytes == 1 && l.led[1].offset == 1, "HID parse: the keyboard's report 1 and lights");
  {
    const uint8_t r[] = { 0x02, 0x05, 0xFB, 0x03, 0xFF };
    CHECK(hid_mouse_from(&l, r, sizeof r, &b, &dx, &dy, &dz) && b == 5 && dx == -5 && dy == 3 &&
          dz == -1, "HID parse: a mouse report: buttons 1 and 3, X -5, Y 3, wheel -1");
  }
  {
    const uint8_t r[] = { 0x01, 0x02, 0x00, 0x04, 0x05, 0, 0, 0, 0 };
    CHECK(!hid_mouse_from(&l, r, sizeof r, &b, &dx, &dy, &dz) &&
          hid_keyboard_from(&l, r, sizeof r, boot) && boot[0] == 0x02 && boot[2] == 0x04 &&
          boot[3] == 0x05 && boot[4] == 0, "HID parse: a keyboard report as the boot one");
  }
  CHECK(hid_leds_report(&l, 2, out, sizeof out) == 2 && out[0] == 1 && out[1] == 0x02,
        "HID parse: Caps Lock in output report 1");

  CHECK(hid_parse(desc_12bit, sizeof desc_12bit, &l) && l.mouse && !l.keyboard && l.mouse_id == 2,
        "HID parse: a 12-bit mouse");
  CHECK(l.x.offset == 16 && l.x.size == 12 && l.y.offset == 28 && l.y.size == 12 &&
        l.wheel.offset == 40 && l.wheel.size == 8 && l.button[1].offset == 1,
        "HID parse: X at bit 16 and Y at bit 28, 12 bits each, wheel at 40");
  {
    /* X +5, Y -3, the second button: what the boot reading took for
     * buttons 0, X 2 and Y 5 */
    const uint8_t r[] = { 0x02, 0x02, 0x00, 0x05, 0xD0, 0xFF, 0x00, 0x00 };
    CHECK(hid_mouse_from(&l, r, sizeof r, &b, &dx, &dy, &dz) && b == 2 && dx == 5 && dy == -3 &&
          dz == 0, "HID parse: 12-bit X +5 and Y -3, sign extended");
  }
  {
    const uint8_t r[] = { 0x02, 0x00, 0x00, 0x00, 0x08, 0x80, 0x01 };   /* X -2048+... */
    CHECK(hid_mouse_from(&l, r, sizeof r, &b, &dx, &dy, &dz) && dx == -2048 && dy == 0x800 - 0x1000 + 0 &&
          dz == 1, "HID parse: 12-bit extremes; the wheel");
  }
  CHECK(l.pan.offset == 48 && l.pan.size == 8 && l.pan.sign,
        "HID parse: the sideways wheel (Consumer AC Pan) at bit 48, 8 bits, signed");
  {
    const uint8_t r[] = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF };   /* pan -1: left */
    const uint8_t q[] = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02 };   /* wheel 1, pan 2 */
    const uint8_t o[] = { 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05 };   /* another report */
    CHECK(hid_pan_from(&l, r, sizeof r) == -1 && hid_pan_from(&l, q, sizeof q) == 2 &&
          hid_mouse_from(&l, q, sizeof q, &b, &dx, &dy, &dz) && dz == 1 &&
          hid_pan_from(&l, o, sizeof o) == 0,
          "HID parse: AC Pan read from the pointer's report only, beside the wheel");
  }
  {
    hid_layout_t c;
    const uint8_t r[] = { 0x02, 0x00, 0x00, 0x00, 0x05 };
    CHECK(hid_parse(desc_combo, sizeof desc_combo, &c) && c.pan.size == 0 &&
          hid_pan_from(&c, r, sizeof r) == 0, "HID parse: a mouse with no AC Pan turns no sideways wheel");
  }
  {
    const uint8_t r[] = { 0x02, 0x00, 0x00, 0x01 };                     /* short: the rest is 0 */
    CHECK(hid_mouse_from(&l, r, sizeof r, &b, &dx, &dy, &dz) && dx == 1 && dy == 0 && dz == 0,
          "HID parse: a short report reads 0 for what is missing");
  }

  CHECK(hid_parse(desc_bitmap, sizeof desc_bitmap, &l) && l.keyboard && !l.numbered && !l.mouse &&
        l.bitmap.offset == 8 && l.bitmap_usage_min == 4 && l.bitmap_count == 0x62,
        "HID parse: a bitmap keyboard");
  {
    uint8_t r[14] = { 0x20 };                                           /* right shift */
    r[1] = 0x01;                                                        /* usage 4, 'a' */
    r[1 + (0x28 - 4) / 8] |= (uint8_t)(1u << ((0x28 - 4) % 8));         /* Return */
    CHECK(hid_keyboard_from(&l, r, sizeof r, boot) && boot[0] == 0x20 && boot[2] == 0x04 &&
          boot[3] == 0x28 && boot[4] == 0, "HID parse: bitmap keys into the boot report");
  }
  {
    static const uint8_t bad[] = { 0x85, 0x00 };
    CHECK(!hid_parse(bad, sizeof bad, &l), "HID parse: report ID 0 refused");
  }
}

/* --- L2CAP and HID -------------------------------------------------------- */

static uint8_t ids = 0x10;

/* A signalling command from the device, as one ACL packet. */
static void sig_in(uint8_t code, uint8_t id, const uint8_t *d, size_t n)
{
  uint8_t f[64];

  put16(f, (unsigned)(4 + n));
  put16(f + 2, 0x0001);
  f[4] = code; f[5] = id; put16(f + 6, (unsigned)n);
  memcpy(f + 8, d, n);
  l2cap_acl_in(the_conn.handle, 2, f, 8 + n);
}

/* The last signalling command we sent: its code, and its data. */
static const uint8_t *sig_out(unsigned i, uint8_t *code)
{
  const uint8_t *f = sent[i] + 2;
  if (get16(f + 2) != 0x0001) { *code = 0; return NULL; }
  *code = f[4];
  return f + 8;
}

static void data_in(uint16_t cid, const uint8_t *d, size_t n)
{
  uint8_t f[300];
  put16(f, (unsigned)n);
  put16(f + 2, cid);
  memcpy(f + 4, d, n);
  l2cap_acl_in(the_conn.handle, 2, f, 4 + n);
}

/* The device opens a channel to us on psm with its CID theirs; ours back. */
static uint16_t incoming(uint16_t psm, uint16_t theirs)
{
  uint8_t        d[12], code;
  const uint8_t *r;
  uint16_t       ours;
  unsigned       first = sent_count;

  put16(d, psm); put16(d + 2, theirs);
  sig_in(0x02, ids++, d, 4);
  CHECK(sent_count == first + 2, "L2CAP: Connection Response and our Configuration Request");
  r = sig_out(first, &code);
  CHECK(code == 0x03 && get16(r + 2) == theirs && get16(r + 4) == 0, "L2CAP: Connection Response, success");
  ours = get16(r);
  r = sig_out(first + 1, &code);
  CHECK(code == 0x04 && get16(r) == theirs && get16(r + 2) == 0, "L2CAP: Configuration Request to their CID");
  /* their request, with an MTU option, which is taken as it is */
  put16(d, ours); put16(d + 2, 0); d[4] = 0x01; d[5] = 2; put16(d + 6, 672);
  sig_in(0x04, ids++, d, 8);
  r = sig_out(sent_count - 1, &code);
  CHECK(code == 0x05 && get16(r) == theirs && get16(r + 4) == 0, "L2CAP: Configuration Response, success");
  /* their answer to ours */
  put16(d, ours); put16(d + 2, 0); put16(d + 4, 0);
  sig_in(0x05, sent[first + 1][2 + 5], d, 6);
  return ours;
}

static void test_hid_incoming(void)
{
  uint16_t ctrl, intr;
  uint8_t  rep[10] = { 0xA1, 0x01, 0x00, 0x00, 0x04, 0, 0, 0, 0, 0 };
  uint8_t  mouse[5] = { 0xA1, 0x02, 0x01, 0x05, 0xFB };
  uint8_t  frag[16];

  sent_count = 0;
  hid_start();
  /* a device whose descriptor was kept when it was paired */
  memcpy(kept_desc, desc_combo, sizeof desc_combo);
  kept_len = sizeof desc_combo;
  ctrl = incoming(0x0011, 0x0070);
  intr = incoming(0x0013, 0x0071);
  CHECK(ctrl != 0 && intr != 0 && ctrl != intr && ctrl >= 0x40, "L2CAP: two dynamic CIDs");
  /* both open: SET_PROTOCOL report on control, to their control CID */
  CHECK(get16(sent[sent_count - 1] + 2 + 2) == 0x0070 && sent[sent_count - 1][2 + 4] == 0x71,
        "HID: SET_PROTOCOL report on the control channel (its descriptor kept)");
  CHECK(hid_kinds(&the_conn.addr) != 0, "HID: the session is open");
  data_in(intr, rep, sizeof rep);
  CHECK(kbd_reports == 1 && last_kbd[2] == 0x04, "HID: a keyboard report by its descriptor ('a')");
  data_in(intr, mouse, sizeof mouse);
  CHECK(mouse_moves == 1 && moved_buttons == 1 && moved_dx == 5 && moved_dy == -5,
        "HID: a mouse report by its descriptor");
  /* a keyboard report in two ACL fragments */
  put16(frag, sizeof rep); put16(frag + 2, intr); memcpy(frag + 4, rep, 4);
  l2cap_acl_in(the_conn.handle, 2, frag, 8);
  rep[4] = 0x05;
  l2cap_acl_in(the_conn.handle, 1, rep + 4, 6);
  CHECK(kbd_reports == 2 && last_kbd[2] == 0x05, "L2CAP: a report reassembled from two fragments");
  /* Caps Lock: the lights go out on the interrupt channel after the pump */
  rep[4] = 0x39;
  data_in(intr, rep, sizeof rep);
  sent_count = 0;
  hid_after_pump();
  CHECK(sent_count == 1 && get16(sent[0] + 2 + 2) == 0x0071 && sent[0][2 + 4] == 0xA2 &&
        sent[0][2 + 5] == 0x01 && sent[0][2 + 6] == 0x02, "HID: Caps Lock light, DATA output report 1");
  /* the device closes its interrupt channel */
  {
    uint8_t d[4];
    put16(d, intr); put16(d + 2, 0x0071);
    sent_count = 0;
    sig_in(0x06, ids++, d, 4);
    CHECK(sent_count >= 1 && sent[0][2 + 4] == 0x07, "L2CAP: Disconnection Response");
    CHECK(hid_kinds(&the_conn.addr) == 0, "HID: the session ends with a channel");
  }
  /* a PSM nobody has */
  {
    uint8_t d[4], code;
    const uint8_t *r;
    put16(d, 0x001F); put16(d + 2, 0x0080);
    sent_count = 0;
    sig_in(0x02, ids++, d, 4);
    r = sig_out(0, &code);
    CHECK(code == 0x03 && get16(r + 4) == 0x0002, "L2CAP: an unknown PSM refused (PSM not supported)");
  }
}

/* A game controller paired before: its descriptor is no keyboard's or
 * mouse's, so it goes to the Joystick module, report mode, its reports
 * after it, and its going when a channel closes. */
extern int joy_adds, joy_reports, joy_removes;
extern uint8_t joy_last[64];
extern size_t joy_last_len;
static void test_hid_gamepad(void)
{
  static const uint8_t pad_desc[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x05, 0x09, 0x19, 0x01, 0x29, 0x08, 0x15, 0x00, 0x25,
    0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00,
    0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02, 0xC0
  };
  uint16_t ctrl, intr;
  uint8_t  rep[4] = { 0xA1, 0x05, 0x80, 0x7F };
  int      report_mode = 0;

  memcpy(kept_desc, pad_desc, sizeof pad_desc);
  kept_len = sizeof pad_desc;
  joy_adds = joy_reports = joy_removes = 0;
  sent_count = 0;
  ctrl = incoming(0x0011, 0x0074);
  intr = incoming(0x0013, 0x0075);
  for (unsigned i = 0; i < sent_count; i++)
    if (get16(sent[i] + 2 + 2) == 0x0074 && sent[i][2 + 4] == 0x71)
      report_mode = 1;
  CHECK(ctrl != 0 && intr != 0 && joy_adds == 1 && report_mode,
        "HID: a game controller goes to the Joystick module, in report mode");
  data_in(intr, rep, sizeof rep);
  CHECK(joy_reports == 1 && joy_last_len == 3 && joy_last[0] == 0x05 && joy_last[2] == 0x7F,
        "HID: its report goes to the Joystick module as it came");
  {
    uint8_t d[4];
    put16(d, intr); put16(d + 2, 0x0075);
    sig_in(0x06, ids++, d, 4);
  }
  CHECK(joy_removes == 1, "HID: the controller's going is told to the Joystick module");
  kept_len = 0;
}

/* A paired device with no descriptor kept: its record is asked for; with
 * no answer, boot reports as before. */
static void test_hid_no_descriptor(void)
{
  uint16_t ctrl, intr;
  uint8_t  mouse[6] = { 0xA1, 0x02, 0x02, 0x03, 0xFD, 0x00 };
  uint8_t  code;
  int      sdp_asked = 0, boot = 0, reports0 = mouse_reports, moves0 = mouse_moves;

  kept_len = 0;
  sent_count = 0;
  ctrl = incoming(0x0011, 0x0072);
  intr = incoming(0x0013, 0x0073);
  for (unsigned i = 0; i < sent_count; i++) {
    const uint8_t *r = sig_out(i, &code);
    if (code == 0x02 && get16(r) == 0x0001)
      sdp_asked = 1;
  }
  CHECK(ctrl != 0 && intr != 0 && sdp_asked, "HID: no descriptor kept: SDP asked for its record");
  data_in(intr, mouse, sizeof mouse);
  CHECK(mouse_reports == reports0 && mouse_moves == moves0, "HID: reports dropped while the record is read");
  sent_count = 0;
  fake_now += 6000000u;
  hid_after_pump();
  for (unsigned i = 0; i < sent_count; i++)
    if (get16(sent[i] + 2 + 2) == 0x0072 && sent[i][2 + 4] == 0x70)
      boot = 1;
  CHECK(boot, "HID: no record: SET_PROTOCOL boot");
  data_in(intr, mouse, sizeof mouse);
  CHECK(mouse_reports == reports0 + 1 && last_mouse[1] == 3 && last_mouse[2] == 0xFD, "HID: then boot reports");
  {
    uint8_t d[4];
    put16(d, intr); put16(d + 2, 0x0073);
    sig_in(0x06, ids++, d, 4);
  }
}

/* --- SDP, then HID made by us --------------------------------------------- */

static void test_sdp_then_hid(void)
{
  uint8_t        d[16], code;
  const uint8_t *r, *f;
  uint16_t       sdp_ours;
  uint8_t        rsp[128];
  size_t         n = 0, list;
  static const char name[] = "Test Keyboard";

  sent_count = 0;
  sdp_start();
  hid_done_ok = -1;
  hid_connect(&the_conn);
  r = sig_out(0, &code);
  CHECK(code == 0x02 && get16(r) == 0x0001, "SDP: Connection Request to PSM 1");
  sdp_ours = get16(r + 2);
  put16(d, 0x0050); put16(d + 2, sdp_ours); put16(d + 4, 0); put16(d + 6, 0);
  sig_in(0x03, sent[0][2 + 5], d, 8);
  r = sig_out(1, &code);
  CHECK(code == 0x04 && get16(r) == 0x0050, "SDP: our Configuration Request");
  put16(d, sdp_ours); put16(d + 2, 0);
  sig_in(0x04, ids++, d, 4);
  put16(d, sdp_ours); put16(d + 2, 0); put16(d + 4, 0);
  sig_in(0x05, sent[1][2 + 5], d, 6);
  /* the request: PDU 6, parameter length 16, UUID &1124, attributes &0100 and &0206 */
  f = sent[sent_count - 1] + 2;
  CHECK(get16(f + 2) == 0x0050 && f[4] == 0x06 && get16(f + 7) == 0x1600 /* big-endian 22 */,
        "SDP: ServiceSearchAttributeRequest, parameter length 22");
  CHECK(f[4 + 7] == 0x19 && f[4 + 8] == 0x11 && f[4 + 9] == 0x24, "SDP: for the HID service, &1124");
  CHECK(f[4 + 12] == 0x35 && f[4 + 13] == 0x0C && f[4 + 17] == 0x09 && f[4 + 18] == 0x02 &&
        f[4 + 19] == 0x05 && f[4 + 24] == 0x02 && f[4 + 25] == 0x0D,
        "SDP: asks for HIDReconnectInitiate &0205 and HIDNormallyConnectable &020D too");
  /* the answer: one record with the name and the 12-bit mouse's
   * descriptor, in two pieces joined by a continuation state */
  {
    uint8_t al[160];
    size_t  m = 0, cut;
    al[m++] = 0x35; list = m++;
    al[m++] = 0x35; size_t rec = m++;
    al[m++] = 0x09; al[m++] = 0x01; al[m++] = 0x00;
    al[m++] = 0x25; al[m++] = (uint8_t)(sizeof name - 1); memcpy(al + m, name, sizeof name - 1); m += sizeof name - 1;
    al[m++] = 0x09; al[m++] = 0x02; al[m++] = 0x05;
    al[m++] = 0x28; al[m++] = 0x00;         /* HIDReconnectInitiate: boolean false */
    al[m++] = 0x09; al[m++] = 0x02; al[m++] = 0x06;
    al[m++] = 0x35; al[m++] = (uint8_t)(2 + 2 + 2 + sizeof desc_12bit);
    al[m++] = 0x35; al[m++] = (uint8_t)(2 + 2 + sizeof desc_12bit);
    al[m++] = 0x08; al[m++] = 0x22;
    al[m++] = 0x25; al[m++] = sizeof desc_12bit; memcpy(al + m, desc_12bit, sizeof desc_12bit); m += sizeof desc_12bit;
    al[m++] = 0x09; al[m++] = 0x02; al[m++] = 0x0D;
    al[m++] = 0x28; al[m++] = 0x01;         /* HIDNormallyConnectable: boolean true */
    al[rec] = (uint8_t)(m - rec - 1);
    al[list] = (uint8_t)(m - list - 1);
    cut = 40;
    /* the first piece, continuation state 2 bytes &AB &CD */
    rsp[n++] = 0x07; rsp[n++] = 0; rsp[n++] = 1; n += 2;
    rsp[n++] = 0; rsp[n++] = (uint8_t)cut;
    memcpy(rsp + n, al, cut); n += cut;
    rsp[n++] = 2; rsp[n++] = 0xAB; rsp[n++] = 0xCD;
    rsp[3] = (uint8_t)((n - 5) >> 8); rsp[4] = (uint8_t)(n - 5);
    sent_count = 0;
    desc_keeps = 0;
    data_in(sdp_ours, rsp, n);
    f = sent[sent_count - 1] + 2;
    CHECK(sent_count == 1 && f[4] == 0x06 && f[6] == 2 && get16(f + 7) == 0x1800 &&
          f[4 + 5 + 21] == 2 && f[4 + 5 + 22] == 0xAB && f[4 + 5 + 23] == 0xCD,
          "SDP: the request again, transaction 2, with the continuation state");
    /* the rest, no continuation */
    n = 0;
    rsp[n++] = 0x07; rsp[n++] = 0; rsp[n++] = 2; n += 2;
    rsp[n++] = 0; rsp[n++] = (uint8_t)(m - cut);
    memcpy(rsp + n, al + cut, m - cut); n += m - cut;
    rsp[n++] = 0;
    rsp[3] = (uint8_t)((n - 5) >> 8); rsp[4] = (uint8_t)(n - 5);
  }
  sent_count = 0;
  data_in(sdp_ours, rsp, n);
  CHECK(strcmp(sdp_service_name(), name) == 0, "SDP: the service's name");
  CHECK(sdp_descriptor_length() == sizeof desc_12bit, "SDP: the report descriptor's length");
  CHECK(desc_keeps == 1 && kept_len == sizeof desc_12bit &&
        memcmp(kept_desc, desc_12bit, sizeof desc_12bit) == 0, "HID: the descriptor kept on the card");
  CHECK(sdp_hid_flags() == HID_NORMALLY_CONNECTABLE,
        "SDP: HIDReconnectInitiate false and HIDNormallyConnectable true read (RECONNECT_HOST)");
  CHECK(noted_hid == HID_NORMALLY_CONNECTABLE, "HID: what the record said is kept in the store");
  /* then the HID control channel is asked for */
  {
    int found = 0;
    for (unsigned i = 0; i < sent_count; i++) {
      r = sig_out(i, &code);
      if (code == 0x02 && get16(r) == 0x0011)
        found = 1;
    }
    CHECK(found, "HID: control channel asked for after SDP");
  }
}

/* --- inquiry -------------------------------------------------------------- */

static void test_inquiry(void)
{
  uint8_t e[1 + 14 + 240];
  static const char name[] = "Logi K380";

  inquiry_reset();
  (void)inquiry_start(5);
  memset(e, 0, sizeof e);
  e[0] = 1;
  e[1] = 0x66; e[2] = 0x55; e[3] = 0x44; e[4] = 0x33; e[5] = 0x22; e[6] = 0x11;
  e[7] = 0x01;                              /* R1 */
  e[9] = 0x40; e[10] = 0x05; e[11] = 0x00;  /* keyboard */
  e[12] = 0x34; e[13] = 0x12;
  e[14] = (uint8_t)-58;
  e[15] = (uint8_t)(1 + sizeof name - 1); e[16] = 0x09; memcpy(e + 17, name, sizeof name - 1);
  inquiry_event(HCI_EV_EXTENDED_INQUIRY_RESULT, e, sizeof e);
  CHECK(inquiry_count() == 1, "inquiry: one device");
  CHECK(strcmp(inquiry_found(0)->name, name) == 0, "inquiry: the name from the EIR");
  CHECK(inquiry_found(0)->rssi == -58 && inquiry_found(0)->has_rssi, "inquiry: RSSI");
  CHECK(strcmp(inquiry_class_text(inquiry_found(0)->cod), "keyboard") == 0, "inquiry: class says keyboard");
  CHECK(inquiry_found(0)->addr.b[5] == 0x11, "inquiry: address least significant byte first");
  /* a second, named only by Remote Name Request after the inquiry */
  {
    uint8_t r[1 + 14];
    memset(r, 0, sizeof r);
    r[0] = 1; r[1] = 0xAA; r[7] = 1; r[9] = 0x80; r[10] = 0x05; r[14] = (uint8_t)-70;
    inquiry_event(HCI_EV_INQUIRY_RESULT_WITH_RSSI, r, sizeof r);
  }
  inquiry_event(HCI_EV_INQUIRY_COMPLETE, (const uint8_t *)"\0", 1);
  CHECK(inquiry_busy(), "inquiry: names being asked for");
  {
    uint8_t rn[1 + 6 + 248];
    memset(rn, 0, sizeof rn);
    rn[1] = 0xAA;
    memcpy(rn + 7, "MX Anywhere", 11);
    inquiry_event(HCI_EV_REMOTE_NAME, rn, sizeof rn);
  }
  CHECK(inquiry_count() == 2 && strcmp(inquiry_found(1)->name, "MX Anywhere") == 0,
        "inquiry: Remote Name Request's answer");
  CHECK(strcmp(inquiry_class_text(inquiry_found(1)->cod), "mouse") == 0, "inquiry: class says mouse");
  inquiry_after_pump();
  CHECK(!inquiry_busy(), "inquiry: finished once every name is in");
}

/* A phone asks this machine what it offers, as Android does after
 * pairing: SDP is accepted and every search answered with none. */
static void test_sdp_server(void)
{
  uint16_t ours;
  static const uint8_t ssa[] = { 0x06, 0x12, 0x34, 0x00, 0x0F, 0x35, 0x03, 0x19, 0x11, 0x24,
                                 0xFF, 0xFF, 0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x00 };
  const uint8_t *f;

  sdp_start();
  ours = incoming(0x0001, 0x0090);
  CHECK(ours != 0, "SDP server: a phone's connection to PSM 1 accepted");
  sent_count = 0;
  data_in(ours, ssa, sizeof ssa);
  f = sent[0] + 2;
  CHECK(sent_count == 1 && get16(f + 2) == 0x0090 && f[4] == 0x07 && f[5] == 0x12 && f[6] == 0x34 &&
        f[8] == 5 && f[10] == 2 && f[11] == 0x35 && f[12] == 0x00 && f[13] == 0,
        "SDP server: ServiceSearchAttribute answered with an empty list, same transaction");
}

/* --- an incoming channel over a link not yet encrypted ------------------ */

/* The device opens HID control before the link is encrypted: the answer
 * is pending (result 1, status 1, Core Vol 3 Part A 4.3), the link is
 * secured (conn_secure), and when the encryption comes the success
 * response and our configuration follow; when it does not, security
 * block (result 3). */
static void test_pending_security(void)
{
  uint8_t        d[8], code;
  const uint8_t *r;
  uint16_t       ours;

  l2cap_reset();
  hid_start();
  sdp_start();
  the_conn.encrypted = false;
  secures = 0;
  sent_count = 0;
  put16(d, 0x0011); put16(d + 2, 0x0070);
  sig_in(0x02, 0x41, d, 4);
  CHECK(sent_count == 1, "L2CAP: only a Connection Response until the link is secure");
  r = sig_out(0, &code);
  CHECK(code == 0x03 && get16(r + 2) == 0x0070 && get16(r + 4) == 1 && get16(r + 6) == 1,
        "L2CAP: Connection Response pending, authentication pending");
  CHECK(sent[0][2 + 5] == 0x41, "L2CAP: the pending response carries the request's identifier");
  ours = get16(r);
  CHECK(ours >= 0x40, "L2CAP: a CID was given with the pending response");
  CHECK(secures == 1, "conn_secure asked to authenticate and encrypt the link");
  /* SDP is let through unencrypted (l2cap_core.c: "if not SDP") */
  sent_count = 0;
  put16(d, 0x0001); put16(d + 2, 0x0071);
  sig_in(0x02, 0x42, d, 4);
  r = sig_out(0, &code);
  CHECK(code == 0x03 && get16(r + 4) == 0, "L2CAP: SDP's channel is not held for encryption");
  /* the encryption comes on */
  sent_count = 0;
  the_conn.encrypted = true;
  l2cap_link_secured(&the_conn, true);
  CHECK(sent_count == 2, "L2CAP: once secure, the success response and our Configuration Request");
  r = sig_out(0, &code);
  CHECK(code == 0x03 && get16(r) == ours && get16(r + 2) == 0x0070 && get16(r + 4) == 0 &&
        sent[0][2 + 5] == 0x41, "L2CAP: Connection Response success, same identifier and CID");
  r = sig_out(1, &code);
  CHECK(code == 0x04 && get16(r) == 0x0070, "L2CAP: Configuration Request to their CID");
  /* and the same request refused when the link cannot be secured */
  l2cap_reset();
  the_conn.encrypted = false;
  sent_count = 0;
  put16(d, 0x0013); put16(d + 2, 0x0072);
  sig_in(0x02, 0x43, d, 4);
  sent_count = 0;
  l2cap_link_secured(&the_conn, false);
  r = sig_out(0, &code);
  CHECK(sent_count == 1 && code == 0x03 && get16(r + 2) == 0x0072 && get16(r + 4) == 3,
        "L2CAP: security block when the link could not be secured");
  the_conn.encrypted = true;
  l2cap_reset();
}

/* --- the host's reconnection (profiles/input/device.c) ------------------ */

static void test_host_reconnect(void)
{
  uint16_t       ctrl, intr;
  uint8_t        d[4], code;
  const uint8_t *r;

  l2cap_reset();
  hid_reset();
  hid_start();
  paired = true;
  the_pair.hid = HID_KNOWN | HID_RECONNECT_INITIATE | HID_NORMALLY_CONNECTABLE;   /* RECONNECT_ANY */
  fake_now = 1000000000ull;
  sent_count = 0;
  ctrl = incoming(0x0011, 0x0070);
  intr = incoming(0x0013, 0x0071);
  CHECK(hid_kinds(&the_conn.addr) != 0, "HID: session open before the drop");
  /* the link goes */
  conn_present = 0;
  connects = 0;
  hid_disconnected(&the_conn);
  l2cap_disconnected(&the_conn);
  CHECK(hid_kinds(&the_conn.addr) == 0, "HID: session gone with the link");
  fake_now += 29000000ull;
  hid_after_pump();
  CHECK(connects == 0, "HID: no attempt before 30 s");
  fake_now += 1000000ull;
  hid_after_pump();
  CHECK(connects == 1, "HID: the first reconnection 30 s after the drop");
  for (unsigned i = 0; i < 7; i++) {
    fake_now += 30000000ull;
    hid_after_pump();
  }
  CHECK(connects == 6, "HID: at most six attempts (3 minutes), then the host stops");
  /* a reconnection that gets through: connected, secured, then the channels */
  hid_reset();
  l2cap_reset();
  conn_present = 1;
  connects = 0;
  sent_count = 0;
  ctrl = incoming(0x0011, 0x0070);
  intr = incoming(0x0013, 0x0071);
  hid_disconnected(&the_conn);
  l2cap_disconnected(&the_conn);
  the_conn.outgoing = true;
  conn_present = 0;
  fake_now += 30000000ull;
  hid_after_pump();
  CHECK(connects == 1, "HID: reconnecting again after a new drop");
  conn_present = 1;
  secures = 0;
  hid_connected(&the_conn);
  CHECK(secures == 1, "HID: a connection of ours is secured before the channels");
  sent_count = 0;
  hid_secured(&the_conn, true);
  r = sig_out(0, &code);
  CHECK(sent_count == 1 && code == 0x02 && get16(r) == 0x0011,
        "HID: the control channel asked for once the link is secure");
  /* a device the host may not reconnect (RECONNECT_DEVICE, the default) */
  hid_reset();
  l2cap_reset();
  the_pair.hid = HID_KNOWN | HID_RECONNECT_INITIATE;
  conn_present = 1;
  sent_count = 0;
  ctrl = incoming(0x0011, 0x0070);
  intr = incoming(0x0013, 0x0071);
  conn_present = 0;
  connects = 0;
  hid_disconnected(&the_conn);
  fake_now += 60000000ull;
  hid_after_pump();
  CHECK(connects == 0, "HID: a device that reconnects itself is left to it");
  (void)ctrl; (void)intr; (void)d;
  conn_present = 1;
  the_pair.hid = 0;
  hid_reset();
  l2cap_reset();
}

/* --- the Security Manager's arithmetic ----------------------------------- */

static void hex(const char *s, uint8_t *out, size_t n)
{
  for (size_t i = 0; i < n; i++) {
    unsigned v;
    sscanf(s + 2 * i, "%2x", &v);
    out[i] = (uint8_t)v;
  }
}

static void test_crypto(void)
{
  uint8_t key[16], in[16], out[16], want[16], m[64];

  /* FIPS 197 C.1 */
  hex("000102030405060708090a0b0c0d0e0f", key, 16);
  hex("00112233445566778899aabbccddeeff", in, 16);
  hex("69c4e0d86a7b0430d8cdb78070b4c55a", want, 16);
  aes128_encrypt(key, in, out);
  CHECK(memcmp(out, want, 16) == 0, "AES-128: FIPS 197 C.1");
  /* RFC 4493 4: the four examples */
  hex("2b7e151628aed2a6abf7158809cf4f3c", key, 16);
  hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710", m, 64);
  hex("bb1d6929e95937287fa37d129b756746", want, 16);
  aes_cmac(key, m, 0, out);
  CHECK(memcmp(out, want, 16) == 0, "AES-CMAC: RFC 4493 example 1 (empty)");
  hex("070a16b46b4d4144f79bdd9dd04a287c", want, 16);
  aes_cmac(key, m, 16, out);
  CHECK(memcmp(out, want, 16) == 0, "AES-CMAC: RFC 4493 example 2 (16 bytes)");
  hex("dfa66747de9ae63030ca32611497c827", want, 16);
  aes_cmac(key, m, 40, out);
  CHECK(memcmp(out, want, 16) == 0, "AES-CMAC: RFC 4493 example 3 (40 bytes)");
  hex("51f0bebf7e3b9d92fc49741779363cfe", want, 16);
  aes_cmac(key, m, 64, out);
  CHECK(memcmp(out, want, 16) == 0, "AES-CMAC: RFC 4493 example 4 (64 bytes)");
  /* Core Vol 3 Part H 2.2.3 c1 and 2.2.4 s1 examples, written least
   * significant byte first as the PDUs carry them */
  {
    uint8_t k[16], r[16], preq[7], pres[7], ia[6], ra[6], r1[16], r2[16], res[16];
    memset(k, 0, 16);
    hex("e02e70c64e2788630e6fad5621d58357", r, 16);          /* 0x5783D52156AD6F0E6388274EC6702EE0 */
    hex("01010000100707", preq, 7);                            /* 0x07071000000101 */
    hex("02030000080005", pres, 7);                            /* 0x05000800000302 */
    hex("a6a5a4a3a2a1", ia, 6);                                /* 0xA1A2A3A4A5A6 */
    hex("b6b5b4b3b2b1", ra, 6);                                /* 0xB1B2B3B4B5B6 */
    hex("863bf1bec54da7d2ea888987ef3f1e1e", want, 16);         /* 0x1e1e3fef878988ead2a74dc5bef13b86 */
    smp_c1(k, r, preq, pres, 1, ia, 0, ra, res);
    CHECK(memcmp(res, want, 16) == 0, "SMP c1: the specification's example");
    hex("8877665544332211090a0b0c0d0e0f00", r1, 16);          /* 0x000F0E0D0C0B0A091122334455667788 */
    hex("00ffeeddccbbaa990807060504030201", r2, 16);          /* 0x010203040506070899AABBCCDDEEFF00 */
    hex("62a06d79ae16425b9bf4b0e8f0e11f9a", want, 16);         /* 0x9a1fe1f0e8b0f49b5b4216ae796da062 */
    smp_s1(k, r1, r2, res);
    CHECK(memcmp(res, want, 16) == 0, "SMP s1: the specification's example");
  }
}

/* --- Low Energy ------------------------------------------------------------ */

/* The last frame sent on an LE link's fixed channel cid: its payload. */
static const uint8_t *le_out(uint16_t cid, size_t *n)
{
  for (int i = (int)sent_count - 1; i >= 0; i--) {
    const uint8_t *f = sent[i] + 2;
    if (get16(f + 2) == cid) {
      *n = get16(f);
      return f + 4;
    }
  }
  *n = 0;
  return NULL;
}

/* A frame from the device on a fixed channel. */
static void le_in(leconn_t *c, uint16_t cid, const uint8_t *d, size_t n)
{
  uint8_t f[300];
  put16(f, (unsigned)n);
  put16(f + 2, cid);
  memcpy(f + 4, d, n);
  le_acl_in(c->handle, 2, f, 4 + n);
}

static leconn_t *le_connection_complete(uint16_t handle, const leaddr_t *a)
{
  uint8_t e[18];                            /* 7.7.65.1: 18 bytes after the subevent code */
  memset(e, 0, sizeof e);
  e[0] = 0; put16(e + 1, handle); e[3] = 0; e[4] = a->type; memcpy(e + 5, a->addr.b, 6);
  put16(e + 11, 0x18); put16(e + 13, 0); put16(e + 15, 0x2A);
  le_event(0x01, e, sizeof e);
  return le_by_handle(handle);
}

static void test_le_scan(void)
{
  uint8_t  ev[64];
  size_t   n = 0;
  static const char name[] = "BLE Keyboard";

  le_setup();
  cmd_count = 0;
  fake_now = 5000000000ull;
  CHECK(le_discover_start(10), "LE: an active scan starts");
  CHECK(cmd_find(0x200B) >= 0 && cmd_params[cmd_find(0x200B)][0] == 1 && cmd_find(0x200C) >= 0,
        "LE: Set Scan Parameters (active) and Set Scan Enable");
  /* one advertising report: ADV_IND, random address, name, appearance keyboard, HID UUID */
  ev[n++] = 1;                              /* reports */
  ev[n++] = 0x00; ev[n++] = 1;
  memcpy(ev + n, "\x11\x22\x33\x44\x55\xC6", 6); n += 6;
  ev[n++] = 0;                              /* length, filled below */
  {
    size_t d = n;
    ev[n++] = 2; ev[n++] = 0x01; ev[n++] = 0x06;
    ev[n++] = 3; ev[n++] = 0x19; ev[n++] = 0xC1; ev[n++] = 0x03;
    ev[n++] = 3; ev[n++] = 0x03; ev[n++] = 0x12; ev[n++] = 0x18;
    ev[n++] = (uint8_t)(1 + sizeof name - 1); ev[n++] = 0x09; memcpy(ev + n, name, sizeof name - 1); n += sizeof name - 1;
    ev[d - 1] = (uint8_t)(n - d);
  }
  ev[n++] = (uint8_t)-55;
  le_event(0x02, ev, n);
  CHECK(le_found_count() == 1 && le_found(0)->appearance == 0x03C1 && le_found(0)->hid &&
        le_found(0)->connectable && le_found(0)->rssi == -55 && strcmp(le_found(0)->name, name) == 0,
        "LE: the advertising report's address, name, appearance, HID service and RSSI");
  cmd_count = 0;
  fake_now += 11000000ull;
  le_after_pump();
  CHECK(!le_discovering() && cmd_find(0x200C) >= 0 && cmd_params[cmd_find(0x200C)][0] == 0,
        "LE: the scan ends after its time");
}

/* The responder of a legacy pairing, played by the test with the same
 * c1 and s1 (which the specification's vectors checked above). */
static void test_le_pair_legacy_and_hog(void)
{
  leaddr_t        a = { { { 0x11, 0x22, 0x33, 0x44, 0x55, 0xC6 } }, 1 };
  leconn_t       *c;
  const uint8_t  *o;
  size_t          n;
  uint8_t         preq[7], pres[7], ia[7], ra[7], srand[16], sconf[16], mrand[16], mconf[16], tk[16], stk[16], d[64];
  uint8_t         rsp[7] = { 0x02, 0x03, 0x00, 0x01, 0x10, 0x00, 0x03 };   /* NoInputNoOutput, bonding, no SC, keys enc+id */

  le_bonded = false;
  bonds_kept = 0;
  sent_count = 0;
  cmd_count = 0;
  CHECK(hog_pair_start(&a), "HOG: pairing starts");
  CHECK(cmd_find(0x2018) >= 0 && cmd_find(0x200D) >= 0 && cmd_params[cmd_find(0x200D)][5] == 1 &&
        memcmp(cmd_params[cmd_find(0x200D)] + 6, a.addr.b, 6) == 0,
        "LE: random numbers fetched, then Create Connection to the random address");
  c = le_connection_complete(0x0040, &a);
  CHECK(c != NULL && c->state == LE_UP, "LE: Connection Complete makes the link");
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 7 && o[0] == 0x01 && o[1] == 0x01 && o[2] == 0 && o[3] == 0x2D && o[4] == 16 &&
        o[5] == 0x05 && o[6] == 0x07,
        "SMP: Pairing Request as Linux's: DisplayYesNo, bonding+MITM+SC+CT2, 16, gives enc+sign, asks enc+id+sign");
  memcpy(preq, o, 7);
  memcpy(pres, rsp, 7);
  le_in(c, LE_CID_SMP, rsp, 7);
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 17 && o[0] == 0x03, "SMP: legacy Just Works: our Pairing Confirm");
  memcpy(mconf, o + 1, 16);
  /* the responder's confirm */
  memset(tk, 0, 16);
  memcpy(ia, "\xAC\x1F\x00\xC0\x45\x43", 6); ia[6] = 0;
  memcpy(ra, a.addr.b, 6); ra[6] = 1;
  for (unsigned i = 0; i < 16; i++) srand[i] = (uint8_t)(0xA0 + i);
  smp_c1(tk, srand, preq, pres, 0, ia, 1, ra, sconf);
  d[0] = 0x03; memcpy(d + 1, sconf, 16);
  le_in(c, LE_CID_SMP, d, 17);
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 17 && o[0] == 0x04, "SMP: their confirm, then our Pairing Random");
  memcpy(mrand, o + 1, 16);
  {
    uint8_t check[16];
    smp_c1(tk, mrand, preq, pres, 0, ia, 1, ra, check);
    CHECK(memcmp(check, mconf, 16) == 0, "SMP: our confirm was c1 of our random");
  }
  cmd_count = 0;
  d[0] = 0x04; memcpy(d + 1, srand, 16);
  le_in(c, LE_CID_SMP, d, 17);
  smp_s1(tk, srand, mrand, stk);
  CHECK(cmd_find(0x2019) >= 0 && memcmp(cmd_params[cmd_find(0x2019)] + 12, stk, 16) == 0 &&
        get16(cmd_params[cmd_find(0x2019)] + 10) == 0, "SMP: LE Enable Encryption with STK = s1, EDIV 0");
  le_encryption_changed(0x0040, 0, true);
  /* the responder's keys */
  d[0] = 0x06; for (unsigned i = 0; i < 16; i++) d[1 + i] = (uint8_t)(0x50 + i);
  le_in(c, LE_CID_SMP, d, 17);
  d[0] = 0x07; put16(d + 1, 0x1234); memcpy(d + 3, "\x01\x02\x03\x04\x05\x06\x07\x08", 8);
  le_in(c, LE_CID_SMP, d, 11);
  d[0] = 0x08; for (unsigned i = 0; i < 16; i++) d[1 + i] = (uint8_t)(0x70 + i);
  le_in(c, LE_CID_SMP, d, 17);
  d[0] = 0x09; d[1] = 1; memcpy(d + 2, a.addr.b, 6);
  sent_count = 0;
  le_in(c, LE_CID_SMP, d, 8);
  CHECK(bonds_kept == 1 && le_bonded && the_bond.ltk[0] == 0x50 && the_bond.ediv == 0x1234 &&
        the_bond.rand[7] == 0x08 && the_bond.has_irk && the_bond.irk[15] == 0x7F && !the_bond.authenticated &&
        bt_addr_equal(&the_bond.addr, &a.addr) && the_bond.addr_type == 1,
        "SMP: the bond kept: LTK, EDIV, Rand, IRK, identity, unauthenticated");
  /* then the HID service: MTU, services, characteristics, descriptors, notifications, boot mode */
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 3 && o[0] == 0x02 && get16(o + 1) == 256, "ATT: Exchange MTU 256");
  d[0] = 0x03; put16(d + 1, 23);
  le_in(c, LE_CID_ATT, d, 3);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 7 && o[0] == 0x10 && get16(o + 1) == 1 && get16(o + 3) == 0xFFFF && get16(o + 5) == 0x2800,
        "ATT: Read By Group Type for primary services from &0001");
  d[0] = 0x11; d[1] = 6; put16(d + 2, 0x0001); put16(d + 4, 0x0007); put16(d + 6, 0x1800);
  put16(d + 8, 0x0010); put16(d + 10, 0x0020); put16(d + 12, 0x1812);
  le_in(c, LE_CID_ATT, d, 14);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 7 && o[0] == 0x08 && get16(o + 1) == 0x0010 && get16(o + 3) == 0x0020 && get16(o + 5) == 0x2803,
        "ATT: Read By Type for the HID service's characteristics");
  d[0] = 0x09; d[1] = 7; n = 2;
  put16(d + n, 0x0011); d[n + 2] = 0x06; put16(d + n + 3, 0x0012); put16(d + n + 5, 0x2A4E); n += 7;
  put16(d + n, 0x0013); d[n + 2] = 0x12; put16(d + n + 3, 0x0014); put16(d + n + 5, 0x2A22); n += 7;
  put16(d + n, 0x0016); d[n + 2] = 0x0E; put16(d + n + 3, 0x0017); put16(d + n + 5, 0x2A32); n += 7;
  put16(d + n, 0x0018); d[n + 2] = 0x12; put16(d + n + 3, 0x0019); put16(d + n + 5, 0x2A33); n += 7;
  le_in(c, LE_CID_ATT, d, n);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && o[0] == 0x08 && get16(o + 1) == 0x0019, "ATT: characteristics asked for again after the last");
  d[0] = 0x01; d[1] = 0x08; put16(d + 2, 0x0019); d[4] = 0x0A;
  le_in(c, LE_CID_ATT, d, 5);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 5 && o[0] == 0x04 && get16(o + 1) == 0x0015 && get16(o + 3) == 0x0015,
        "ATT: Find Information between the boot keyboard report and the next characteristic");
  d[0] = 0x05; d[1] = 1; put16(d + 2, 0x0015); put16(d + 4, 0x2902);
  le_in(c, LE_CID_ATT, d, 6);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 5 && o[0] == 0x12 && get16(o + 1) == 0x0015 && get16(o + 3) == 1,
        "ATT: Write Request: notifications on for the boot keyboard report");
  d[0] = 0x13;
  le_in(c, LE_CID_ATT, d, 1);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && o[0] == 0x04 && get16(o + 1) == 0x001A && get16(o + 3) == 0x0020,
        "ATT: Find Information for the boot mouse report's descriptors, to the service's end");
  d[0] = 0x05; d[1] = 1; put16(d + 2, 0x001A); put16(d + 4, 0x2902);
  le_in(c, LE_CID_ATT, d, 6);
  d[0] = 0x13;
  sent_count = 0;
  le_in(c, LE_CID_ATT, d, 1);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 4 && o[0] == 0x52 && get16(o + 1) == 0x0012 && o[3] == 0,
        "HOG: Protocol Mode written boot by Write Command");
  CHECK(hog_kinds(&a.addr) == 4, "HOG: the device is ready");
  CHECK(hog_job(NULL, NULL, 0) == JOB_DONE, "HOG: the pairing job is done");
  CHECK((the_bond.hid & (8 | 16)) == (8 | 16), "HOG: boot keyboard and mouse noted in the bond");
  kbd_reports = mouse_reports = 0;
  d[0] = 0x1B; put16(d + 1, 0x0014); memset(d + 3, 0, 8); d[5] = 0x04;
  le_in(c, LE_CID_ATT, d, 11);
  CHECK(kbd_reports == 1 && last_kbd[2] == 0x04, "HOG: a boot keyboard notification ('a') reaches the keyboard");
  d[0] = 0x1B; put16(d + 1, 0x0019); d[3] = 1; d[4] = 3; d[5] = (uint8_t)-2;
  le_in(c, LE_CID_ATT, d, 6);
  CHECK(mouse_reports == 1 && last_mouse[0] == 1 && last_mouse[1] == 3, "HOG: a boot mouse notification reaches the mouse");
  CHECK(hog_kinds(&a.addr) == 3, "HOG: keyboard and mouse seen");
  /* Caps Lock's light: the output report by Write Command after the pump */
  d[0] = 0x1B; put16(d + 1, 0x0014); memset(d + 3, 0, 8); d[5] = 0x39;
  le_in(c, LE_CID_ATT, d, 11);
  sent_count = 0;
  le_after_pump();
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 4 && o[0] == 0x52 && get16(o + 1) == 0x0017 && o[3] == 2,
        "HOG: Caps Lock light on the boot keyboard output report");
  le_disconnected(0x0040, 0x08);
  CHECK(hog_kinds(&a.addr) == 0 && le_by_addr(&a.addr) == NULL, "LE: the link gone on Disconnection Complete");
}

/* LE Secure Connections, Just Works, with the test as the responder
 * using the same f4, f5, f6 (the chip's P-256 and DHKey are stood in for
 * by the stubbed events: the host never computes them). */
static void test_le_pair_sc(void)
{
  leaddr_t        a = { { { 0x21, 0x22, 0x23, 0x24, 0x25, 0xC6 } }, 1 };
  leconn_t       *c;
  const uint8_t  *o;
  size_t          n;
  uint8_t         rsp[7] = { 0x02, 0x03, 0x00, 0x09, 0x10, 0x00, 0x03 };   /* NoInputNoOutput, bonding+SC */
  uint8_t         pka[64], pkb[64], na[16], nb[16], cb[16], d[80], ev[65], dhkey[32], mackey[16], ltk[16];
  uint8_t         ia[7], ra[7], io_b[3], eb[16], r[16];

  le_bonded = false;
  bonds_kept = 0;
  sent_count = 0;
  cmd_count = 0;
  CHECK(hog_pair_start(&a), "HOG: an LE Secure Connections pairing starts");
  c = le_connection_complete(0x0041, &a);
  le_in(c, LE_CID_SMP, rsp, 7);
  CHECK(cmd_find(0x2025) >= 0, "SMP: SC: LE Read Local P-256 Public Key asked for");
  for (unsigned i = 0; i < 64; i++) { pka[i] = (uint8_t)(i + 1); pkb[i] = (uint8_t)(0x80 + i); }
  ev[0] = 0; memcpy(ev + 1, pka, 64);
  smp_le_event(0x08, ev, 65);
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 65 && o[0] == 0x0C && memcmp(o + 1, pka, 64) == 0, "SMP: our Pairing Public Key sent");
  d[0] = 0x0C; memcpy(d + 1, pkb, 64);
  le_in(c, LE_CID_SMP, d, 65);
  for (unsigned i = 0; i < 16; i++) nb[i] = (uint8_t)(0xB0 + i);
  smp_f4(pkb, pka, nb, 0, cb);
  d[0] = 0x03; memcpy(d + 1, cb, 16);
  le_in(c, LE_CID_SMP, d, 17);
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 17 && o[0] == 0x04, "SMP: SC: their confirm, then our Pairing Random");
  memcpy(na, o + 1, 16);
  cmd_count = 0;
  d[0] = 0x04; memcpy(d + 1, nb, 16);
  le_in(c, LE_CID_SMP, d, 17);
  CHECK(cmd_find(0x2026) >= 0 && memcmp(cmd_params[cmd_find(0x2026)], pkb, 64) == 0,
        "SMP: SC: confirm checked, LE Generate DHKey with their key");
  for (unsigned i = 0; i < 32; i++) dhkey[i] = (uint8_t)(0xD0 + i);
  ev[0] = 0; memcpy(ev + 1, dhkey, 32);
  smp_le_event(0x09, ev, 33);
  o = le_out(LE_CID_SMP, &n);
  CHECK(o != NULL && n == 17 && o[0] == 0x0D, "SMP: SC: our DHKey Check sent");
  memcpy(ia, "\xAC\x1F\x00\xC0\x45\x43", 6); ia[6] = 0;
  memcpy(ra, a.addr.b, 6); ra[6] = 1;
  smp_f5(dhkey, na, nb, ia, ra, mackey, ltk);
  memset(r, 0, 16);
  {
    uint8_t io_a[3] = { 0x01, 0x00, 0x2D }, ea[16];
    smp_f6(mackey, na, nb, r, io_a, ia, ra, ea);
    CHECK(memcmp(o + 1, ea, 16) == 0, "SMP: SC: Ea = f6(MacKey, Na, Nb, 0, IOcapA, A, B)");
  }
  memcpy(io_b, rsp + 1, 3);
  smp_f6(mackey, nb, na, r, io_b, ra, ia, eb);
  cmd_count = 0;
  d[0] = 0x0D; memcpy(d + 1, eb, 16);
  le_in(c, LE_CID_SMP, d, 17);
  CHECK(cmd_find(0x2019) >= 0 && memcmp(cmd_params[cmd_find(0x2019)] + 12, ltk, 16) == 0,
        "SMP: SC: their DHKey Check verified, LE Enable Encryption with the LTK from f5");
  le_encryption_changed(0x0041, 0, true);
  d[0] = 0x08; for (unsigned i = 0; i < 16; i++) d[1 + i] = (uint8_t)(0x70 + i);
  le_in(c, LE_CID_SMP, d, 17);
  d[0] = 0x09; d[1] = 1; memcpy(d + 2, a.addr.b, 6);
  le_in(c, LE_CID_SMP, d, 8);
  CHECK(bonds_kept == 1 && memcmp(the_bond.ltk, ltk, 16) == 0 && the_bond.ediv == 0 && the_bond.has_irk,
        "SMP: SC: the bond kept with the computed LTK, EDIV 0, and the IRK");
  {
    /* through the pairings file's line and back (c.storeline), as a
     * restart reads it: the same LTK, EDIV and Rand 0, key size, MITM */
    char     line[300];
    lebond_t back;
    uint8_t  zero[8] = { 0 };
    size_t   len = store_le_line(&the_bond, line, sizeof line);
    CHECK(len > 3 && strncmp(line, "LE ", 3) == 0 && store_le_parse(line + 3, &back) &&
          bt_addr_equal(&back.addr, &the_bond.addr) && back.addr_type == the_bond.addr_type &&
          memcmp(back.ltk, ltk, 16) == 0 && back.ediv == 0 && memcmp(back.rand, zero, 8) == 0 &&
          back.key_size == the_bond.key_size && back.authenticated == the_bond.authenticated &&
          back.has_irk && memcmp(back.irk, the_bond.irk, 16) == 0 && strcmp(back.name, the_bond.name) == 0,
          "store: the SC bond's line read back whole (f5 LTK, EDIV 0, Rand 0, size, MITM, IRK)");
    /* 12/12/2026: the address it was made under, and an old line without one */
    {
      lebond_t with = the_bond, old;
      char     line2[300];
      (void)bt_addr_parse("98:FE:54:45:DC:B4", &with.host);
      with.host_known = true;
      (void)store_le_line(&with, line2, sizeof line2);
      CHECK(strstr(line2, " host=98:FE:54:45:DC:B4 ") != NULL && store_le_parse(line2 + 3, &back) &&
            back.host_known && bt_addr_equal(&back.host, &with.host) &&
            strcmp(back.name, the_bond.name) == 0,
            "store: host= written and read back, the name after it whole");
      CHECK(store_le_parse(line + 3, &old) && !old.host_known,
            "store: a line from before host= has no host");
    }
  }
  le_disconnected(0x0041, 0x13);
}

/* A bonded device advertising with a resolvable private address: the
 * background scan hears it, the IRK resolves it, the link is made and
 * encrypted with the kept key, and the service is found again. */
static void test_le_reconnect(void)
{
  leaddr_t  rpa = { { { 0, 0, 0, 0x77, 0x66, 0x55 } }, 1 };
  uint8_t   ev[16], hash[3];
  leconn_t *c;
  const uint8_t *o;
  size_t    n;

  /* the bond from the SC test stands; its IRK 0x70.. */
  CHECK(le_bonded && the_bond.has_irk, "LE: a bond with an IRK to reconnect by");
  cmd_count = 0;
  fake_now += 2000000ull;
  le_after_pump();                          /* hog asks for the device to be waited for */
  le_after_pump();                          /* and the passive scan starts */
  CHECK(cmd_find(0x200B) >= 0 && cmd_params[cmd_find(0x200B)][0] == 0 && cmd_find(0x200C) >= 0,
        "LE: passive scan for the bonded device");
  rpa.addr.b[5] = (uint8_t)((rpa.addr.b[5] & 0x3F) | 0x40);
  smp_ah(the_bond.irk, rpa.addr.b + 3, hash);
  memcpy(rpa.addr.b, hash, 3);
  cmd_count = 0;
  ev[0] = 1; ev[1] = 0x00; ev[2] = 1; memcpy(ev + 3, rpa.addr.b, 6); ev[9] = 0; ev[10] = (uint8_t)-60;
  le_event(0x02, ev, 11);
  CHECK(cmd_find(0x200D) >= 0 && memcmp(cmd_params[cmd_find(0x200D)] + 6, rpa.addr.b, 6) == 0,
        "LE: the RPA resolved by the IRK: Create Connection to it");
  sent_count = 0;
  cmd_count = 0;
  c = le_connection_complete(0x0042, &rpa);
  CHECK(c != NULL && bt_addr_equal(&c->identity.addr, &the_bond.addr), "LE: the link knows its identity");
  CHECK(cmd_find(0x2019) >= 0 && memcmp(cmd_params[cmd_find(0x2019)] + 12, the_bond.ltk, 16) == 0 &&
        memcmp(cmd_params[cmd_find(0x2019)] + 2, "\0\0\0\0\0\0\0\0\0\0", 10) == 0,
        "HOG: a bonded SC device is encrypted with the kept LTK, Rand 0 and EDIV 0 (7.8.24)");
  le_encryption_changed(0x0042, 0, true);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && o[0] == 0x02, "HOG: then its HID service is found again (Exchange MTU)");
  le_disconnected(0x0042, 0x08);
  /* the device has lost the bond: PIN or Key Missing, once, and it is
   * not connected again until it is paired again */
  fake_now += 2000000ull;
  le_after_pump();
  le_after_pump();                          /* the passive scan again */
  ev[0] = 1; ev[1] = 0x00; ev[2] = 1; memcpy(ev + 3, rpa.addr.b, 6); ev[9] = 0; ev[10] = (uint8_t)-60;
  le_event(0x02, ev, 11);                   /* it advertises: connected by its identity */
  c = le_connection_complete(0x0043, &rpa);
  CHECK(c != NULL && bt_addr_equal(&c->identity.addr, &the_bond.addr), "LE: the bonded device back");
  le_encryption_changed(0x0043, 0x06, false);
  CHECK(hog_bond_lost(&the_bond.addr), "HOG: Key Missing marks the bond lost");
  le_disconnected(0x0043, 0x16);
  CHECK(hog_row_state(&the_bond.addr) == ROW_LOST, "row: pairing lost: pair again");
  cmd_count = 0;
  fake_now += 2000000ull;
  le_after_pump();
  le_after_pump();
  ev[0] = 1; ev[1] = 0x00; ev[2] = 1; memcpy(ev + 3, rpa.addr.b, 6); ev[9] = 0; ev[10] = (uint8_t)-60;
  le_event(0x02, ev, 11);
  CHECK(cmd_find(0x200D) < 0, "LE: a lost bond is not reconnected when it advertises");
  hog_forget(&the_bond.addr);
  CHECK(!hog_bond_lost(&the_bond.addr), "HOG: forgetting it (or pairing again) clears it");
  le_bonded = false;
}

/* The background scan for a bonded device started again 5 s in and every
 * 30 s after (c.le, LE_RESCAN_US), so that the controller's duplicate
 * filter, which reports each advertiser once a scan, cannot hide a device
 * whose first advert was missed (tticker, 26/11/2026). */
static unsigned cmd_count_of(uint16_t opcode)
{
  unsigned k = 0;
  for (unsigned i = 0; i < cmd_count; i++)
    k += cmds[i] == opcode;
  return k;
}

static void test_le_rescan(void)
{
  leaddr_t a;
  uint8_t  ev[16];

  le_bonded = false;
  fake_now += 2000000ull;
  le_after_pump();                          /* nothing waited for: any scan stops */
  le_bonded = true;                         /* the SC test's bond, waited for again */
  a.addr = the_bond.addr;
  a.type = the_bond.addr_type;
  fake_now += 2000000ull;
  le_after_pump();                          /* hog puts it on the wait list */
  cmd_count = 0;
  le_after_pump();
  CHECK(cmd_count_of(0x200B) == 1 && cmd_count_of(0x200C) == 1, "LE: the passive scan starts");
  cmd_count = 0;
  fake_now += 4000000ull;
  le_after_pump();
  CHECK(cmd_count == 0, "LE: not started again within 5 s");
  fake_now += 1100000ull;
  le_after_pump();
  CHECK(cmd_count == 3 && cmds[0] == 0x200C && cmd_params[0][0] == 0 && cmds[1] == 0x200B &&
        cmds[2] == 0x200C && cmd_params[2][0] == 1, "LE: 5 s in, stopped and started again (the duplicate list cleared)");
  cmd_count = 0;
  fake_now += 20000000ull;
  le_after_pump();
  CHECK(cmd_count == 0, "LE: then not again within 30 s");
  fake_now += 10100000ull;
  le_after_pump();
  CHECK(cmd_count_of(0x200B) == 1, "LE: and again after 30 s");
  cmd_count = 0;
  ev[0] = 1; ev[1] = 0x01; ev[2] = 1; memcpy(ev + 3, a.addr.b, 6); ev[9] = 0; ev[10] = (uint8_t)-60;
  le_event(0x02, ev, 11);                   /* its directed advert, as the Microsoft mouse sends */
  CHECK(cmd_find(0x200D) >= 0, "LE: the bonded device's advert after a restart connects it");
  le_connection_complete(0x0044, &a);
  le_disconnected(0x0044, 0x16);
  le_bonded = false;
  le_wait_clear();
}

/* --- the SBC encoder ------------------------------------------------------- */

/* libsbc (BlueZ's reference) as installed, if it is: its decoder is the
 * judge of our frames.  Its sbc_t, from sbc.h. */
typedef struct {
  unsigned long flags;
  uint8_t frequency, blocks, subbands, mode, allocation, bitpool, endian;
  void *priv, *priv_alloc_base;
} ref_sbc_t;

static void test_sbc(void)
{
  static int16_t pcm[44100 * 2];           /* a second of stereo */
  static uint8_t frames[400 * 119];
  sbc_enc_t      e;
  unsigned       nframes = 0, per = 0;
  void          *lib;

  for (unsigned i = 0; i < 44100; i++) {
    double t = (double)i / 44100.0;
    pcm[2 * i] = (int16_t)(16000.0 * sin(2 * M_PI * 1000.0 * t));
    pcm[2 * i + 1] = (int16_t)(12000.0 * sin(2 * M_PI * 440.0 * t) + 3000.0 * sin(2 * M_PI * 6000.0 * t));
  }
  sbc_enc_init(&e, SBC_FREQ_44100, 16, 8, SBC_MODE_JOINT, SBC_ALLOC_LOUDNESS, 53);
  per = sbc_frame_samples(&e);
  CHECK(per == 128 && sbc_frame_length(&e) == 119, "SBC: 16 blocks x 8 subbands = 128 samples; joint stereo bitpool 53 = 119 bytes (12.9.3)");
  for (unsigned i = 0; i + per <= 44100 && nframes < 300; i += per, nframes++) {
    size_t n = sbc_encode_frame(&e, pcm + 2 * i, frames + nframes * 119);
    if (n != 119) { CHECK(0, "SBC: every frame is its computed length"); break; }
  }
  CHECK(frames[0] == 0x9C && frames[1] == (2 << 6 | 3 << 4 | 3 << 2 | 0 << 1 | 1) && frames[2] == 53,
        "SBC: header: syncword, 44.1 kHz, 16 blocks, joint stereo, loudness, 8 subbands, bitpool");
  {
    sbc_enc_t m;
    sbc_enc_init(&m, SBC_FREQ_48000, 16, 8, SBC_MODE_MONO, SBC_ALLOC_SNR, 32);
    CHECK(sbc_frame_length(&m) == 4 + 4 + 64, "SBC: mono bitpool 32 = 72 bytes");
    sbc_enc_init(&m, SBC_FREQ_44100, 16, 8, SBC_MODE_STEREO, SBC_ALLOC_LOUDNESS, 53);
    CHECK(sbc_frame_length(&m) == 4 + 8 + 106, "SBC: stereo bitpool 53 = 118 bytes");
  }
  lib = dlopen("libsbc.so.1", RTLD_NOW);
  if (lib == NULL) {
    printf("SBC: libsbc.so.1 not installed: the round trip through the reference decoder is not checked\n");
    return;
  }
  {
    int     (*ref_init)(ref_sbc_t *, unsigned long) = (int (*)(ref_sbc_t *, unsigned long))dlsym(lib, "sbc_init");
    ssize_t (*ref_decode)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *) =
      (ssize_t (*)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *))dlsym(lib, "sbc_decode");
    void    (*ref_finish)(ref_sbc_t *) = (void (*)(ref_sbc_t *))dlsym(lib, "sbc_finish");
    static int16_t out[44100 * 2];
    ref_sbc_t      r;
    size_t         got = 0, total = 0;
    int            bad = 0;
    unsigned       f;
    memset(&r, 0, sizeof r);
    CHECK(ref_init != NULL && ref_decode != NULL && ref_init(&r, 0) == 0, "SBC: the reference decoder opens");
    for (f = 0; f < nframes; f++) {
      ssize_t n = ref_decode(&r, frames + f * 119, 119, (uint8_t *)out + total, sizeof out - total, &got);
      if (n != 119) { bad++; break; }
      total += got;
    }
    CHECK(bad == 0 && f == nframes, "SBC: the reference decoder takes every frame (syncword, CRC-8, syntax)");
    CHECK(r.frequency == 2 && r.blocks == 3 && r.subbands == 1 && r.mode == 3 && r.allocation == 0 && r.bitpool == 53,
          "SBC: the reference reads back the frame's parameters");
    /* the round trip: the decoded signal against the input, best lag (the
     * filter bank's delay), signal to noise over the middle of the second */
    {
      unsigned frames_out = (unsigned)(total / 4), best_lag = 0;
      double   best_snr = -100;
      for (unsigned lag = 0; lag < 200; lag++) {
        double sig = 0, noise = 0;
        for (unsigned i = 2000; i + lag + 2000 < frames_out; i++)
          for (unsigned c = 0; c < 2; c++) {
            double a = pcm[2 * i + c], b = out[2 * (i + lag) + c];
            sig += a * a;
            noise += (a - b) * (a - b);
          }
        if (noise > 0 && 10 * log10(sig / noise) > best_snr) {
          best_snr = 10 * log10(sig / noise);
          best_lag = lag;
        }
      }
      printf("SBC: round trip through libsbc: %u frames, %u PCM frames out, best lag %u, SNR %.1f dB\n",
             nframes, frames_out, best_lag, best_snr);
      CHECK(best_snr > 25.0, "SBC: round trip SNR above 25 dB at bitpool 53 (the analysis filter and quantiser are right)");
    }
    if (ref_finish != NULL)
      ref_finish(&r);
  }
  /* SBC XQ: dual channel at bitpool 47, 200-byte frames; each channel
   * judged on its own (a dual-channel frame codes them apart, so the
   * 1 kHz left must not leak into the 440 Hz right) */
  {
    int     (*ref_init)(ref_sbc_t *, unsigned long) = (int (*)(ref_sbc_t *, unsigned long))dlsym(lib, "sbc_init");
    ssize_t (*ref_decode)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *) =
      (ssize_t (*)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *))dlsym(lib, "sbc_decode");
    void    (*ref_finish)(ref_sbc_t *) = (void (*)(ref_sbc_t *))dlsym(lib, "sbc_finish");
    static uint8_t xq[300 * 200];
    static int16_t out[44100 * 2];
    ref_sbc_t      r;
    sbc_enc_t      x;
    size_t         got = 0, total = 0;
    unsigned       nx = 0, bad = 0;
    sbc_enc_init(&x, SBC_FREQ_44100, 16, 8, SBC_MODE_DUAL, SBC_ALLOC_LOUDNESS, 47);
    CHECK(sbc_frame_length(&x) == 200, "SBC XQ: dual channel bitpool 47 = 4 + 8 + 188 = 200 bytes (12.9)");
    for (unsigned i = 0; i + 128 <= 44100 && nx < 300; i += 128, nx++)
      if (sbc_encode_frame(&x, pcm + 2 * i, xq + nx * 200) != 200)
        bad++;
    CHECK(bad == 0 && (xq[1] & 0x0C) == (1 << 2), "SBC XQ: every frame 200 bytes, header says dual channel");
    memset(&r, 0, sizeof r);
    (void)ref_init(&r, 0);
    for (unsigned f = 0; f < nx; f++) {
      if (ref_decode(&r, xq + f * 200, 200, (uint8_t *)out + total, sizeof out - total, &got) != 200) {
        bad++;
        break;
      }
      total += got;
    }
    CHECK(bad == 0 && r.mode == 1 && r.bitpool == 47, "SBC XQ: the reference decoder takes every frame as dual channel, bitpool 47");
    {
      unsigned frames_out = (unsigned)(total / 4);
      double   best[2] = { -100, -100 };
      for (unsigned c = 0; c < 2; c++)
        for (unsigned lag = 0; lag < 200; lag++) {
          double sig = 0, noise = 0;
          for (unsigned i = 2000; i + lag + 2000 < frames_out; i++) {
            double a = pcm[2 * i + c], b = out[2 * (i + lag) + c];
            sig += a * a;
            noise += (a - b) * (a - b);
          }
          if (noise > 0 && 10 * log10(sig / noise) > best[c])
            best[c] = 10 * log10(sig / noise);
        }
      printf("SBC XQ: round trip through libsbc: %u frames, SNR left %.1f dB, right %.1f dB\n", nx, best[0], best[1]);
      CHECK(best[0] > 25.0 && best[1] > 25.0, "SBC XQ: each channel's round trip SNR above 25 dB");
    }
    if (ref_finish != NULL)
      ref_finish(&r);
  }
  dlclose(lib);
}

/* --- AVDTP ---------------------------------------------------------------- */

/* Our outgoing channel: their Connection Response and configuration, as
 * test_sdp_then_hid does it; returns our CID. */
static uint16_t outgoing_done_psm(unsigned req_index, uint16_t theirs, uint16_t their_mtu, uint16_t psm)
{
  uint8_t        d[12], code;
  const uint8_t *r = sig_out(req_index, &code);
  uint16_t       ours;
  uint8_t        ident = sent[req_index][2 + 5];

  CHECK(r != NULL && code == 0x02 && get16(r) == psm, "L2CAP: our Connection Request to the PSM expected");
  if (r == NULL)
    return 0;
  ours = get16(r + 2);
  put16(d, theirs); put16(d + 2, ours); put16(d + 4, 0); put16(d + 6, 0);
  sig_in(0x03, ident, d, 8);
  r = sig_out(sent_count - 1, &code);
  CHECK(code == 0x04, "AVDTP: our Configuration Request follows");
  ident = sent[sent_count - 1][2 + 5];
  put16(d, ours); put16(d + 2, 0); d[4] = 0x01; d[5] = 2; put16(d + 6, their_mtu);
  sig_in(0x04, ids++, d, 8);
  put16(d, ours); put16(d + 2, 0); put16(d + 4, 0);
  sig_in(0x05, ident, d, 6);
  return ours;
}

static uint16_t outgoing_done(unsigned req_index, uint16_t theirs, uint16_t their_mtu)
{
  return outgoing_done_psm(req_index, theirs, their_mtu, 0x0019);
}

static const uint8_t *last_sig(uint16_t their_cid, size_t *n)
{
  for (int i = (int)sent_count - 1; i >= 0; i--) {
    const uint8_t *f = sent[i] + 2;
    if (get16(f + 2) == their_cid) { *n = get16(f); return f + 4; }
  }
  *n = 0;
  return NULL;
}

static unsigned pref_sbc(const bdaddr_t *a)  { (void)a; return AVDTP_PREF_SBC; }
static unsigned pref_auto(const bdaddr_t *a) { (void)a; return AVDTP_PREF_AUTO; }
static unsigned pref_xq(const bdaddr_t *a)   { (void)a; return AVDTP_PREF_SBC_XQ; }
static unsigned pref_aptx(const bdaddr_t *a) { (void)a; return AVDTP_PREF_APTX; }

static void test_avdtp_initiator(void)
{
  uint16_t       sig, media;
  const uint8_t *o;
  size_t         n;
  uint8_t        d[32];
  uint8_t        label;

  l2cap_reset();
  avdtp_start();
  avdtp_set_preference(pref_sbc);
  avdtp_nstates = 0;
  sent_count = 0;
  CHECK(avdtp_connect(&the_conn), "AVDTP: connect starts the signalling channel");
  sig = outgoing_done(0, 0x0081, 672);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 2 && (o[0] & 0x0F) == 0 && (o[1] & 0x3F) == 0x01, "AVDTP: Discover command, single packet");
  label = o[0] >> 4;
  /* their SEPs: 3 (source, in use), 4 (sink, audio, free) */
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01;
  d[2] = 3 << 2 | 1 << 1; d[3] = 0 << 4 | 0 << 3;
  d[4] = 4 << 2;          d[5] = 0 << 4 | 1 << 3;
  data_in(sig, d, 6);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 3 && (o[1] & 0x3F) == 0x02 && o[2] == 4 << 2, "AVDTP: Get Capabilities of the free sink SEP 4");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0;                                     /* media transport */
  d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00; d[8] = 0x3F; d[9] = 0xFF; d[10] = 2; d[11] = 250;   /* SBC: 44.1/48, all modes */
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 14 && (o[1] & 0x3F) == 0x03 && o[2] == 4 << 2 && o[3] == 1 << 2 &&
        o[4] == 0x01 && o[5] == 0 && o[6] == 0x07 && o[7] == 6 && o[8] == 0 && o[9] == 0 &&
        o[10] == 0x21 && o[11] == 0x15 && o[12] == 2 && o[13] == 53,
        "AVDTP: Set Configuration: 44.1 kHz joint stereo, 16 blocks, 8 subbands, loudness, bitpool 2..53");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x03;
  data_in(sig, d, 2);
  CHECK(avdtp_config(&the_conn.addr) != NULL && avdtp_config(&the_conn.addr)->bitpool == 53 &&
        avdtp_config(&the_conn.addr)->frequency == SBC_FREQ_44100, "AVDTP: the configuration kept");
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 3 && (o[1] & 0x3F) == 0x06 && o[2] == 4 << 2, "AVDTP: Open after the configuration was accepted");
  label = o[0] >> 4;
  sent_count = 0;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x06;
  data_in(sig, d, 2);
  media = outgoing_done(0, 0x0082, 895);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_OPEN && avdtp_media_mtu(&the_conn.addr) == 895,
        "AVDTP: the transport channel opened: state open, their MTU 895 kept");
  CHECK(avdtp_stream_start(&the_conn.addr), "AVDTP: Start asked for");
  sent_count = 0;
  avdtp_after_pump();
  CHECK(sent_count == 0, "AVDTP: Start held for a moment after the transport opens");
  fake_now += 600000ull;
  avdtp_after_pump();
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 3 && (o[1] & 0x3F) == 0x07 && o[2] == 4 << 2, "AVDTP: Start command after the hold");
  label = o[0] >> 4;
  /* the sink says BAD_STATE (as the HD 4.50BTNC did): tried again after the hold */
  d[0] = (uint8_t)(label << 4 | 3); d[1] = 0x07; d[2] = 0x31;
  sent_count = 0;
  data_in(sig, d, 3);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_OPEN && sent_count == 0, "AVDTP: a BAD_STATE reject of Start leaves the stream open, nothing sent yet");
  fake_now += 600000ull;
  avdtp_after_pump();
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 3 && (o[1] & 0x3F) == 0x07, "AVDTP: Start sent again after the hold");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x07;
  data_in(sig, d, 2);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_STREAMING, "AVDTP: streaming after Start accepted");
  {
    uint8_t frames[2 * 119];
    memset(frames, 0xAB, sizeof frames);
    sent_count = 0;
    CHECK(avdtp_send_media(&the_conn.addr, frames, sizeof frames, 2, 256), "AVDTP: a media packet sent");
    o = last_sig(0x0082, &n);
    CHECK(o != NULL && n == 13 + 2 * 119 && o[0] == 0x80 && o[1] == 96 && get16(o + 2) == 0 &&
          o[4] == 0 && o[5] == 0 && o[6] == 1 && o[7] == 0 && o[11] == 1 && o[12] == 2 && o[13] == 0xAB,
          "AVDTP: RTP header (version 2, payload type 96, sequence 0, timestamp 256, SSRC 1), SBC header 2 frames");
    (void)avdtp_send_media(&the_conn.addr, frames, 119, 1, 512);
    o = last_sig(0x0082, &n);
    CHECK(o != NULL && o[2] == 0 && o[3] == 1, "AVDTP: the sequence number counts");
  }
  CHECK(avdtp_stream_suspend(&the_conn.addr), "AVDTP: Suspend asked for");
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x09;
  data_in(sig, d, 2);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_OPEN, "AVDTP: open again after Suspend accepted");
  CHECK(avdtp_nstates >= 6 && avdtp_states[avdtp_nstates - 1] == AVDTP_OPEN &&
        avdtp_states[avdtp_nstates - 2] == AVDTP_STREAMING, "AVDTP: c.a2dp told of each state");
  (void)media;
  avdtp_disconnected(&the_conn);
  l2cap_reset();
}

/* SBC XQ (Doc.Plans.BluetoothFull 5.1): every free sink SEP asked, the
 * SBC one chosen whatever order, dual channel at bitpool 47; a sink that
 * cannot take it keeps the joint-stereo choice. */
static void test_avdtp_xq(void)
{
  uint16_t       sig;
  const uint8_t *o;
  size_t         n;
  uint8_t        d[32], label;

  l2cap_reset();
  avdtp_start();
  avdtp_set_preference(pref_auto);
  sent_count = 0;
  CHECK(avdtp_connect(&the_conn), "XQ: connect");
  sig = outgoing_done(0, 0x0081, 672);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  /* SEP 4 a sink with an MPEG-1,2 codec (type 1), SEP 5 an SBC sink */
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01;
  d[2] = 4 << 2; d[3] = 0 << 4 | 1 << 3;
  d[4] = 5 << 2; d[5] = 0 << 4 | 1 << 3;
  data_in(sig, d, 6);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && (o[1] & 0x3F) == 0x02 && o[2] == 4 << 2, "XQ: Get Capabilities of SEP 4 first");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x01; d[8] = 0x3F; d[9] = 0x07; d[10] = 0xFF; d[11] = 0xFF;
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && (o[1] & 0x3F) == 0x02 && o[2] == 5 << 2, "XQ: then SEP 5 (every SEP is asked)");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00; d[8] = 0x3F; d[9] = 0xFF; d[10] = 2; d[11] = 53;
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 14 && (o[1] & 0x3F) == 0x03 && o[2] == 5 << 2 && o[7] == 6 && o[9] == 0 &&
        o[10] == 0x24 && o[11] == 0x15 && o[12] == 2 && o[13] == 47,
        "XQ: Set Configuration on SEP 5: 44.1 kHz dual channel, 16 blocks, 8 subbands, loudness, bitpool 2..47");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x03;
  data_in(sig, d, 2);
  {
    const avdtp_sbc_t *c = avdtp_config(&the_conn.addr);
    char t[120];
    CHECK(c != NULL && c->codec == AVDTP_CODEC_SBC && c->mode == SBC_MODE_DUAL && c->bitpool == 47 &&
          c->rate_hz == 44100, "XQ: the configuration kept");
    if (c != NULL) {
      CHECK(avdtp_sbc_kbps(c) == 551, "XQ: 200-byte frames every 128 samples at 44.1 kHz = 551 kbit/s (A2DP 12.9)");
      avdtp_config_text(c, t, sizeof t);
      CHECK(strncmp(t, "SBC XQ 44100 Hz, dual channel", 29) == 0, "XQ: named SBC XQ");
    }
  }
  avdtp_disconnected(&the_conn);
  l2cap_reset();

  /* a sink with no dual channel, or a low maximum bitpool: joint stereo */
  {
    static const uint8_t caps[][4] = { { 0x3B, 0xFF, 2, 53 }, { 0x3F, 0xFF, 2, 35 } };
    for (unsigned k = 0; k < 2; k++) {
      l2cap_reset();
      avdtp_start();
      sent_count = 0;
      (void)avdtp_connect(&the_conn);
      sig = outgoing_done(0, 0x0081, 672);
      o = last_sig(0x0081, &n);
      label = o[0] >> 4;
      d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01; d[2] = 4 << 2; d[3] = 1 << 3;
      data_in(sig, d, 4);
      o = last_sig(0x0081, &n);
      label = o[0] >> 4;
      d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
      d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00;
      memcpy(d + 8, caps[k], 4);
      data_in(sig, d, 12);
      o = last_sig(0x0081, &n);
      CHECK(o != NULL && n == 14 && (o[1] & 0x3F) == 0x03 && o[10] == 0x21 && o[13] == (k == 0 ? 53 : 35),
            k == 0 ? "XQ: no dual channel: joint stereo at 53" : "XQ: maximum bitpool 35: joint stereo at 35");
      avdtp_disconnected(&the_conn);
    }
  }
  /* SBC chosen in Configure: joint stereo even where XQ fits */
  l2cap_reset();
  avdtp_start();
  avdtp_set_preference(pref_sbc);
  sent_count = 0;
  (void)avdtp_connect(&the_conn);
  sig = outgoing_done(0, 0x0081, 672);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01; d[2] = 4 << 2; d[3] = 1 << 3;
  data_in(sig, d, 4);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00; d[8] = 0x3F; d[9] = 0xFF; d[10] = 2; d[11] = 250;
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 14 && o[10] == 0x21 && o[13] == 53, "XQ: Configure's SBC keeps joint stereo at 53");
  avdtp_disconnected(&the_conn);
  l2cap_reset();
  avdtp_set_preference(NULL);
}

/* LDAC (Doc.Plans.BluetoothFull 5.2): a second SEP of ours (SEID 2) with
 * the vendor codec; chosen before SBC where the sink has it, and taken
 * when the sink configures it. */
static void test_avdtp_ldac(void)
{
  uint16_t       sig;
  const uint8_t *o;
  size_t         n;
  uint8_t        d[40], label;
  static const uint8_t ldac_cap[] = { 0x07, 10, 0x00, 0xFF, 0x2D, 0x01, 0x00, 0x00, 0xAA, 0x00, 0x3C, 0x07 };

  l2cap_reset();
  avdtp_start();
  avdtp_set_ldac(true);
  avdtp_set_preference(pref_auto);
  sent_count = 0;
  (void)avdtp_connect(&the_conn);
  sig = outgoing_done(0, 0x0081, 1005);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01;
  d[2] = 4 << 2; d[3] = 1 << 3;
  d[4] = 5 << 2; d[5] = 1 << 3;
  data_in(sig, d, 6);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00; d[8] = 0x3F; d[9] = 0xFF; d[10] = 2; d[11] = 53;
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && (o[1] & 0x3F) == 0x02 && o[2] == 5 << 2, "LDAC: SEP 5 asked too");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0;
  memcpy(d + 4, ldac_cap, sizeof ldac_cap);
  data_in(sig, d, 4 + sizeof ldac_cap);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 18 && (o[1] & 0x3F) == 0x03 && o[2] == 5 << 2 && o[3] == 2 << 2 &&
        o[6] == 0x07 && o[7] == 10 && o[8] == 0x00 && o[9] == 0xFF && o[10] == 0x2D && o[11] == 0x01 &&
        o[12] == 0 && o[13] == 0 && o[14] == 0xAA && o[15] == 0 && o[16] == 0x20 && o[17] == 0x01,
        "LDAC: Set Configuration of their SEP 5 from our SEP 2: vendor &0000012D codec &00AA, 44.1 kHz, stereo");
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x03;
  data_in(sig, d, 2);
  {
    const avdtp_sbc_t *c = avdtp_config(&the_conn.addr);
    CHECK(c != NULL && c->codec == AVDTP_CODEC_LDAC && c->rate_hz == 44100 && c->ldac_mode == 0x01,
          "LDAC: the configuration kept: LDAC 44.1 kHz stereo");
  }
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && (o[1] & 0x3F) == 0x06 && o[2] == 5 << 2, "LDAC: Open of their SEP 5");
  avdtp_disconnected(&the_conn);

  /* Configure says SBC XQ: the LDAC SEP is passed over */
  l2cap_reset();
  avdtp_start();
  avdtp_set_preference(pref_xq);
  sent_count = 0;
  (void)avdtp_connect(&the_conn);
  sig = outgoing_done(0, 0x0081, 1005);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01; d[2] = 5 << 2; d[3] = 1 << 3; d[4] = 4 << 2; d[5] = 1 << 3;
  data_in(sig, d, 6);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02; d[2] = 0x01; d[3] = 0;
  memcpy(d + 4, ldac_cap, sizeof ldac_cap);
  data_in(sig, d, 4 + sizeof ldac_cap);
  o = last_sig(0x0081, &n);
  label = o[0] >> 4;
  d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02;
  d[2] = 0x01; d[3] = 0; d[4] = 0x07; d[5] = 6; d[6] = 0x00; d[7] = 0x00; d[8] = 0x3F; d[9] = 0xFF; d[10] = 2; d[11] = 53;
  data_in(sig, d, 12);
  o = last_sig(0x0081, &n);
  CHECK(o != NULL && n == 14 && (o[1] & 0x3F) == 0x03 && o[2] == 4 << 2 && o[3] == 1 << 2 && o[10] == 0x24 && o[13] == 47,
        "LDAC: Configure's SBC XQ: their SBC SEP 4 at XQ from our SEP 1");
  avdtp_disconnected(&the_conn);

  /* the sink configures our LDAC SEP itself */
  l2cap_reset();
  avdtp_start();
  sent_count = 0;
  sig = incoming(0x0019, 0x0090);
  d[0] = 0x50; d[1] = 0x01;
  data_in(sig, d, 2);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 6 && o[2] == (1 << 2) && o[4] == (2 << 2) && o[5] == 0,
        "LDAC: Discover answered with SEP 1 (SBC) and SEP 2 (LDAC), both sources");
  d[0] = 0x60; d[1] = 0x02; d[2] = 2 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 16 && o[4] == 0x07 && o[5] == 10 && o[7] == 0xFF && o[8] == 0x2D && o[12] == 0xAA &&
        o[14] == 0x30 && o[15] == 0x07, "LDAC: SEP 2's capabilities: LDAC at 44.1 and 48 kHz, every channel mode");
  d[0] = 0x70; d[1] = 0x03; d[2] = 2 << 2; d[3] = 3 << 2; d[4] = 0x01; d[5] = 0;
  memcpy(d + 6, ldac_cap, sizeof ldac_cap);
  d[6 + 10] = 0x10; d[6 + 11] = 0x02;          /* 48 kHz, dual channel */
  data_in(sig, d, 6 + sizeof ldac_cap);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 2 && o[0] == 0x72, "LDAC: the sink's Set Configuration of SEP 2 accepted");
  {
    const avdtp_sbc_t *c = avdtp_config(&the_conn.addr);
    CHECK(c != NULL && c->codec == AVDTP_CODEC_LDAC && c->rate_hz == 48000 && c->ldac_mode == 0x02,
          "LDAC: taken as given: 48 kHz dual channel");
  }
  d[0] = 0x80; d[1] = 0x04; d[2] = 2 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 16 && o[0] == 0x82 && o[14] == 0x10 && o[15] == 0x02, "LDAC: Get Configuration says it back");
  d[0] = 0x90; d[1] = 0x06; d[2] = 1 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && o[0] == 0x93, "LDAC: Open of SEP 1 when SEP 2 is the one configured is rejected");
  avdtp_disconnected(&the_conn);
  l2cap_reset();
  avdtp_set_ldac(false);
  avdtp_set_preference(NULL);
}

static void test_avdtp_acceptor(void)
{
  uint16_t       sig, media;
  const uint8_t *o;
  size_t         n;
  uint8_t        d[32];

  l2cap_reset();
  avdtp_start();
  avdtp_nstates = 0;
  sent_count = 0;
  sig = incoming(0x0019, 0x0090);
  CHECK(sig != 0, "AVDTP: a paired sink's signalling channel accepted");
  d[0] = 0x50; d[1] = 0x01;                                  /* Discover, label 5 */
  sent_count = 0;
  data_in(sig, d, 2);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 4 && o[0] == 0x52 && o[1] == 0x01 && o[2] == (1 << 2) && o[3] == 0,
        "AVDTP: Discover answered: SEP 1, free, audio, source");
  d[0] = 0x60; d[1] = 0x02; d[2] = 1 << 2;                   /* Get Capabilities of SEP 1 */
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 12 && o[0] == 0x62 && o[2] == 0x01 && o[3] == 0 && o[4] == 0x07 && o[5] == 6 &&
        o[6] == 0 && o[7] == 0 && o[8] == 0xFF && o[9] == 0xFF && o[10] == 2 && o[11] == 53,
        "AVDTP: our capabilities: media transport, SBC everything, bitpool 2..53");
  /* a configuration this machine cannot take: MPEG-1,2 audio */
  d[0] = 0x70; d[1] = 0x03; d[2] = 1 << 2; d[3] = 2 << 2; d[4] = 0x01; d[5] = 0; d[6] = 0x07; d[7] = 6; d[8] = 0; d[9] = 0x01; memset(d + 10, 0, 4);
  data_in(sig, d, 14);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 4 && o[0] == 0x73 && o[2] == 0x07 && o[3] == 0x29,
        "AVDTP: Set Configuration with another codec rejected: media codec, unsupported configuration");
  /* the sink's SBC choice: 48 kHz stereo, 16 blocks, 8 subbands, SNR, bitpool 51 */
  d[0] = 0x80; d[1] = 0x03; d[2] = 1 << 2; d[3] = 2 << 2; d[4] = 0x01; d[5] = 0; d[6] = 0x07; d[7] = 6; d[8] = 0; d[9] = 0;
  d[10] = 0x12; d[11] = 0x16; d[12] = 2; d[13] = 51;
  data_in(sig, d, 14);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 2 && o[0] == 0x82 && o[1] == 0x03, "AVDTP: Set Configuration accepted");
  CHECK(avdtp_config(&the_conn.addr) != NULL && avdtp_config(&the_conn.addr)->frequency == SBC_FREQ_48000 &&
        avdtp_config(&the_conn.addr)->mode == SBC_MODE_STEREO && avdtp_config(&the_conn.addr)->allocation == SBC_ALLOC_SNR &&
        avdtp_config(&the_conn.addr)->bitpool == 51, "AVDTP: the sink's configuration taken as given");
  d[0] = 0x90; d[1] = 0x06; d[2] = 1 << 2;                   /* Open */
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && o[0] == 0x92 && avdtp_state(&the_conn.addr) == AVDTP_OPENING, "AVDTP: Open accepted, the transport awaited");
  media = incoming(0x0019, 0x0091);
  CHECK(media != 0 && avdtp_state(&the_conn.addr) == AVDTP_OPEN, "AVDTP: their second channel is the transport: open");
  d[0] = 0xA0; d[1] = 0x07; d[2] = 1 << 2;                   /* Start */
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && o[0] == 0xA2 && avdtp_state(&the_conn.addr) == AVDTP_STREAMING, "AVDTP: Start from the sink accepted: streaming");
  d[0] = 0xB0; d[1] = 0x09; d[2] = 1 << 2;                   /* Suspend */
  data_in(sig, d, 3);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_OPEN, "AVDTP: Suspend from the sink: open");
  d[0] = 0xC0; d[1] = 0x07; d[2] = 2 << 2;                   /* Start of a SEID that is not ours */
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 3 && o[0] == 0xC3 && o[2] == 0x12, "AVDTP: a bad ACP SEID rejected (&12)");
  d[0] = 0xD0; d[1] = 0x08; d[2] = 1 << 2;                   /* Close */
  sent_count = 0;
  data_in(sig, d, 3);
  CHECK(avdtp_state(&the_conn.addr) == AVDTP_IDLE, "AVDTP: Close from the sink: idle");
  d[0] = 0xE0; d[1] = 0x0B;                                  /* Security Control: not supported */
  data_in(sig, d, 2);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 2 && o[0] == 0xE1, "AVDTP: an unsupported command gets a general reject");
  avdtp_disconnected(&the_conn);
  l2cap_reset();
}

/* aptX and aptX HD as registered vendor codecs (h.a2dpcodec, c.aptxa2dp;
 * Doc/Plans/aptX-Spec.md 13): offered by Automatic before SBC, the one
 * Configure asks for taken alone, listed and taken as acceptor, and their
 * packets framed (aptX HD behind the RTP header, aptX bare). */
static void test_avdtp_aptx(void)
{
  uint16_t       sig, media;
  const uint8_t *o;
  size_t         n;
  uint8_t        d[48], label;
  static const uint8_t hd_cap[]   = { 0x07, 13, 0x00, 0xFF, 0xD7, 0, 0, 0, 0x24, 0, 0x32, 0, 0, 0, 0 };
  static const uint8_t aptx_cap[] = { 0x07, 9, 0x00, 0xFF, 0x4F, 0, 0, 0, 0x01, 0, 0xF3 };
  static const uint8_t sbc_cap[]  = { 0x07, 6, 0x00, 0x00, 0x3F, 0xFF, 2, 53 };

  CHECK(a2dp_vendor_register(&aptx_hd_vendor) && a2dp_vendor_register(&aptx_vendor), "aptX: both registered");
  for (unsigned pass = 0; pass < 2; pass++) {
    l2cap_reset();
    avdtp_start();
    avdtp_set_preference(pass == 0 ? pref_auto : pref_aptx);
    sent_count = 0;
    (void)avdtp_connect(&the_conn);
    sig = outgoing_done(0, 0x0081, 1005);
    o = last_sig(0x0081, &n);
    label = o[0] >> 4;
    d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x01;
    d[2] = 4 << 2; d[3] = 1 << 3; d[4] = 5 << 2; d[5] = 1 << 3; d[6] = 6 << 2; d[7] = 1 << 3;
    data_in(sig, d, 8);
    for (unsigned sep = 4; sep <= 6; sep++) {
      const uint8_t *cap = sep == 4 ? sbc_cap : sep == 5 ? hd_cap : aptx_cap;
      size_t         cn = sep == 4 ? sizeof sbc_cap : sep == 5 ? sizeof hd_cap : sizeof aptx_cap;
      o = last_sig(0x0081, &n);
      CHECK(o != NULL && (o[1] & 0x3F) == 0x02 && o[2] == sep << 2, "aptX: each sink SEP asked in turn");
      label = o[0] >> 4;
      d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x02; d[2] = 0x01; d[3] = 0;
      memcpy(d + 4, cap, cn);
      data_in(sig, d, 4 + cn);
    }
    o = last_sig(0x0081, &n);
    if (pass == 0)
      CHECK(o != NULL && n == 21 && (o[1] & 0x3F) == 0x03 && o[2] == 5 << 2 && o[3] == 4 << 2 && o[6] == 0x07 &&
            o[7] == 13 && o[9] == 0xFF && o[10] == 0xD7 && o[11] == 0 && o[14] == 0x24 && o[15] == 0 &&
            o[16] == 0x22 && o[17] == 0 && o[20] == 0,
            "aptX: Automatic: Set Configuration of their SEP 5 from our SEP 4: aptX HD &000000D7/&0024, 44.1 kHz stereo");
    else
      CHECK(o != NULL && n == 17 && (o[1] & 0x3F) == 0x03 && o[2] == 6 << 2 && o[3] == 3 << 2 && o[7] == 9 &&
            o[10] == 0x4F && o[14] == 0x01 && o[16] == 0x22,
            "aptX: Configure's aptX: their SEP 6 from our SEP 3: aptX &0000004F/&0001, 44.1 kHz stereo");
    label = o[0] >> 4;
    d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x03;
    data_in(sig, d, 2);
    {
      const avdtp_sbc_t *c = avdtp_config(&the_conn.addr);
      char               t[80];
      CHECK(c != NULL && c->vendor == (pass == 0 ? &aptx_hd_vendor : &aptx_vendor) && c->rate_hz == 44100 &&
            c->codec == (pass == 0 ? AVDTP_CODEC_APTX_HD : AVDTP_CODEC_APTX), "aptX: the configuration kept");
      avdtp_config_text(c, t, sizeof t);
      CHECK(strcmp(t, pass == 0 ? "aptX HD 44100 Hz, stereo, 529 kbit/s" : "aptX 44100 Hz, stereo, 353 kbit/s") == 0,
            "aptX: said as 'aptX HD 44100 Hz, stereo, 529 kbit/s' and 'aptX 44100 Hz, stereo, 353 kbit/s'");
    }
    o = last_sig(0x0081, &n);
    label = o[0] >> 4;
    sent_count = 0;
    d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x06;              /* Open accepted */
    data_in(sig, d, 2);
    media = outgoing_done(0, 0x0082, 895);
    CHECK(media != 0 && avdtp_state(&the_conn.addr) == AVDTP_OPEN, "aptX: the transport open");
    CHECK(avdtp_stream_start(&the_conn.addr), "aptX: Start asked for");
    fake_now += 600000ull;                                    /* past the hold after the transport opens */
    avdtp_after_pump();
    o = last_sig(0x0081, &n);
    CHECK(o != NULL && (o[1] & 0x3F) == 0x07, "aptX: Start sent");
    label = o[0] >> 4;
    d[0] = (uint8_t)(label << 4 | 2); d[1] = 0x07;
    data_in(sig, d, 2);
    {
      uint8_t pkt[24];
      memset(pkt, 0x5A, sizeof pkt);
      sent_count = 0;
      CHECK(avdtp_send_framed(&the_conn.addr, (pass == 0 ? &aptx_hd_vendor : &aptx_vendor)->media, pkt, sizeof pkt, 0, 96),
            "aptX: a media packet sent");
      o = last_sig(0x0082, &n);
      if (pass == 0)
        CHECK(o != NULL && n == 12 + 24 && o[0] == 0x80 && o[1] == 96 && o[7] == 96 && o[11] == 1 && o[12] == 0x5A,
              "aptX HD: the RTP header, then the periods (no payload header)");
      else
        CHECK(o != NULL && n == 24 && o[0] == 0x5A, "aptX: the periods alone");
    }
    avdtp_disconnected(&the_conn);
  }

  /* the sink configures our aptX HD SEP itself */
  l2cap_reset();
  avdtp_start();
  avdtp_set_preference(pref_auto);
  sent_count = 0;
  sig = incoming(0x0019, 0x0090);
  d[0] = 0x50; d[1] = 0x01;
  data_in(sig, d, 2);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 8 && o[2] == (1 << 2) && o[4] == (4 << 2) && o[6] == (3 << 2) && o[7] == 0,
        "aptX: Discover answered with SEP 1 (SBC), SEP 4 (aptX HD), SEP 3 (aptX), all sources");
  d[0] = 0x60; d[1] = 0x02; d[2] = 3 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 15 && o[4] == 0x07 && o[5] == 9 && o[7] == 0xFF && o[8] == 0x4F && o[12] == 0x01 &&
        o[14] == 0x32, "aptX: SEP 3's capabilities: aptX at 44.1 and 48 kHz, stereo (&32)");
  d[0] = 0x60; d[1] = 0x02; d[2] = 4 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 19 && o[5] == 13 && o[8] == 0xD7 && o[12] == 0x24 && o[14] == 0x32 && o[18] == 0,
        "aptX HD: SEP 4's capabilities: &32 and four reserved octets");
  d[0] = 0x70; d[1] = 0x03; d[2] = 4 << 2; d[3] = 3 << 2; d[4] = 0x01; d[5] = 0;
  memcpy(d + 6, hd_cap, sizeof hd_cap);                     /* both rates: not a configuration */
  data_in(sig, d, 6 + sizeof hd_cap);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 4 && o[0] == 0x73 && o[2] == 0x07 && o[3] == 0x29, "aptX HD: two rates at once refused (&29)");
  d[0] = 0x80; d[1] = 0x03; d[2] = 4 << 2; d[3] = 3 << 2; d[4] = 0x01; d[5] = 0;
  memcpy(d + 6, hd_cap, sizeof hd_cap);
  d[6 + 10] = 0x12;                                         /* 48 kHz, stereo */
  data_in(sig, d, 6 + sizeof hd_cap);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 2 && o[0] == 0x82, "aptX HD: the sink's Set Configuration of SEP 4 accepted");
  {
    const avdtp_sbc_t *c = avdtp_config(&the_conn.addr);
    CHECK(c != NULL && c->vendor == &aptx_hd_vendor && c->rate_hz == 48000 && avdtp_vendor_kbps(c) == 576,
          "aptX HD: taken as given: 48 kHz, 576 kbit/s");
  }
  d[0] = 0x90; d[1] = 0x04; d[2] = 4 << 2;
  data_in(sig, d, 3);
  o = last_sig(0x0090, &n);
  CHECK(o != NULL && n == 19 && o[0] == 0x92 && o[8] == 0xD7 && o[14] == 0x12, "aptX HD: Get Configuration says it back");
  avdtp_disconnected(&the_conn);
  l2cap_reset();
  avdtp_set_preference(NULL);
}

static void test_sdp_a2dp_record(void)
{
  uint16_t ours;
  static const uint8_t ssa[] = { 0x06, 0x00, 0x07, 0x00, 0x0F, 0x35, 0x03, 0x19, 0x11, 0x0A,
                                 0xFF, 0xFF, 0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x00 };
  static const uint8_t ss[]  = { 0x02, 0x00, 0x08, 0x00, 0x08, 0x35, 0x03, 0x19, 0x11, 0x0A, 0x00, 0x10, 0x00 };
  const uint8_t *f;

  l2cap_reset();
  sdp_start();
  ours = incoming(0x0001, 0x00A0);
  sent_count = 0;
  data_in(ours, ssa, sizeof ssa);
  f = sent[0] + 2;
  /* PDU, transaction (2), parameter length (2), attribute list byte count
   * (2), the outer sequence &36 (3), the record's sequence &36 (3), the
   * record, continuation 0 */
  CHECK(sent_count == 1 && f[4] == 0x07 && f[5] == 0 && f[6] == 7 && f[11] == 0x36 && f[14] == 0x36,
        "SDP: ServiceSearchAttribute for AudioSource answered with a sequence of one record");
  {
    size_t plen = (size_t)(f[7] << 8 | f[8]), rec = (size_t)(f[15] << 8 | f[16]);
    CHECK(f[17 + rec] == 0 && plen == rec + 9 && (size_t)(f[9] << 8 | f[10]) == rec + 6,
          "SDP: the record's length, the byte count and no continuation");
    CHECK(rec > 60 && f[17] == 0x09 && f[18] == 0x00 && f[19] == 0x00, "SDP: the record starts with its handle attribute");
  }
  sent_count = 0;
  data_in(ours, ss, sizeof ss);
  f = sent[0] + 2;
  CHECK(sent_count == 1 && f[4] == 0x03 && f[5] == 0 && f[6] == 8 && f[9] == 0 && f[10] == 1 &&
        f[11] == 0 && f[12] == 1 && f[13] == 0 && f[14] == 1 && f[15] == 0 && f[16] == 0 && f[17] == 0,
        "SDP: ServiceSearch for AudioSource answers the one handle &10000");
  {
    /* the voice and serial records (Doc.Plans.BluetoothVoice 2.2): each
     * class found, with its RFCOMM channel (a UUID anywhere in a record
     * matches: Core Vol 3 Part B 2.5.2) */
    static const struct { uint16_t uuid; uint8_t channel; uint32_t handle; } want[] = {
      { 0x111F, 13, 0x10004 }, { 0x111E, 14, 0x10004 } /* the AG's record names Handsfree too (its profile): both, AG's first */, { 0x1112, 12, 0x10003 }, { 0x1101, 1, 0x10002 } };
    for (unsigned w = 0; w < 4; w++) {
      uint8_t q[] = { 0x06, 0x00, 0x09, 0x00, 0x0F, 0x35, 0x03, 0x19, (uint8_t)(want[w].uuid >> 8), (uint8_t)want[w].uuid,
                      0xFF, 0xFF, 0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x00 };
      bool found_channel = false;
      size_t len;
      sent_count = 0;
      data_in(ours, q, sizeof q);
      f = sent[0] + 2;
      len = get16(f);
      for (size_t k = 4; k + 6 < len + 4; k++)
        if (f[k] == 0x19 && f[k + 1] == 0x00 && f[k + 2] == 0x03 && f[k + 3] == 0x08 && f[k + 4] == want[w].channel)
          found_channel = true;
      CHECK(sent_count == 1 && f[4] == 0x07 && found_channel && f[23] == (uint8_t)(want[w].handle >> 8) &&
            f[24] == (uint8_t)want[w].handle, "SDP: a voice or serial record found, with its RFCOMM channel");
    }
  }
  l2cap_reset();
}


/* --- RFCOMM ---------------------------------------------------------------- */

/* TS 07.10 over L2CAP PSM 3, as a phone opens it to us: the session on
 * DLCI 0, PN with credit flow control, our channel 5 (DLCI 10, D 0: the
 * responder's), MSC, data both ways with the credits counted, RPN, a bad
 * FCS, a two-byte length, DISC. */
static int      rf_opened = -1, rf_closed = -1;
static uint8_t  rf_got[400];
static size_t   rf_got_n;
static void rf_o(int dlc, conn_t *c, unsigned ch) { (void)c; (void)ch; rf_opened = dlc; }
static void rf_c(int dlc, conn_t *c, unsigned ch, bool failed) { (void)c; (void)ch; (void)failed; rf_closed = dlc; }
static void rf_d(int dlc, const uint8_t *p, size_t n) { (void)dlc; if (rf_got_n + n <= sizeof rf_got) { memcpy(rf_got + rf_got_n, p, n); rf_got_n += n; } }
static bool rf_a(conn_t *c, unsigned ch) { (void)c; return ch == 5; }
static const rfcomm_owner_t rf_owner = { rf_o, rf_c, rf_d, rf_a, NULL };

static void rf_in(uint16_t cid, uint8_t addr, uint8_t ctrl, const uint8_t *d, size_t n, bool good)
{
  uint8_t f[300];
  size_t  k = 0;
  f[k++] = addr;
  f[k++] = ctrl;
  if (n <= 127) f[k++] = (uint8_t)(n << 1 | 1);
  else { f[k++] = (uint8_t)((n & 0x7F) << 1); f[k++] = (uint8_t)(n >> 7); }
  memcpy(f + k, d, n);
  k += n;
  f[k] = rfcomm_fcs(f, (ctrl & ~0x10) == 0xEF ? 2 : 3);
  if (!good) f[k] ^= 0x55;
  data_in(cid, f, k + 1);
}

/* Our frame i: its RFCOMM bytes (after the L2CAP header). */
static const uint8_t *rf_out(unsigned i, size_t *n)
{
  *n = get16(sent[i] + 2) ;
  return sent[i] + 2 + 4;
}

static int rf_find(unsigned from, uint8_t addr, uint8_t ctrl)
{
  for (unsigned i = from; i < sent_count; i++) {
    size_t n;
    const uint8_t *f = rf_out(i, &n);
    if (f[0] == addr && f[1] == ctrl)
      return (int)i;
  }
  return -1;
}

static void test_rfcomm(void)
{
  static const uint8_t sabm0[] = { 0x03, 0x3F, 0x01 }, ua0[] = { 0x03, 0x73, 0x01 };
  uint16_t ours;
  int      i;
  size_t   n;
  const uint8_t *f;
  uint8_t  pn[10] = { 0x83, 0x11, 10, 0xF0, 7, 0, 0x2C, 0x01, 0, 7 };   /* PN: DLCI 10, credits, MTU 300, 7 credits */

  CHECK(rfcomm_fcs(sabm0, 3) == 0x1C && rfcomm_fcs(ua0, 3) == 0xD7, "RFCOMM: TS 07.10's FCS: SABM 0 &1C, UA 0 &D7");
  CHECK(rfcomm_fcs_ok(sabm0, 3, 0x1C) && !rfcomm_fcs_ok(sabm0, 3, 0x1D), "RFCOMM: the receiver's check (&CF)");
  l2cap_reset();
  conn_present = 1;
  the_conn.encrypted = true;
  rfcomm_reset();
  rfcomm_start();
  rfcomm_listen(5, &rf_owner);
  ours = incoming(0x0003, 0x0060);
  CHECK(ours != 0, "RFCOMM: L2CAP PSM 3 taken");
  sent_count = 0;
  rf_in(ours, 0x03, 0x3F, NULL, 0, true);
  i = rf_find(0, 0x03, 0x73);
  CHECK(i >= 0 && rf_out((unsigned)i, &n)[3] == 0xD7, "RFCOMM: their SABM on 0 answered UA (03 73 01 D7)");
  sent_count = 0;
  rf_in(ours, 0x03, 0xEF, pn, sizeof pn, true);
  f = sent_count > 0 ? rf_out(sent_count - 1, &n) : NULL;
  CHECK(f != NULL && f[0] == 0x01 && f[1] == 0xEF && f[3] == 0x81 && f[5] == 10 && f[6] == 0xE0 && f[12] == 7,
        "RFCOMM: PN answered on 0 (response, &E0: credit flow control, 7 credits)");
  sent_count = 0;
  rf_opened = -1;
  rf_in(ours, 0x2B, 0x3F, NULL, 0, true);
  CHECK(rf_find(0, 0x2B, 0x73) >= 0 && rf_opened >= 0, "RFCOMM: SABM on DLCI 10: UA, and the owner told");
  CHECK(rf_find(0, 0x01, 0xEF) >= 0, "RFCOMM: our MSC on 0");
  i = rf_find(0, 0x29, 0xFF);
  CHECK(i >= 0 && rf_out((unsigned)i, &n)[3] == 33, "RFCOMM: credits given back to 40 (33) in an empty UIH, P/F");
  CHECK(rfcomm_credits(rf_opened) == 7 && rfcomm_mtu(rf_opened) == 300, "RFCOMM: 7 credits and MTU 300 from their PN");
  rf_got_n = 0;
  rf_in(ours, 0x2B, 0xEF, (const uint8_t *)"hello", 5, true);
  CHECK(rf_got_n == 5 && memcmp(rf_got, "hello", 5) == 0, "RFCOMM: their data to the owner");
  rf_got_n = 0;
  rf_in(ours, 0x2B, 0xEF, (const uint8_t *)"lost", 4, false);
  CHECK(rf_got_n == 0, "RFCOMM: a bad FCS dropped");
  {
    uint8_t big[200];
    memset(big, 'x', sizeof big);
    rf_in(ours, 0x2B, 0xEF, big, sizeof big, true);
    CHECK(rf_got_n == 200, "RFCOMM: a two-byte length (200)");
  }
  {
    uint8_t cr[] = { 3, 'a', 'b' };         /* P/F: a credit byte first */
    rf_got_n = 0;
    rf_in(ours, 0x2B, 0xFF, cr, sizeof cr, true);
    CHECK(rf_got_n == 2 && rfcomm_credits(rf_opened) == 10, "RFCOMM: their credits (3) taken, the rest is data");
  }
  sent_count = 0;
  CHECK(rfcomm_write(rf_opened, (const uint8_t *)"hi", 2), "RFCOMM: our write");
  f = rf_out(0, &n);
  CHECK(sent_count == 1 && f[0] == 0x29 && f[1] == 0xEF && f[2] == 0x05 && f[3] == 'h' && f[5] == rfcomm_fcs(f, 2) &&
        rfcomm_credits(rf_opened) == 9, "RFCOMM: UIH on DLCI 10 (address &29: the responder's), one credit used");
  for (unsigned k = 0; k < 9; k++)
    (void)rfcomm_write(rf_opened, (const uint8_t *)"z", 1);
  CHECK(rfcomm_credits(rf_opened) == 0 && !rfcomm_write(rf_opened, (const uint8_t *)"z", 1),
        "RFCOMM: no credits, no write");
  {
    uint8_t rpn[3] = { 0x93, 0x03, 0x2B };   /* RPN command, one byte: a query for DLCI 10 */
    sent_count = 0;
    rf_in(ours, 0x03, 0xEF, rpn, sizeof rpn, true);
    f = sent_count > 0 ? rf_out(sent_count - 1, &n) : NULL;
    CHECK(f != NULL && f[3] == 0x91 && f[5] == 0x2B && f[6] == 3 && f[7] == 3,
          "RFCOMM: an RPN query answered 9600 8N1 (rate 3, line 3)");
  }
  rf_closed = -1;
  sent_count = 0;
  rf_in(ours, 0x2B, 0x53, NULL, 0, true);
  CHECK(rf_find(0, 0x2B, 0x73) >= 0 && rf_closed == rf_opened, "RFCOMM: DISC on DLCI 10: UA, the owner told");
  rfcomm_listen(5, NULL);
  l2cap_reset();
}

/* --- AVRCP ---------------------------------------------------------------- */

/* An AVCTP command from the controller with this AV/C frame; the answer. */
static const uint8_t *avc(uint16_t cid, uint16_t theirs, uint8_t label, const uint8_t *f, size_t n, size_t *rn)
{
  uint8_t p[80];
  p[0] = (uint8_t)(label << 4); p[1] = 0x11; p[2] = 0x0E;
  memcpy(p + 3, f, n);
  sent_count = 0;
  data_in(cid, p, 3 + n);
  if (sent_count == 0) { *rn = 0; return NULL; }
  {
    const uint8_t *o = sent[sent_count - 1] + 2;
    if (get16(o + 2) != theirs) { *rn = 0; return NULL; }
    *rn = get16(o);
    return o + 4;
  }
}

static void test_avrcp(void)
{
  uint16_t       cid;
  const uint8_t *r;
  size_t         n;
  static const uint8_t unit_info[] = { 0x01, 0xFF, 0x30, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  static const uint8_t subunit_info[] = { 0x01, 0xFF, 0x31, 0x07, 0xFF, 0xFF, 0xFF, 0xFF };
  static const uint8_t caps_events[] = { 0x01, 0x48, 0x00, 0x00, 0x19, 0x58, 0x10, 0x00, 0x00, 0x01, 0x03 };
  static const uint8_t caps_company[] = { 0x01, 0x48, 0x00, 0x00, 0x19, 0x58, 0x10, 0x00, 0x00, 0x01, 0x02 };
  static const uint8_t reg_status[] = { 0x03, 0x48, 0x00, 0x00, 0x19, 0x58, 0x31, 0x00, 0x00, 0x05, 0x01, 0, 0, 0, 0 };
  static const uint8_t play_status[] = { 0x01, 0x48, 0x00, 0x00, 0x19, 0x58, 0x30, 0x00, 0x00, 0x00 };
  static const uint8_t pass_play[] = { 0x00, 0x48, 0x7C, 0x44, 0x00 };
  static const uint8_t pass_odd[] = { 0x00, 0x48, 0x7C, 0x7E, 0x00 };
  static const uint8_t unknown_pdu[] = { 0x01, 0x48, 0x00, 0x00, 0x19, 0x58, 0x60, 0x00, 0x00, 0x00 };

  l2cap_reset();
  avrcp_start();
  sent_count = 0;
  cid = incoming(0x0017, 0x00B0);
  CHECK(cid != 0 && avrcp_connected(&the_conn.addr), "AVRCP: a paired sink's AVCTP channel accepted");
  r = avc(cid, 0x00B0, 1, unit_info, sizeof unit_info, &n);
  CHECK(r != NULL && n == 11 && r[0] == (1 << 4 | 2) && r[1] == 0x11 && r[2] == 0x0E && r[3] == 0x0C &&
        r[4] == 0xFF && r[5] == 0x30 && r[6] == 0x07 && r[7] == 0x48 && r[8] == 0x00 && r[9] == 0x19 && r[10] == 0x58,
        "AVRCP: Unit Info: STABLE, panel subunit, Bluetooth SIG company id, the label echoed");
  r = avc(cid, 0x00B0, 2, subunit_info, sizeof subunit_info, &n);
  CHECK(r != NULL && n == 11 && r[3] == 0x0C && r[5] == 0x31 && r[6] == 0x07 && r[7] == 0x48 && r[8] == 0xFF,
        "AVRCP: Subunit Info: a panel");
  r = avc(cid, 0x00B0, 3, caps_events, sizeof caps_events, &n);
  CHECK(r != NULL && r[3] == 0x0C && r[9] == 0x10 && r[10] == 0 && r[11] == 0 && r[12] == 4 &&
        r[13] == 0x03 && r[14] == 2 && r[15] == 0x01 && r[16] == 0x02,
        "AVRCP: GetCapabilities events: playback status changed, track changed");
  r = avc(cid, 0x00B0, 4, caps_company, sizeof caps_company, &n);
  CHECK(r != NULL && r[3] == 0x0C && r[12] == 5 && r[13] == 0x02 && r[14] == 1 && r[15] == 0x00 && r[16] == 0x19 && r[17] == 0x58,
        "AVRCP: GetCapabilities company ids: the SIG's");
  r = avc(cid, 0x00B0, 5, reg_status, sizeof reg_status, &n);
  CHECK(r != NULL && r[3] == 0x0F && r[9] == 0x31 && r[12] == 2 && r[13] == 0x01 && r[14] == 0x00,
        "AVRCP: RegisterNotification playback status: INTERIM, stopped");
  sent_count = 0;
  avrcp_play_status(&the_conn.addr, true);
  r = sent[sent_count - 1] + 2 + 4;
  CHECK(sent_count == 1 && r[0] == (5 << 4 | 2) && r[3] == 0x0D && r[9] == 0x31 && r[13] == 0x01 && r[14] == 0x01,
        "AVRCP: the stream starting: CHANGED, playing, with the registration's label");
  sent_count = 0;
  avrcp_play_status(&the_conn.addr, false);
  CHECK(sent_count == 0, "AVRCP: one CHANGED per registration");
  r = avc(cid, 0x00B0, 6, play_status, sizeof play_status, &n);
  CHECK(r != NULL && r[3] == 0x0C && r[9] == 0x30 && r[12] == 9 && r[13] == 0xFF && r[20] == 0xFF && r[21] == 0x00,
        "AVRCP: GetPlayStatus: length and position unknown, stopped");
  r = avc(cid, 0x00B0, 7, pass_play, sizeof pass_play, &n);
  CHECK(r != NULL && n == 8 && r[3] == 0x09 && r[5] == 0x7C && r[6] == 0x44, "AVRCP: Pass Through play: ACCEPTED");
  r = avc(cid, 0x00B0, 8, pass_odd, sizeof pass_odd, &n);
  CHECK(r != NULL && r[3] == 0x08, "AVRCP: an unknown key: NOT IMPLEMENTED");
  r = avc(cid, 0x00B0, 9, unknown_pdu, sizeof unknown_pdu, &n);
  CHECK(r != NULL && r[3] == 0x0A && r[9] == 0x60 && r[12] == 1 && r[13] == 0x00, "AVRCP: an unknown PDU: REJECTED, invalid command");
  {
    uint8_t p[6] = { 0xA0, 0x11, 0x0F, 0x01, 0xFF, 0x30 };   /* another profile's PID */
    sent_count = 0;
    data_in(cid, p, 6);
    r = sent[sent_count - 1] + 2 + 4;
    CHECK(sent_count == 1 && r[0] == (0xA << 4 | 1 << 1 | 1) && r[1] == 0x11 && r[2] == 0x0F,
          "AVCTP: a packet for another PID answered with IPID set");
  }
  {
    uint8_t d[4];                           /* the sink closes its channel: the session ends */
    put16(d, cid); put16(d + 2, 0x00B0);
    sig_in(0x06, ids++, d, 4);
    CHECK(!avrcp_connected(&the_conn.addr), "AVRCP: the session ends with its channel");
  }
  l2cap_reset();
}

/* Our own AVCTP connection to the sink and the controller handshake. */
static void test_avrcp_outgoing(void)
{
  uint16_t       ours;
  const uint8_t *o, *r;
  size_t         n;
  uint8_t        code, d[16];

  l2cap_reset();
  avrcp_start();
  sent_count = 0;
  CHECK(avrcp_connect(&the_conn), "AVRCP: AVCTP connection asked for");
  r = sig_out(0, &code);
  CHECK(code == 0x02 && get16(r) == 0x0017, "AVRCP: L2CAP Connection Request to PSM &17");
  ours = outgoing_done_psm(0, 0x00C0, 672, 0x0017);
  CHECK(avrcp_connected(&the_conn.addr), "AVRCP: connected once the channel is configured");
  o = last_sig(0x00C0, &n);
  CHECK(o != NULL && n == 11 && (o[0] & 0x0F) == 0 && o[1] == 0x11 && o[2] == 0x0E && o[3] == 0x01 &&
        o[4] == 0xFF && o[5] == 0x30 && o[6] == 0xFF, "AVRCP: Unit Info command sent first (STATUS, unit)");
  {
    uint8_t label = o[0] >> 4;
    d[0] = (uint8_t)(label << 4 | 1 << 1); d[1] = 0x11; d[2] = 0x0E;
    d[3] = 0x0C; d[4] = 0xFF; d[5] = 0x30; d[6] = 0x07; d[7] = 0x48; d[8] = 0; d[9] = 0x19; d[10] = 0x58;
    sent_count = 0;
    data_in(ours, d, 11);
    o = last_sig(0x00C0, &n);
    CHECK(o != NULL && n == 14 && o[3] == 0x01 && o[4] == 0x48 && o[5] == 0x00 && o[9] == 0x10 && o[13] == 0x03,
          "AVRCP: after the Unit Info response, GetCapabilities(events) is sent");
  }
  l2cap_reset();
}

/* --- the browse of a device's records (after pairing an audio device) --- */

static int browsed_ok = -1;
static void browsed(conn_t *c, bool ok) { (void)c; browsed_ok = ok; }

static void test_sdp_browse(void)
{
  uint8_t        d[16], code, rsp[64];
  const uint8_t *r, *f;
  uint16_t       ours;
  size_t         n;
  const uint16_t *cl;

  l2cap_reset();
  sdp_start();
  sent_count = 0;
  CHECK(sdp_browse(&the_conn, browsed), "SDP: a browse starts");
  r = sig_out(0, &code);
  CHECK(code == 0x02 && get16(r) == 0x0001, "SDP browse: Connection Request to PSM 1");
  ours = outgoing_done_psm(0, 0x0060, 672, 0x0001);
  f = sent[sent_count - 1] + 2;
  CHECK(f[4] == 0x06 && f[9] == 0x35 && f[11] == 0x19 && f[12] == 0x10 && f[13] == 0x02 &&
        f[16] == 0x35 && f[17] == 0x03 && f[18] == 0x09 && f[19] == 0x00 && f[20] == 0x01 && f[21] == 0,
        "SDP browse: ServiceSearchAttribute for PublicBrowseRoot, attribute ServiceClassIDList, no continuation");
  /* the answer: two records, then a continuation state of 2 bytes */
  n = 0;
  rsp[n++] = 0x07; rsp[n++] = 0; rsp[n++] = 2; n += 2; n += 2;
  rsp[n++] = 0x35; rsp[n++] = 20;
  rsp[n++] = 0x35; rsp[n++] = 8; rsp[n++] = 0x09; rsp[n++] = 0x00; rsp[n++] = 0x01; rsp[n++] = 0x35; rsp[n++] = 3; rsp[n++] = 0x19; rsp[n++] = 0x11; rsp[n++] = 0x0B;
  rsp[n++] = 0x35; rsp[n++] = 8; rsp[n++] = 0x09; rsp[n++] = 0x00; rsp[n++] = 0x01; rsp[n++] = 0x35; rsp[n++] = 3; rsp[n++] = 0x19; rsp[n++] = 0x11; rsp[n++] = 0x1E;
  rsp[n++] = 2; rsp[n++] = 0xAB; rsp[n++] = 0xCD;        /* continuation */
  rsp[3] = (uint8_t)((n - 5) >> 8); rsp[4] = (uint8_t)(n - 5);
  rsp[5] = 0; rsp[6] = 22;
  sent_count = 0;
  data_in(ours, rsp, n);
  f = sent[sent_count - 1] + 2;
  CHECK(sent_count == 1 && f[4] == 0x06 && f[21] == 2 && f[22] == 0xAB && f[23] == 0xCD,
        "SDP browse: the continuation state sent back for the rest");
  CHECK(browsed_ok == -1, "SDP browse: not finished until the last answer");
  /* the rest: one record, no continuation */
  n = 0;
  rsp[n++] = 0x07; rsp[n++] = 0; rsp[n++] = 3; n += 2; n += 2;
  rsp[n++] = 0x35; rsp[n++] = 10;
  rsp[n++] = 0x35; rsp[n++] = 8; rsp[n++] = 0x09; rsp[n++] = 0x00; rsp[n++] = 0x01; rsp[n++] = 0x35; rsp[n++] = 3; rsp[n++] = 0x19; rsp[n++] = 0x11; rsp[n++] = 0x0E;
  rsp[n++] = 0;
  rsp[3] = (uint8_t)((n - 5) >> 8); rsp[4] = (uint8_t)(n - 5);
  rsp[5] = 0; rsp[6] = 12;
  data_in(ours, rsp, n);
  CHECK(browsed_ok == 1, "SDP browse: done after the last answer");
  CHECK(sdp_classes(&cl) == 3 && cl[0] == 0x110B && cl[1] == 0x111E && cl[2] == 0x110E,
        "SDP browse: the classes offered: AudioSink, Handsfree, AVRemoteControl");
  (void)d;
  l2cap_reset();
}

/* The connection attempt's ends: an LE Connection Complete exactly as
 * 7.7.65.1 lays it out (18 bytes after the subevent code: what the
 * BCM4345C0 sends, and what kint52 dropped for wanting 19), a Create
 * Connection the chip refuses in its Command Status, and a 20 s attempt
 * cancelled with nothing pending. */
static void test_le_connect_ends(void)
{
  leaddr_t           a = { { { 0x0A, 0xF4, 0x9C, 0xC0, 0x88, 0xE7 } }, 1 };
  uint8_t            e[18], p[LE_CREATE_CONN_LEN];
  le_conn_complete_t cc;
  bdaddr_t           got;

  memset(e, 0, sizeof e);
  put16(e + 1, 0x0040); e[4] = 1; memcpy(e + 5, a.addr.b, 6); put16(e + 15, 0x2A);
  CHECK(le_parse_conn_complete(e, 18, &cc) && cc.status == 0 && cc.handle == 0x0040 && cc.peer.type == 1 &&
        bt_addr_equal(&cc.peer.addr, &a.addr) && cc.timeout == 0x2A,
        "LE: an 18-byte Connection Complete is read");
  CHECK(!le_parse_conn_complete(e, 17, &cc), "LE: a 17-byte one is not");
  le_create_conn_params(&a, p);
  CHECK(p[5] == 1 && memcmp(p + 6, a.addr.b, 6) == 0 && p[12] == 0 && get16(p + 17) == 0 &&
        (uint32_t)get16(p + 19) * 8u > (1u + get16(p + 17)) * get16(p + 15) * 2u,
        "LE: Create Connection: random peer address, supervision timeout over twice the interval");

  /* refused in the Command Status */
  cmd_count = 0;
  CHECK(hog_pair_start(&a), "HOG: a pairing starts");
  CHECK(hog_row_state(&a.addr) == ROW_CONNECTING, "row: connecting, not connected, at the click");
  le_command_status(0x200D, 0x0C);
  CHECK(le_by_addr(&a.addr) == NULL && hog_job(&got, NULL, 0) == JOB_FAILED,
        "LE: a refused Create Connection frees the attempt and fails the pairing");
  CHECK(hog_row_state(&a.addr) == ROW_FAILED, "row: pairing failed");

  /* the 20 s, a cancel, and no Connection Complete for it */
  CHECK(hog_pair_start(&a), "HOG: a pairing starts again");
  cmd_count = 0;
  fake_now += 21000000ull;
  le_after_pump();
  CHECK(cmd_find(0x200E) >= 0, "LE: no answer in 20 s: Create Connection Cancel");
  fake_now += 3000000ull;
  le_after_pump();
  CHECK(le_by_addr(&a.addr) == NULL && hog_job(NULL, NULL, 0) == JOB_FAILED,
        "LE: a cancel nothing answers frees the attempt after 2 s");

  /* and the cancel answered as the spec says: status &02 */
  CHECK(hog_pair_start(&a), "HOG: a pairing starts a third time");
  fake_now += 21000000ull;
  le_after_pump();
  memset(e, 0, sizeof e);
  e[0] = 0x02;
  le_event(0x01, e, sizeof e);
  CHECK(le_by_addr(&a.addr) == NULL && hog_job(NULL, NULL, 0) == JOB_FAILED,
        "LE: Connection Complete status &02 after the cancel ends the attempt");
  fake_now += 3000000ull;
  le_after_pump();
}

/* The GATT server (c.gatt att_serve): what a device discovering this
 * machine is answered, and that every request is answered. */
static void test_att_server(void)
{
  uint8_t out[64];
  size_t  n;
  static const uint8_t mtu[] = { 0x02, 0x00, 0x02 };
  static const uint8_t group[] = { 0x10, 0x01, 0x00, 0xFF, 0xFF, 0x00, 0x28 };
  static const uint8_t chars[] = { 0x08, 0x01, 0x00, 0x05, 0x00, 0x03, 0x28 };
  static const uint8_t name[] = { 0x0A, 0x03, 0x00 };
  static const uint8_t past[] = { 0x04, 0x07, 0x00, 0xFF, 0xFF };
  static const uint8_t write[] = { 0x12, 0x03, 0x00, 0x41 };
  static const uint8_t multi[] = { 0x0E, 0x01, 0x00, 0x03, 0x00 };
  static const uint8_t cmd[] = { 0x52, 0x03, 0x00, 0x41 };
  static const uint8_t svc[] = { 0x06, 0x01, 0x00, 0xFF, 0xFF, 0x00, 0x28, 0x00, 0x18 };
  static const uint8_t badrange[] = { 0x08, 0x05, 0x00, 0x01, 0x00, 0x03, 0x28 };

  n = att_serve(NULL, mtu, sizeof mtu, out, 23);
  CHECK(n == 3 && out[0] == 0x03 && get16(out + 1) == 256, "ATT server: Exchange MTU answered, 256");
  n = att_serve(NULL, group, sizeof group, out, 23);
  CHECK(n == 14 && out[0] == 0x11 && out[1] == 6 && get16(out + 2) == 1 && get16(out + 4) == 5 &&
        get16(out + 6) == 0x1800 && get16(out + 8) == 6 && get16(out + 12) == 0x1801,
        "ATT server: primary services &1800 (1-5) and &1801 (6)");
  n = att_serve(NULL, chars, sizeof chars, out, 23);
  CHECK(n == 16 && out[0] == 0x09 && out[1] == 7 && get16(out + 2) == 2 && out[4] == 0x02 &&
        get16(out + 5) == 3 && get16(out + 7) == 0x2A00 && get16(out + 14) == 0x2A01,
        "ATT server: characteristics Device Name and Appearance");
  n = att_serve(NULL, name, sizeof name, out, 23);
  CHECK(n == 10 && out[0] == 0x0B && memcmp(out + 1, "Pi3B-test", 9) == 0, "ATT server: Device Name read: the machine's name");
  n = att_serve(NULL, svc, sizeof svc, out, 23);
  CHECK(n == 5 && out[0] == 0x07 && get16(out + 1) == 1 && get16(out + 3) == 5,
        "ATT server: Find By Type Value finds &1800");
  n = att_serve(NULL, past, sizeof past, out, 23);
  CHECK(n == 5 && out[0] == 0x01 && out[1] == 0x04 && out[4] == 0x0A, "ATT server: past the end: Attribute Not Found");
  n = att_serve(NULL, write, sizeof write, out, 23);
  CHECK(n == 5 && out[0] == 0x01 && out[4] == 0x03, "ATT server: a write: Write Not Permitted");
  n = att_serve(NULL, multi, sizeof multi, out, 23);
  CHECK(n == 5 && out[0] == 0x01 && out[1] == 0x0E && out[4] == 0x06, "ATT server: Read Multiple: Request Not Supported");
  n = att_serve(NULL, badrange, sizeof badrange, out, 23);
  CHECK(n == 5 && out[0] == 0x01 && out[4] == 0x01, "ATT server: start after end: Invalid Handle");
  CHECK(att_serve(NULL, cmd, sizeof cmd, out, 23) == 0, "ATT server: a Write Command has no answer");
}

/* Report mode (hog-lib): a bonded mouse whose HID service has a report
 * map (read in three pieces at ATT_MTU 23) and an input Report with its
 * CCCD and Report Reference: the map read whole, notifications turned on
 * for the input report, Protocol Mode written Report, and a notification
 * on the Report read by the map into a pointer movement. */
static void test_hog_report_mode(void)
{
  static const uint8_t map[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09,
    0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x05, 0x81, 0x03, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x81,
    0x25, 0x7F, 0x75, 0x08, 0x95, 0x02, 0x81, 0x06, 0xC0, 0xC0 };
  leaddr_t       a = { { { 0x0A, 0xF4, 0x9D, 0xC0, 0x88, 0xE7 } }, 1 };
  uint8_t        d[64];
  const uint8_t *o;
  size_t         n;
  leconn_t      *c;

  memset(&the_bond, 0, sizeof the_bond);
  the_bond.used = true;
  the_bond.addr = a.addr;
  the_bond.addr_type = 1;
  le_bonded = true;
  sent_count = 0;
  cmd_count = 0;
  c = le_connection_complete(0x0050, &a);
  CHECK(c != NULL, "HOG report mode: a bonded mouse connects");
  {
    /* Its Security Request while the kept key's encryption is on its
     * way, and again once it is on: no second LE Enable Encryption (a key
     * refresh on a link carrying reports), as smp_cmd_security_req. */
    unsigned starts = 0;
    uint8_t  sr[2] = { 0x0B, 0x01 };
    le_in(c, LE_CID_SMP, sr, 2);
    le_encryption_changed(0x0050, 0, true);
    le_in(c, LE_CID_SMP, sr, 2);
    for (unsigned i = 0; i < cmd_count; i++)
      starts += cmds[i] == 0x2019;
    CHECK(starts == 1, "HOG report mode: a Security Request while encrypting or encrypted starts nothing");
  }
  d[0] = 0x03; put16(d + 1, 23);
  le_in(c, LE_CID_ATT, d, 3);
  d[0] = 0x11; d[1] = 6; put16(d + 2, 0x0010); put16(d + 4, 0x0020); put16(d + 6, 0x1812);
  le_in(c, LE_CID_ATT, d, 8);
  d[0] = 0x09; d[1] = 7; n = 2;
  put16(d + n, 0x0011); d[n + 2] = 0x06; put16(d + n + 3, 0x0012); put16(d + n + 5, 0x2A4E); n += 7;
  put16(d + n, 0x0013); d[n + 2] = 0x02; put16(d + n + 3, 0x0014); put16(d + n + 5, 0x2A4B); n += 7;
  put16(d + n, 0x0015); d[n + 2] = 0x12; put16(d + n + 3, 0x0016); put16(d + n + 5, 0x2A4D); n += 7;
  put16(d + n, 0x0019); d[n + 2] = 0x0E; put16(d + n + 3, 0x001A); put16(d + n + 5, 0x2A4D); n += 7;
  le_in(c, LE_CID_ATT, d, n);
  d[0] = 0x01; d[1] = 0x08; put16(d + 2, 0x001A); d[4] = 0x0A;
  le_in(c, LE_CID_ATT, d, 5);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 3 && o[0] == 0x0A && get16(o + 1) == 0x0014, "HOG report mode: Read the Report Map");
  d[0] = 0x0B; memcpy(d + 1, map, 22);
  le_in(c, LE_CID_ATT, d, 23);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 5 && o[0] == 0x0C && get16(o + 3) == 22, "HOG report mode: Read Blob from 22");
  d[0] = 0x0D; memcpy(d + 1, map + 22, 22);
  le_in(c, LE_CID_ATT, d, 23);
  d[0] = 0x0D; memcpy(d + 1, map + 44, sizeof map - 44);
  le_in(c, LE_CID_ATT, d, 1 + sizeof map - 44);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 5 && o[0] == 0x04 && get16(o + 1) == 0x0017 && get16(o + 3) == 0x0018,
        "HOG report mode: the map whole; Find Information for the input Report's descriptors");
  d[0] = 0x05; d[1] = 1; put16(d + 2, 0x0017); put16(d + 4, 0x2902); put16(d + 6, 0x0018); put16(d + 8, 0x2908);
  le_in(c, LE_CID_ATT, d, 10);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 3 && o[0] == 0x0A && get16(o + 1) == 0x0018, "HOG report mode: Read its Report Reference");
  d[0] = 0x0B; d[1] = 1; d[2] = 1;
  le_in(c, LE_CID_ATT, d, 3);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && o[0] == 0x04 && get16(o + 1) == 0x001B, "HOG report mode: then the output Report's descriptors");
  d[0] = 0x05; d[1] = 1; put16(d + 2, 0x001B); put16(d + 4, 0x2908);
  le_in(c, LE_CID_ATT, d, 6);
  d[0] = 0x0B; d[1] = 1; d[2] = 2;
  le_in(c, LE_CID_ATT, d, 3);
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 3 && o[0] == 0x0A && get16(o + 1) == 0x0012,
        "HOG report mode: Protocol Mode read before the CCCDs (hog-lib proto_mode_read_cb)");
  /* A notification before it is ready (a keyboard woken by a key sends
   * it at once): kept, and given to the OS when ready. */
  mouse_moves = 0;
  d[0] = 0x1B; put16(d + 1, 0x0016); d[3] = 1; d[4] = 2; d[5] = 2;
  le_in(c, LE_CID_ATT, d, 6);
  CHECK(mouse_moves == 0, "HOG report mode: a notification before ready is kept, not used yet");
  sent_count = 0;
  d[0] = 0x0B; d[1] = 0;                    /* Boot */
  le_in(c, LE_CID_ATT, d, 2);
  CHECK(sent_count == 2 && sent[0][2 + 4] == 0x52 && get16(sent[0] + 2 + 5) == 0x0012 &&
        sent[0][2 + 7] == 1, "HOG report mode: Protocol Mode was Boot: Report written");
  o = le_out(LE_CID_ATT, &n);
  CHECK(o != NULL && n == 5 && o[0] == 0x12 && get16(o + 1) == 0x0017 && get16(o + 3) == 1,
        "HOG report mode: notifications on for the input Report (its CCCD, found, not assumed)");
  d[0] = 0x13;
  sent_count = 0;
  le_in(c, LE_CID_ATT, d, 1);
  CHECK(sent_count == 0, "HOG report mode: nothing written after the CCCDs (no Protocol Mode last)");
  CHECK(hog_row_state(&a.addr) == ROW_READY, "HOG report mode: ready");
  CHECK(mouse_moves == 1 && moved_dx == 2 && moved_dy == 2,
        "HOG report mode: the notification from before ready given to the OS");
  mouse_moves = 0;
  d[0] = 0x1B; put16(d + 1, 0x0016); d[3] = 1; d[4] = 5; d[5] = (uint8_t)-3;
  le_in(c, LE_CID_ATT, d, 6);
  CHECK(mouse_moves == 1 && moved_buttons == 1 && moved_dx == 5 && moved_dy == -3,
        "HOG report mode: a Report notification (ID 1 put back) moves the pointer");
  le_disconnected(0x0050, 0x08);
  le_bonded = false;
}

/* --- where pairings are kept (c.storeset) ---------------------------------- */

static unsigned moved_n;
static void note_moved(const bdaddr_t *a, void *arg) { (void)a; (void)arg; moved_n++; }

static bool text_has(const char *text, const char *addr)
{
  return strstr(text, addr) != NULL;
}

/* A system device (keyboard, mouse) is the machine's; a personal one
 * (headphones) the person's; what was in the person's file before
 * 19/11/2026 moves to the machine's, and leaves the person's only once
 * the machine's has been read back with the same key. */
static void test_store_places(void)
{
  static storeset_t s, back;
  static char       text[4096], mtext[4096], utext[4096];
  paired_t          p;
  lebond_t          b;
  unsigned          dirty;

  memset(&p, 0, sizeof p);
  p.cod[0] = 0x40; p.cod[1] = 0x25; p.cod[2] = 0x00;      /* 002540 keyboard */
  CHECK(storeset_br_system(&p), "store: a BR/EDR keyboard (major class Peripheral) is a system device");
  p.cod[0] = 0x04; p.cod[1] = 0x04; p.cod[2] = 0x24;      /* 240404 headphones */
  CHECK(!storeset_br_system(&p), "store: headphones (major class Audio/Video) are not");
  p.hid = HID_KNOWN | HID_A2DP_SINK;
  CHECK(!storeset_br_system(&p), "store: an audio sink with its stream configured is not");
  p.cod[0] = 0x0C; p.cod[1] = 0x42; p.cod[2] = 0x5A;      /* phone */
  p.hid = 0;
  CHECK(!storeset_br_system(&p), "store: a phone is not");
  p.hid = HID_KNOWN | HID_NORMALLY_CONNECTABLE;
  CHECK(storeset_br_system(&p), "store: a device whose HID record was read is");
  memset(&b, 0, sizeof b);
  b.appearance = 0x03C2;
  CHECK(storeset_le_system(&b), "store: an LE mouse (appearance &03C2) is a system device");
  b.appearance = 0x03C4;
  CHECK(storeset_le_system(&b), "store: an LE gamepad (appearance &03C4) is");
  b.appearance = 0x0941;
  CHECK(!storeset_le_system(&b), "store: an LE earbud (appearance &0941) is not");
  b.hid = HID_KNOWN;
  CHECK(storeset_le_system(&b), "store: an LE device with a HID service found is");
  CHECK(storeset_place(true, true) == STORE_MACHINE && storeset_place(false, false) == STORE_MACHINE &&
        storeset_place(false, true) == STORE_USER,
        "store: new pairings: system devices and anything at the log-in window the machine's, the rest the person's");

  /* The board's files as they were: the machine's from 16/11 with the
   * keyboard and headphones, the person's from 19/11 with the keyboard
   * paired again (a new key), the mouse and an LE keyboard. */
  memset(&s, 0, sizeof s);
  snprintf(text, sizeof text,
           "75:05:03:15:59:07 00112233445566778899AABBCCDDEEFF 4 402500 Bluetooth 3.0 Keyboard\n"
           "00:16:94:2D:64:2A 0F0E0D0C0B0A09080706050403020100 4 040424 hid=36 HD 4.50BTNC\n");
  dirty = storeset_read(&s, text, STORE_MACHINE);
  CHECK(dirty == 0 && storeset_find(&s, &(bdaddr_t){ { 0x07, 0x59, 0x15, 0x03, 0x05, 0x75 } }) != NULL,
        "store: the machine's file read, nothing to write");
  snprintf(text, sizeof text,
           "75:05:03:15:59:07 FFEEDDCCBBAA99887766554433221100 5 402500 hid=6 Bluetooth 3.0 Keyboard\n"
           "DC:2C:26:B1:15:43 A0A1A2A3A4A5A6A7A8A9AAABACADAEAF 4 802500 BM30X mouse\n"
           "CC:62:00:E0:96:9B B0B1B2B3B4B5B6B7B8B9BABBBCBDBEBF 4 0C425A HONOR Magic V5\n"
           "LE 11:22:33:44:55:66 1 C0C1C2C3C4C5C6C7C8C9CACBCCCDCECF 0 0000000000000000 16 1 - 03C1 hid=12 LE Keyboard\n");
  dirty = storeset_read(&s, text, STORE_USER);
  dirty |= storeset_settle(&s);
  CHECK(dirty & STORE_DIRTY_MACHINE, "store: log-in: the person's keyboard, mouse and LE keyboard to be moved");
  {
    paired_t *k = storeset_find(&s, &(bdaddr_t){ { 0x07, 0x59, 0x15, 0x03, 0x05, 0x75 } });
    paired_t *m = storeset_find(&s, &(bdaddr_t){ { 0x43, 0x15, 0xB1, 0x26, 0x2C, 0xDC } });
    paired_t *ph = storeset_find(&s, &(bdaddr_t){ { 0x9B, 0x96, 0xE0, 0x00, 0x62, 0xCC } });
    lebond_t *lk = storeset_le_find(&s, &(bdaddr_t){ { 0x66, 0x55, 0x44, 0x33, 0x22, 0x11 } });
    CHECK(k != NULL && k->key[0] == 0xFF && k->where == (STORE_MACHINE | STORE_IN_USER),
          "store: the keyboard paired again: the person's newer key wins, for the machine, kept in theirs until confirmed");
    CHECK(m != NULL && m->where == (STORE_MACHINE | STORE_IN_USER), "store: the mouse moves to the machine's");
    CHECK(lk != NULL && lk->where == (STORE_MACHINE | STORE_IN_USER), "store: the LE keyboard moves to the machine's");
    CHECK(ph != NULL && ph->where == STORE_USER, "store: the phone stays the person's");
  }
  storeset_text(&s, STORE_MACHINE, mtext, sizeof mtext);
  storeset_text(&s, STORE_USER, utext, sizeof utext);
  CHECK(text_has(mtext, "75:05:03:15:59:07 FFEEDDCC") && text_has(mtext, "DC:2C:26:B1:15:43") &&
        text_has(mtext, "LE 11:22:33:44:55:66") && text_has(mtext, "00:16:94:2D:64:2A") &&
        !text_has(mtext, "CC:62:00:E0:96:9B"),
        "store: the machine's file: keyboard (new key), mouse, LE keyboard, and the headphones it had; not the phone");
  CHECK(text_has(utext, "75:05:03:15:59:07") && text_has(utext, "DC:2C:26:B1:15:43") &&
        text_has(utext, "LE 11:22:33:44:55:66") && text_has(utext, "CC:62:00:E0:96:9B"),
        "store: the person's file keeps the moved devices until the machine's reads back");

  /* The machine's file read back, but with the mouse missing (a short
   * write): the mouse stays in the person's file. */
  memset(&back, 0, sizeof back);
  {
    char copy[4096], *m = strstr(mtext, "DC:2C:26:B1:15:43");
    size_t before = (size_t)(m - mtext);
    char  *after = strchr(m, '\n') + 1;
    snprintf(copy, sizeof copy, "%.*s%s", (int)before, mtext, after);
    (void)storeset_read(&back, copy, STORE_MACHINE);
  }
  moved_n = 0;
  dirty = storeset_confirm(&s, &back, note_moved, NULL);
  storeset_text(&s, STORE_USER, utext, sizeof utext);
  CHECK(dirty == STORE_DIRTY_USER && moved_n == 2, "store: read back: the keyboard and LE keyboard confirmed");
  CHECK(!text_has(utext, "75:05:03:15:59:07") && !text_has(utext, "LE 11:22:33:44:55:66") &&
        text_has(utext, "DC:2C:26:B1:15:43") && text_has(utext, "CC:62:00:E0:96:9B"),
        "store: the person's file: confirmed devices gone, the unconfirmed mouse and the phone kept");
  memset(&back, 0, sizeof back);
  (void)storeset_read(&back, mtext, STORE_MACHINE);
  moved_n = 0;
  (void)storeset_confirm(&s, &back, note_moved, NULL);
  storeset_text(&s, STORE_USER, utext, sizeof utext);
  CHECK(moved_n == 1 && !text_has(utext, "DC:2C:26:B1:15:43") && text_has(utext, "CC:62:00:E0:96:9B"),
        "store: the next write confirms the mouse too; the person's file has only the phone");

  /* Log-off: the phone put away, the machine's devices stay. */
  CHECK(storeset_drop_user(&s) == 1, "store: log-off puts away one pairing (the phone)");
  CHECK(storeset_find(&s, &(bdaddr_t){ { 0x9B, 0x96, 0xE0, 0x00, 0x62, 0xCC } }) == NULL &&
        storeset_find(&s, &(bdaddr_t){ { 0x07, 0x59, 0x15, 0x03, 0x05, 0x75 } }) != NULL &&
        storeset_le_find(&s, &(bdaddr_t){ { 0x66, 0x55, 0x44, 0x33, 0x22, 0x11 } }) != NULL,
        "store: at the log-in window: the keyboards and mouse still known, the phone not");

  /* Log-in again with the old person's file (the moved lines already
   * gone): nothing more to move; and a person's file still holding a
   * machine device with the same key is confirmed and emptied. */
  snprintf(text, sizeof text,
           "CC:62:00:E0:96:9B B0B1B2B3B4B5B6B7B8B9BABBBCBDBEBF 4 0C425A HONOR Magic V5\n"
           "DC:2C:26:B1:15:43 A0A1A2A3A4A5A6A7A8A9AAABACADAEAF 4 802500 BM30X mouse\n");
  dirty = storeset_read(&s, text, STORE_USER);
  dirty |= storeset_settle(&s);
  CHECK(dirty == STORE_DIRTY_MACHINE &&
        storeset_find(&s, &(bdaddr_t){ { 0x43, 0x15, 0xB1, 0x26, 0x2C, 0xDC } })->where == (STORE_MACHINE | STORE_IN_USER),
        "store: a leftover copy of a machine device in the person's file: marked, removed once confirmed");

  /* A device learnt to be HID after pairing (an LE bond made before its
   * HID service was found) moves from the person's file to the machine's. */
  memset(&s, 0, sizeof s);
  snprintf(text, sizeof text,
           "LE 11:22:33:44:55:77 1 D0D1D2D3D4D5D6D7D8D9DADBDCDDDEDF 0 0000000000000000 16 1 - 0000 hid=0 New\n");
  (void)storeset_read(&s, text, STORE_USER);
  CHECK(storeset_settle(&s) == 0, "store: an LE bond with nothing known of it stays the person's");
  storeset_le_find(&s, &(bdaddr_t){ { 0x77, 0x55, 0x44, 0x33, 0x22, 0x11 } })->hid = HID_KNOWN;
  CHECK(storeset_settle(&s) == STORE_DIRTY_MACHINE &&
        storeset_le_find(&s, &(bdaddr_t){ { 0x77, 0x55, 0x44, 0x33, 0x22, 0x11 } })->where == (STORE_MACHINE | STORE_IN_USER),
        "store: once its HID service is found it moves to the machine's");
  /* A keyboard paired before !Boot set Choices: the file's older line for
   * it does not replace the new key, and the file is written again. */
  memset(&s, 0, sizeof s);
  snprintf(text, sizeof text, "75:05:03:15:59:07 FFEEDDCCBBAA99887766554433221100 5 402500 Keyboard\n");
  memset(&back, 0, sizeof back);
  (void)storeset_read(&back, text, STORE_MACHINE);
  s.pairs[0] = back.pairs[0];
  s.pairs[0].key[0] = 0x11;
  CHECK(storeset_read(&s, text, STORE_MACHINE) == STORE_DIRTY_MACHINE && s.pairs[0].key[0] == 0x11,
        "store: a pairing made before the machine's file was read is kept over the file's");
  CHECK(storeset_dirty_of(STORE_MACHINE | STORE_IN_USER) == (STORE_DIRTY_MACHINE | STORE_DIRTY_USER) &&
        storeset_dirty_of(STORE_USER) == STORE_DIRTY_USER && storeset_dirty_of(STORE_MACHINE) == STORE_DIRTY_MACHINE,
        "store: forgetting rewrites the file (or both files) the device was in");
}

/* --- MIDI over Bluetooth Low Energy (Doc.Plans.BluetoothFull 5.4) ---------- */

static midimsg_t midi_got[32];
static int       midi_ports[32];
static unsigned  midi_n;
static int       midi_attached = -1;

int midiport_attach(const bdaddr_t *identity, leconn_t *c) { (void)identity; (void)c; midi_attached = 2; return 2; }
void midiport_detach(leconn_t *c) { (void)c; midi_attached = -1; }
void midiport_rx(int port, const midimsg_t *m) { if (midi_n < 32) { midi_ports[midi_n] = port; midi_got[midi_n++] = *m; } }

static void midi_emit(void *ctx, const midimsg_t *m) { (void)ctx; midiport_rx(0, m); }

static bool got(unsigned i, unsigned n, uint8_t a, uint8_t b, uint8_t c)
{
  return i < midi_n && midi_got[i].n == n && midi_got[i].b[0] == a && (n < 2 || midi_got[i].b[1] == b) &&
         (n < 3 || midi_got[i].b[2] == c);
}

static void test_blemidi(void)
{
  midiparse_t p;
  uint8_t     out[64];
  size_t      used, n;

  /* BLE-MIDI 3.1, 3.2: a note on, header &80 &80 (time 0) */
  memset(&p, 0, sizeof p);
  midi_n = 0;
  {
    static const uint8_t a[] = { 0x80, 0x81, 0x90, 0x3C, 0x64 };
    CHECK(blemidi_parse(&p, a, sizeof a, midi_emit, NULL) && got(0, 3, 0x90, 0x3C, 0x64) && midi_n == 1 &&
          midi_got[0].ms == 1, "MIDI: a note on with its timestamp (1 ms)");
  }
  /* running status: two more notes, the second with no timestamp, then a
   * timestamp and data alone */
  midi_n = 0;
  {
    static const uint8_t a[] = { 0x81, 0x82, 0x90, 0x40, 0x7F, 0x41, 0x7F, 0x83, 0x42, 0x00 };
    CHECK(blemidi_parse(&p, a, sizeof a, midi_emit, NULL) && midi_n == 3 && got(0, 3, 0x90, 0x40, 0x7F) &&
          got(1, 3, 0x90, 0x41, 0x7F) && got(2, 3, 0x90, 0x42, 0x00) && midi_got[0].ms == (1 << 7 | 2) &&
          midi_got[2].ms == (1 << 7 | 3), "MIDI: running status, with and without timestamps; the high bits from the header");
  }
  /* running status carries into the next packet */
  midi_n = 0;
  {
    static const uint8_t a[] = { 0x80, 0x84, 0x43, 0x10 };
    CHECK(blemidi_parse(&p, a, sizeof a, midi_emit, NULL) && midi_n == 1 && got(0, 3, 0x90, 0x43, 0x10),
          "MIDI: running status kept from the packet before");
  }
  /* a program change (one data byte), a real-time clock in between */
  midi_n = 0;
  {
    static const uint8_t a[] = { 0x80, 0x80, 0xC1, 0x05, 0x80, 0xF8, 0x81, 0xB0, 0x07, 0x64 };
    CHECK(blemidi_parse(&p, a, sizeof a, midi_emit, NULL) && midi_n == 3 && got(0, 2, 0xC1, 0x05, 0) &&
          got(1, 1, 0xF8, 0, 0) && got(2, 3, 0xB0, 0x07, 0x64), "MIDI: program change, a clock, a controller");
  }
  /* System Exclusive over two packets, a real-time byte inside it (3.2.3) */
  midi_n = 0;
  {
    static const uint8_t a[] = { 0x80, 0x80, 0xF0, 0x7E, 0x7F, 0x06, 0x01 };
    static const uint8_t b[] = { 0x80, 0x02, 0x03, 0x81, 0xF8, 0x04, 0x82, 0xF7 };
    CHECK(blemidi_parse(&p, a, sizeof a, midi_emit, NULL) && blemidi_parse(&p, b, sizeof b, midi_emit, NULL),
          "MIDI: System Exclusive packets parsed");
    {
      uint8_t  all[16];
      unsigned k = 0, clocks = 0;
      for (unsigned i = 0; i < midi_n; i++) {
        if (midi_got[i].n == 1 && midi_got[i].b[0] == 0xF8) { clocks++; continue; }
        for (unsigned j = 0; j < midi_got[i].n && k < sizeof all; j++)
          all[k++] = midi_got[i].b[j];
      }
      CHECK(clocks == 1 && k == 9 && all[0] == 0xF0 && all[1] == 0x7E && all[4] == 0x01 && all[5] == 0x02 &&
            all[7] == 0x04 && all[8] == 0xF7, "MIDI: F0 7E 7F 06 01 02 03 04 F7 whole, the clock taken out apart");
    }
  }
  /* not a BLE-MIDI packet */
  {
    static const uint8_t a[] = { 0x40, 0x90 };
    CHECK(!blemidi_parse(&p, a, sizeof a, midi_emit, NULL), "MIDI: no header byte: refused");
  }
  /* packets out */
  {
    static const uint8_t m[] = { 0x90, 0x3C, 0x64, 0x80, 0x3C, 0x00, 0xC0 };
    n = blemidi_build(m, sizeof m, &used, 0x0123, out, sizeof out);
    CHECK(n == 1 + 4 + 4 && used == 6 && out[0] == (0x80 | 0x02) && out[1] == (0x80 | 0x23) && out[2] == 0x90 &&
          out[5] == (0x80 | 0x23) && out[6] == 0x80, "MIDI: two messages out, each after a timestamp; the incomplete one left");
    n = blemidi_build(m, sizeof m, &used, 0, out, 7);
    CHECK(n == 5 && used == 3, "MIDI: only what fits the packet");
  }
  {
    static const uint8_t sx[] = { 0xF0, 0x01, 0x02, 0xF7, 0xF8 };
    n = blemidi_build(sx, sizeof sx, &used, 5, out, sizeof out);
    CHECK(n == 1 + 1 + 3 + 1 + 1 + 1 + 1 && used == 5 && out[1] == 0x85 && out[2] == 0xF0 && out[5] == 0x85 &&
          out[6] == 0xF7 && out[8] == 0xF8, "MIDI: System Exclusive out: timestamp before F0 and before F7");
  }
  /* the device: the MIDI service handed over, its characteristic and CCCD
   * found, notifications on, a note through to a port */
  {
    leaddr_t       a = { { { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 } }, 1 };
    leconn_t      *c;
    const uint8_t *o;
    uint8_t        r[64];
    le_setup();
    sent_count = 0;
    c = le_connection_complete(0x0050, &a);
    CHECK(c != NULL, "MIDI: an LE link");
    if (c == NULL)
      return;
    att_link_down(c);                        /* what c.hog asked on connecting is let go: it hands over after its own */
    c->state = LE_UP;                        /* an unknown device's link is being closed by c.hog: kept up here */
    sent_count = 0;
    blemidi_found(c, 0x0010, 0x0014);
    CHECK(blemidi_owns(c), "MIDI: the link is the MIDI module's");
    o = le_out(4, &n);
    CHECK(o != NULL && n == 7 && o[0] == 0x08 && get16(o + 1) == 0x0010 && get16(o + 3) == 0x0014 &&
          get16(o + 5) == 0x2803, "MIDI: Read By Type of &2803 over the service");
    r[0] = 0x09; r[1] = 21; put16(r + 2, 0x0011); r[4] = 0x16; put16(r + 5, 0x0012);
    memcpy(r + 7, blemidi_io_uuid, 16);
    sent_count = 0;
    le_in(c, 4, r, 23);
    o = le_out(4, &n);
    CHECK(o != NULL && o[0] == 0x08 && get16(o + 1) == 0x0012, "MIDI: and on from &0012");
    r[0] = 0x01; r[1] = 0x08; put16(r + 2, 0x0012); r[4] = 0x0A;
    sent_count = 0;
    le_in(c, 4, r, 5);
    o = le_out(4, &n);
    CHECK(o != NULL && n == 5 && o[0] == 0x04 && get16(o + 1) == 0x0013 && get16(o + 3) == 0x0014,
          "MIDI: Find Information after the MIDI Data I/O value");
    r[0] = 0x05; r[1] = 1; put16(r + 2, 0x0013); put16(r + 4, 0x2902);
    sent_count = 0;
    le_in(c, 4, r, 6);
    o = le_out(4, &n);
    CHECK(o != NULL && n == 5 && o[0] == 0x12 && get16(o + 1) == 0x0013 && get16(o + 3) == 0x0001,
          "MIDI: its CCCD written &0001");
    r[0] = 0x13;
    le_in(c, 4, r, 1);
    CHECK(midi_attached == 2, "MIDI: a port once notifications are on");
    midi_n = 0;
    r[0] = 0x1B; put16(r + 1, 0x0012); r[3] = 0x80; r[4] = 0x80; r[5] = 0x90; r[6] = 0x3C; r[7] = 0x64;
    le_in(c, 4, r, 8);
    CHECK(midi_n == 1 && midi_ports[0] == 2 && got(0, 3, 0x90, 0x3C, 0x64), "MIDI: a notification is a note on port 2");
    {
      static const uint8_t m[] = { 0x80, 0x3C, 0x00 };
      sent_count = 0;
      CHECK(blemidi_send(c, m, sizeof m), "MIDI: a note off sent");
      o = le_out(4, &n);
      CHECK(o != NULL && n == 3 + 5 && o[0] == 0x52 && get16(o + 1) == 0x0012 && (o[3] & 0xC0) == 0x80 &&
            (o[4] & 0x80) && o[5] == 0x80 && o[6] == 0x3C, "MIDI: by Write Command to &0012, header and timestamp first");
    }
    blemidi_link_down(c);
    CHECK(!blemidi_owns(c) && midi_attached == -1, "MIDI: the link down: the port let go");
  }
}

/* --- OBEX (Doc.Plans.BluetoothFull 5.5) ---------------------------------------- */

static char     ob_leaf[64];
static uint8_t  ob_data[20000];
static size_t   ob_n;
static int      ob_ended = -1;
static bool     ob_refuse;
static uint8_t  ob_out[16][16];
static unsigned ob_outs;

static bool ob_begin(void *ctx, const char *leaf, const char *type, uint32_t length, bool has_length)
{
  (void)ctx; (void)type; (void)length; (void)has_length;
  snprintf(ob_leaf, sizeof ob_leaf, "%s", leaf);
  ob_n = 0;
  return !ob_refuse;
}
static bool ob_take(void *ctx, const uint8_t *p, size_t n)
{
  (void)ctx;
  if (ob_n + n > sizeof ob_data)
    return false;
  memcpy(ob_data + ob_n, p, n);
  ob_n += n;
  return true;
}
static void ob_end(void *ctx, bool whole) { (void)ctx; ob_ended = whole; }
static void ob_send(void *ctx, const uint8_t *p, size_t n)
{
  (void)ctx;
  if (ob_outs < 16)
    memcpy(ob_out[ob_outs++], p, n < 16 ? n : 16);
}
static const obexsink_t ob_sink = { ob_begin, ob_take, ob_end, ob_send };

static void test_obex(void)
{
  static obexsrv_t s;
  uint8_t          pk[OBEX_OUR_MAX];
  size_t           n, o;
  obexhdrs_t       h;
  char             leaf[32];

  /* headers both ways */
  n = obex_put_name(pk, sizeof pk, "photo.jpg");
  CHECK(n == 3 + 20 && pk[0] == 0x01 && pk[1] == 0 && pk[2] == 23 && pk[3] == 0 && pk[4] == 'p' && pk[21] == 0 &&
        pk[22] == 0, "OBEX: Name in UTF-16BE ending in a 0 character, its length counting the header");
  n += obex_put_u32(pk + n, sizeof pk - n, OBEX_H_LENGTH, 70000);
  n += obex_put_bytes(pk + n, sizeof pk - n, OBEX_H_END_BODY, "abc", 3);
  CHECK(obex_headers(pk, n, &h) && h.has_name && h.name_n == 20 && h.has_length && h.length == 70000 && h.has_body &&
        h.end_of_body && h.body_n == 3 && h.body[0] == 'a', "OBEX: Name, Length and End of Body read back");
  CHECK(!obex_headers(pk, n - 1, &h), "OBEX: a header running past the end refused");
  n = obex_put_name(pk, sizeof pk, "caf\xC3\xA9 menu.v2.txt");
  obex_leaf(pk + 3, n - 3, leaf, sizeof leaf);
  CHECK(strcmp(leaf, "caf\xE9_menu/v2/txt") == 0, "OBEX: a name as a RISC OS leaf (Latin-1, '.' as '/', space as '_')");
  n = obex_connect(pk, sizeof pk, NULL, 0);
  CHECK(n == 7 && pk[0] == 0x80 && pk[2] == 7 && pk[3] == 0x10 && (pk[5] << 8 | pk[6]) == OBEX_OUR_MAX,
        "OBEX: Connect: version 1.0, our maximum packet");

  /* the server: Connect, a Put over two packets fed a few bytes at a time, Disconnect */
  memset(&s, 0, sizeof s);
  ob_outs = 0;
  ob_ended = -1;
  n = obex_connect(pk, sizeof pk, NULL, 0);
  obexsrv_rx(&s, &ob_sink, NULL, pk, n);
  CHECK(ob_outs == 1 && ob_out[0][0] == 0xA0 && ob_out[0][2] == 7 && ob_out[0][3] == 0x10 && s.connected,
        "OBEX server: Connect answered Success with its fields");
  o = 3;
  o += obex_put_name(pk + o, sizeof pk - o, "notes.txt");
  o += obex_put_u32(pk + o, sizeof pk - o, OBEX_H_LENGTH, 5000);
  {
    uint8_t body[5000];
    for (unsigned i = 0; i < sizeof body; i++)
      body[i] = (uint8_t)(i * 7);
    o += obex_put_bytes(pk + o, sizeof pk - o, OBEX_H_BODY, body, 3000);
    n = obex_frame(pk, OBEX_PUT, o - 3);
    for (size_t i = 0; i < n; i += 100)
      obexsrv_rx(&s, &ob_sink, NULL, pk + i, n - i < 100 ? n - i : 100);
    CHECK(ob_outs == 2 && ob_out[1][0] == 0x90 && strcmp(ob_leaf, "notes/txt") == 0 && ob_n == 3000,
          "OBEX server: the first Put, in pieces, answered Continue; the object begun as notes/txt");
    o = 3 + obex_put_bytes(pk + 3, sizeof pk - 3, OBEX_H_END_BODY, body + 3000, 2000);
    n = obex_frame(pk, OBEX_PUT_FINAL, o - 3);
    obexsrv_rx(&s, &ob_sink, NULL, pk, n);
    CHECK(ob_outs == 3 && ob_out[2][0] == 0xA0 && ob_ended == 1 && ob_n == 5000 && memcmp(ob_data, body, 5000) == 0 &&
          s.objects == 1, "OBEX server: the final Put answered Success, all 5000 bytes whole");
  }
  /* a Put cut off by Abort, then the link going */
  ob_ended = -1;
  o = 3 + obex_put_name(pk + 3, sizeof pk - 3, "big.bin");
  o += obex_put_bytes(pk + o, sizeof pk - o, OBEX_H_BODY, "xyz", 3);
  n = obex_frame(pk, OBEX_PUT, o - 3);
  obexsrv_rx(&s, &ob_sink, NULL, pk, n);
  pk[0] = OBEX_ABORT; pk[1] = 0; pk[2] = 3;
  obexsrv_rx(&s, &ob_sink, NULL, pk, 3);
  CHECK(ob_ended == 0 && ob_out[ob_outs - 1][0] == 0xA0, "OBEX server: Abort ends the object not whole, answered Success");
  /* refused by the sink */
  ob_refuse = true;
  o = 3 + obex_put_name(pk + 3, sizeof pk - 3, "no.txt");
  o += obex_put_bytes(pk + o, sizeof pk - o, OBEX_H_END_BODY, "n", 1);
  n = obex_frame(pk, OBEX_PUT_FINAL, o - 3);
  obexsrv_rx(&s, &ob_sink, NULL, pk, n);
  ob_refuse = false;
  CHECK(ob_out[ob_outs - 1][0] == 0xC3, "OBEX server: a refused object answered Forbidden");
  /* a Get: not done by an Object Push server here */
  pk[0] = OBEX_GET_FINAL; pk[1] = 0; pk[2] = 3;
  obexsrv_rx(&s, &ob_sink, NULL, pk, 3);
  CHECK(ob_out[ob_outs - 1][0] == 0xD1, "OBEX server: Get answered Not Implemented");
  /* a packet bigger than we take */
  pk[0] = OBEX_PUT; pk[1] = 0xFF; pk[2] = 0xFF;
  obexsrv_rx(&s, &ob_sink, NULL, pk, 3);
  CHECK(ob_out[ob_outs - 1][0] == 0xCD, "OBEX server: a packet over our maximum answered Entity Too Large");
  pk[0] = OBEX_DISCONNECT; pk[1] = 0; pk[2] = 3;
  obexsrv_rx(&s, &ob_sink, NULL, pk, 3);
  CHECK(ob_out[ob_outs - 1][0] == 0xA0 && !s.connected, "OBEX server: Disconnect answered Success");
}

/* --- BNEP (Doc.Plans.BluetoothFull 5.6) --------------------------------------- */

static void test_bnep(void)
{
  static const uint8_t us[6] = { 0xB8, 0x27, 0xEB, 1, 2, 3 }, them[6] = { 0x58, 0xCB, 0x52, 9, 8, 7 };
  static const uint8_t other[6] = { 0x02, 0, 0, 0, 0, 5 }, bcast[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  uint8_t   p[1800], reply[8], payload[1500];
  size_t    n, rn;
  bnepmsg_t m;

  n = bnep_setup_req(p, BNEP_UUID_NAP, BNEP_UUID_PANU);
  CHECK(n == 7 && p[0] == 0x01 && p[1] == 0x01 && p[2] == 2 && p[3] == 0x11 && p[4] == 0x16 && p[5] == 0x11 &&
        p[6] == 0x15, "BNEP: Setup Connection Request, NAP from PANU, 16-bit UUIDs");
  for (unsigned i = 0; i < sizeof payload; i++)
    payload[i] = (uint8_t)i;
  n = bnep_encode(p, sizeof p, them, us, 0x0800, payload, 1500, us, them);
  CHECK(n == 1 + 2 + 1500 && p[0] == BNEP_COMPRESSED && p[1] == 0x08 && p[2] == 0x00,
        "BNEP: from us to the NAP: Compressed Ethernet, a 1500-byte frame in 1503");
  n = bnep_encode(p, sizeof p, bcast, us, 0x0806, payload, 28, us, them);
  CHECK(n == 1 + 6 + 2 + 28 && p[0] == BNEP_DST_ONLY && p[1] == 0xFF && p[7] == 0x08 && p[8] == 0x06,
        "BNEP: a broadcast from us: Destination Only");
  n = bnep_encode(p, sizeof p, other, them, 0x86DD, payload, 40, us, them);
  CHECK(n == 1 + 12 + 2 + 40 && p[0] == BNEP_GENERAL, "BNEP: neither end ours: General Ethernet");
  CHECK(bnep_encode(p, 100, them, us, 0x0800, payload, 1500, us, them) == 0, "BNEP: no room: nothing");

  /* frames in, each kind */
  p[0] = BNEP_COMPRESSED; p[1] = 0x08; p[2] = 0x00; memcpy(p + 3, payload, 60);
  CHECK(bnep_decode(p, 63, us, them, false, &m, reply, &rn) == BNEP_FRAME && memcmp(m.dst, us, 6) == 0 &&
        memcmp(m.src, them, 6) == 0 && m.proto == 0x0800 && m.n == 60 && m.payload == p + 3 && rn == 0,
        "BNEP: Compressed in: to us from the NAP");
  p[0] = BNEP_SRC_ONLY; memcpy(p + 1, other, 6); p[7] = 0x08; p[8] = 0x06;
  CHECK(bnep_decode(p, 9 + 28, us, them, false, &m, reply, &rn) == BNEP_FRAME && memcmp(m.src, other, 6) == 0 &&
        memcmp(m.dst, us, 6) == 0 && m.proto == 0x0806 && m.n == 28, "BNEP: Source Only in");
  p[0] = BNEP_GENERAL | 0x80; memcpy(p + 1, bcast, 6); memcpy(p + 7, other, 6); p[13] = 0x08; p[14] = 0x00;
  p[15] = 0x80; p[16] = 1; p[17] = 0xAA;   /* an extension, another after it */
  p[18] = 0x00; p[19] = 2; p[20] = 0xBB; p[21] = 0xCC;
  memcpy(p + 22, payload, 20);
  CHECK(bnep_decode(p, 42, us, them, false, &m, reply, &rn) == BNEP_FRAME && m.payload == p + 22 && m.n == 20 &&
        memcmp(m.dst, bcast, 6) == 0, "BNEP: General in with two extension headers skipped");
  p[0] = BNEP_GENERAL | 0x80; p[15] = 0x00; p[16] = 50;
  CHECK(bnep_decode(p, 20, us, them, false, &m, reply, &rn) == BNEP_BAD, "BNEP: an extension running off the end: bad");

  /* control */
  p[0] = 0x01; p[1] = BNEP_SETUP_RSP; p[2] = 0; p[3] = 0;
  CHECK(bnep_decode(p, 4, us, them, false, &m, reply, &rn) == BNEP_SETUP_DONE && m.code == 0 && rn == 0,
        "BNEP: Setup Connection Response, success");
  p[3] = 4;
  CHECK(bnep_decode(p, 4, us, them, false, &m, reply, &rn) == BNEP_SETUP_DONE && m.code == 4,
        "BNEP: Setup Connection Response, Not Allowed");
  p[0] = 0x01; p[1] = BNEP_FILTER_NET_SET; p[2] = 0; p[3] = 4; p[4] = 0x08; p[5] = 0x00; p[6] = 0x08; p[7] = 0x06;
  CHECK(bnep_decode(p, 8, us, them, false, &m, reply, &rn) == BNEP_NONE && rn == 4 && reply[0] == 0x01 &&
        reply[1] == BNEP_FILTER_NET_RSP && reply[2] == 0 && reply[3] == 0, "BNEP: Filter Net Type Set answered Success");
  p[1] = BNEP_FILTER_MULTI_SET; p[3] = 0;
  CHECK(bnep_decode(p, 4, us, them, false, &m, reply, &rn) == BNEP_NONE && rn == 4 && reply[1] == BNEP_FILTER_MULTI_RSP,
        "BNEP: Filter Multicast Address Set answered Success");
  p[1] = BNEP_SETUP_REQ; p[2] = 2; p[3] = 0x11; p[4] = 0x15; p[5] = 0x11; p[6] = 0x16;
  CHECK(bnep_decode(p, 7, us, them, false, &m, reply, &rn) == BNEP_NONE && rn == 4 && reply[1] == BNEP_SETUP_RSP &&
        reply[3] == 4, "BNEP: a Setup Connection Request to us (a PANU) answered Not Allowed");
  p[4] = 0x16; p[6] = 0x15;                 /* the NAP, from a PANU */
  CHECK(bnep_decode(p, 7, us, them, true, &m, reply, &rn) == BNEP_SETUP_IN && rn == 4 && reply[3] == 0,
        "BNEP: as a NAP, a PANU's request for the NAP answered Success");
  p[6] = 0x17;
  CHECK(bnep_decode(p, 7, us, them, true, &m, reply, &rn) == BNEP_NONE && reply[3] == 2,
        "BNEP: as a NAP, a request from a GN answered Invalid Source UUID");
  {
    static const uint8_t r128[] = { 0x01, 0x01, 16,
      0x00, 0x00, 0x11, 0x16, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB,
      0x00, 0x00, 0x11, 0x15, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB };
    CHECK(bnep_decode(r128, sizeof r128, us, them, true, &m, reply, &rn) == BNEP_SETUP_IN && reply[3] == 0,
          "BNEP: as a NAP, 128-bit UUIDs on the base UUID taken");
  }
  p[1] = 0x42;
  CHECK(bnep_decode(p, 2, us, them, false, &m, reply, &rn) == BNEP_NONE && rn == 3 && reply[1] == BNEP_NOT_UNDERSTOOD &&
        reply[2] == 0x42, "BNEP: an unknown control type answered Command Not Understood");
  p[0] = 0x05;
  CHECK(bnep_decode(p, 3, us, them, false, &m, reply, &rn) == BNEP_BAD, "BNEP: an unknown packet type: bad");
}

/* --- HCI over USB: packets from a pipe's pieces (Doc.Plans.BluetoothFull 5.7) -- */

static uint8_t  ua_got[8][300];
static size_t   ua_len[8];
static unsigned ua_n;

static void ua_emit(void *ctx, const uint8_t *p, size_t n)
{
  (void)ctx;
  if (ua_n < 8 && n <= sizeof ua_got[0]) {
    memcpy(ua_got[ua_n], p, n);
    ua_len[ua_n++] = n;
  }
}

static void test_usbhci(void)
{
  static usbhci_asm_t ev = { .type = 4 }, acl = { .type = 2 };
  uint8_t e[2 + 12], a[2 * (4 + 27)];

  /* Command Complete for Read BD_ADDR, in pieces of 16 and less (an
   * interrupt endpoint's packets) */
  e[0] = 0x0E; e[1] = 12; e[2] = 1; e[3] = 0x09; e[4] = 0x10; e[5] = 0;
  for (unsigned i = 0; i < 6; i++) e[6 + i] = (uint8_t)(0x10 + i);
  e[12] = 0; e[13] = 0;
  ua_n = 0;
  usbhci_asm_feed(&ev, e, 5, ua_emit, NULL);
  CHECK(ua_n == 0, "USB HCI: part of an event: nothing yet");
  usbhci_asm_feed(&ev, e + 5, 9, ua_emit, NULL);
  CHECK(ua_n == 1 && ua_len[0] == 15 && ua_got[0][0] == 4 && ua_got[0][1] == 0x0E && ua_got[0][7] == 0x10,
        "USB HCI: an event whole, with H4's type byte 4 in front");
  /* an event with no parameters */
  {
    static const uint8_t z[2] = { 0x1A, 0 };
    ua_n = 0;
    usbhci_asm_feed(&ev, z, 2, ua_emit, NULL);
    CHECK(ua_n == 1 && ua_len[0] == 3, "USB HCI: an event with no parameters");
  }
  /* two ACL packets in one bulk transfer, then one split over two */
  for (unsigned k = 0; k < 2; k++) {
    uint8_t *p = a + k * 31;
    p[0] = 0x40; p[1] = 0x20; p[2] = 27; p[3] = 0;
    memset(p + 4, (int)(0xA0 + k), 27);
  }
  ua_n = 0;
  usbhci_asm_feed(&acl, a, sizeof a, ua_emit, NULL);
  CHECK(ua_n == 2 && ua_len[0] == 32 && ua_got[0][0] == 2 && ua_got[1][5] == 0xA1,
        "USB HCI: two ACL packets in one transfer, each with type byte 2");
  ua_n = 0;
  usbhci_asm_feed(&acl, a, 3, ua_emit, NULL);
  usbhci_asm_feed(&acl, a + 3, 28, ua_emit, NULL);
  CHECK(ua_n == 1 && ua_len[0] == 32, "USB HCI: an ACL packet split inside its header put together");
  /* SCO: a 60-byte mSBC packet (3-byte header) in 17-byte isochronous packets */
  {
    static usbhci_asm_t sco = { .type = 3 };
    uint8_t s[63];
    s[0] = 0x06; s[1] = 0x00; s[2] = 60;
    for (unsigned i = 0; i < 60; i++) s[3 + i] = (uint8_t)i;
    ua_n = 0;
    for (unsigned i = 0; i < sizeof s; i += 17)
      usbhci_asm_feed(&sco, s + i, sizeof s - i < 17 ? sizeof s - i : 17, ua_emit, NULL);
    CHECK(ua_n == 1 && ua_len[0] == 64 && ua_got[0][0] == 3 && ua_got[0][3] == 60 && ua_got[0][63] == 59,
          "USB HCI: an SCO packet from 17-byte isochronous packets, type byte 3");
  }
  CHECK(usbhci_sco_alternate(false) == 2 && usbhci_sco_alternate(true) == 1,
        "USB HCI: voice alternate settings: 2 for 16-bit CVSD, 1 for transparent (Vol 4 Part B 2.1.1)");
}

/* --- USB adapters' firmware (Doc.Plans.BluetoothFull 8.8, 8.4) --------------- */

static void test_usbfw(void)
{
  /* a small epatch: two patches, chip ids 1 and 2 */
  uint8_t     f[14 + 4 + 4 + 8 + 8 + 12 + 4], out[64], param[1 + RTL_CHUNK];
  const char *why;
  size_t      n;
  static const uint8_t cfg[3] = { 0x55, 0xAB, 0x23 };

  memset(f, 0, sizeof f);
  memcpy(f, "Realtech", 8);
  f[8] = 0x11; f[9] = 0x22; f[10] = 0x33; f[11] = 0x44;     /* firmware version */
  f[12] = 2;                                                   /* two patches */
  f[14] = 1; f[16] = 2;                                        /* chip ids */
  f[18] = 8; f[20] = 12;                                       /* lengths */
  f[22] = 30; f[26] = 38;                                      /* offsets */
  for (unsigned i = 0; i < 8; i++) f[30 + i] = (uint8_t)(0xA0 + i);
  for (unsigned i = 0; i < 12; i++) f[38 + i] = (uint8_t)(0xB0 + i);
  f[50] = 0x51; f[51] = 0x04; f[52] = 0xFD; f[53] = 0x77;
  n = rtl_patch(f, sizeof f, cfg, sizeof cfg, 1, out, sizeof out, &why);
  CHECK(n == 12 + 3 && out[0] == 0xB0 && out[7] == 0xB7 && out[8] == 0x11 && out[11] == 0x44 && out[12] == 0x55,
        "Realtek: ROM version 1 takes chip id 2's patch, its last word the firmware version, the config after");
  n = rtl_patch(f, sizeof f, NULL, 0, 0, out, sizeof out, &why);
  CHECK(n == 8 && out[4] == 0x11, "Realtek: ROM version 0 takes chip id 1's");
  CHECK(rtl_patch(f, sizeof f, NULL, 0, 5, out, sizeof out, &why) == 0 && why != NULL,
        "Realtek: no patch for ROM version 5: refused, saying why");
  f[53] = 0;
  CHECK(rtl_patch(f, sizeof f, NULL, 0, 1, out, sizeof out, &why) == 0, "Realtek: no extension signature: refused");
  {
    static uint8_t big[300 * RTL_CHUNK];
    CHECK(rtl_piece(big, 3 * RTL_CHUNK - 10, 0, param) == 1 + RTL_CHUNK && param[0] == 0,
          "Realtek: piece 0, index 0, 252 bytes");
    CHECK(rtl_piece(big, 3 * RTL_CHUNK - 10, 2, param) == 1 + RTL_CHUNK - 10 && param[0] == 0x82,
          "Realtek: the last piece, index 2 with &80 set");
    CHECK(rtl_piece(big, sizeof big, 0x80, param) == 1 + RTL_CHUNK && param[0] == 1 &&
          rtl_piece(big, sizeof big, 0x81, param) && param[0] == 2,
          "Realtek: index 128 starts again at 1");
    CHECK(rtl_piece(big, 10, 1, param) == 0, "Realtek: past the end, nothing");
  }
  CHECK(rtl_chip(0x8761, 0x000B) != NULL && rtl_chip(0x1234, 0x000B) == NULL, "Realtek: the RTL8761BU known");
  /* the real file, if this host has linux-firmware (the test does not need it) */
  {
    FILE *h = fopen("work/rtl8761bu_fw.bin", "rb");
    if (h != NULL) {
      static uint8_t fw[100000], o[100000];
      size_t         fn = fread(fw, 1, sizeof fw, h);
      fclose(h);
      n = rtl_patch(fw, fn, NULL, 0, 1, o, sizeof o, &why);
      CHECK(n == 30204 && memcmp(o + n - 4, fw + 8, 4) == 0,
            "Realtek: linux-firmware's rtl8761bu_fw.bin: ROM version 1's patch, 30204 bytes");
    }
  }
  /* Intel: a TLV version answer, an AX210's tops */
  {
    static const uint8_t tlv[] = { 0x10, 4, 0x10, 0x04, 0x00, 0x00, 0x11, 4, 0x10, 0x04, 0x00, 0x00,
                                   0x1C, 1, 0x01, 0x99, 2, 0xAA, 0xBB };
    intel_version_t v;
    char            name[32];
    CHECK(intel_version(tlv, sizeof tlv, &v) && v.image_type == 1, "Intel: the TLV version read, bootloader");
    intel_fw_name(&v, name, sizeof name);
    CHECK(strcmp(name, "ibt-0041-0041/sfi") == 0, "Intel: an AX210's file ibt-0041-0041");
  }
}

int main(void)
{
  test_crypto();
  test_sbc();
  test_sdp_browse();
  test_avrcp();
  test_avrcp_outgoing();
  test_avdtp_initiator();
  test_avdtp_xq();
  test_avdtp_ldac();
  test_avdtp_acceptor();
  test_avdtp_aptx();
  test_sdp_a2dp_record();
  test_h4();
  test_hidparse();
  test_hidparse_qemu();
  test_hid_incoming();
  test_hid_no_descriptor();
  test_hid_gamepad();
  test_sdp_then_hid();
  test_inquiry();
  test_sdp_server();
  test_pending_security();
  test_host_reconnect();
  test_le_scan();
  test_le_pair_legacy_and_hog();
  test_le_pair_sc();
  test_le_reconnect();
  test_le_rescan();
  test_le_connect_ends();
  test_att_server();
  test_hog_report_mode();
  test_store_places();
  test_rfcomm();
  test_blemidi();
  test_obex();
  test_bnep();
  test_usbhci();
  test_usbfw();
  printf("Bluetooth host tests: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
