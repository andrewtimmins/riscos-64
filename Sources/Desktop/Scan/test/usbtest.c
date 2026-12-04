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

/* usbtest: SANE's USB layer with the port's RiscOS-64 method
 * (Ports.recipes.sane-backends files.sanei_usb_riscos.c and patches/1),
 * built for the host with riscos_usb_swi answered here by a fake USB
 * module: USB1 a hub, USB2 a USB disc, USB3 a scanner (vendor class
 * interface with bulk in &81, bulk out &02 and interrupt in &83), every
 * other address empty.  What the backends call (find, open, endpoints,
 * bulk and interrupt transfers, control messages, clear halt, close) is
 * checked against what reaches USB_ControlRequest and USB_Transfer. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sane/sane.h"
#include "sane/sanei_usb.h"

static int checks, failed;

#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                           printf(__VA_ARGS__); printf("\n"); } } while (0)

/* --- the fake USB module ------------------------------------------------------------------ */

static unsigned char out_data[200000];
static long          out_len;
static long          in_left = 0;          /* bytes the bulk IN endpoint has to give */
static int           releases, clears, vendor_requests, transfers;

static const unsigned char hub_dev[18] = { 18, 1, 0, 2, 9, 0, 1, 64, 0x24, 0x04, 0x14, 0x25 };
static const unsigned char disc_dev[18] = { 18, 1, 0, 2, 0, 0, 0, 64, 0x81, 0x07, 0x81, 0x55 };
static const unsigned char disc_cfg[] = { 9, 2, 32, 0, 1, 1, 0, 0x80, 50,
                                          9, 4, 0, 0, 2, 8, 6, 80, 0,
                                          7, 5, 0x81, 2, 0, 2, 0, 7, 5, 0x02, 2, 0, 2, 0 };
static const unsigned char scan_dev[18] = { 18, 1, 0, 2, 0, 0, 0, 64, 0xA9, 0x04, 0x05, 0x19, 0, 1 };
static const unsigned char scan_cfg[] = { 9, 2, 39, 0, 1, 1, 0, 0x80, 50,
                                          9, 4, 0, 0, 3, 0xFF, 0xFF, 0xFF, 0,
                                          7, 5, 0x81, 2, 0, 2, 0,
                                          7, 5, 0x02, 2, 0, 2, 0,
                                          7, 5, 0x83, 3, 1, 0, 8 };

static int address_of(const char *name)
{
  return strncmp(name, "USB", 3) == 0 ? atoi(name + 3) : 0;
}

int riscos_usb_swi(int swi, long r[8]);
int riscos_usb_swi(int swi, long r[8])
{
  int a = address_of((const char *)r[1]);

  if (a < 1 || a > 3)
    return 0x81F1F1;                        /* No such USB device */
  if (swi == 0x5520A) {
    unsigned type = r[3] & 0xFF, req = (r[3] >> 8) & 0xFF, value = (r[3] >> 16) & 0xFFFF;
    unsigned index = r[4] & 0xFFFF, len = (r[4] >> 16) & 0xFFFF;
    const unsigned char *d = NULL;
    size_t n = 0;

    CHECK(r[0] == 0 && r[6] == 0 && r[2] > 0 && r[2] <= 6000, "ControlRequest registers");
    if (type == 0x80 && req == 6 && value == 0x0100) {
      d = a == 1 ? hub_dev : a == 2 ? disc_dev : scan_dev;
      n = 18;
    } else if (type == 0x80 && req == 6 && value == 0x0200 && a != 1) {
      d = a == 2 ? disc_cfg : scan_cfg;
      n = a == 2 ? sizeof disc_cfg : sizeof scan_cfg;
    } else if (type == 0x02 && req == 1 && value == 0 && a == 3) {
      CHECK(index == 0x81 || index == 0x02, "clear halt of endpoint &%X", index);
      clears++;
      r[0] = 0;
      return 0;
    } else if ((type & 0x60) == 0x40 && a == 3) {
      vendor_requests++;
      if (type & 0x80)
        memset((void *)r[5], 0x5A, len);
      r[0] = len;
      return 0;
    } else
      return 0x81F1F3;                      /* refused */
    if (n > len)
      n = len;
    memcpy((void *)r[5], d, n);
    r[0] = (long)n;
    return 0;
  }
  if (swi == 0x5520C) {
    if (r[0] == 1) {
      releases++;
      return 0;
    }
    CHECK(r[0] == 0 && r[5] > 0 && r[5] <= 65536, "Transfer registers (length %ld)", r[5]);
    CHECK(a == 3, "Transfer to the scanner only");
    transfers++;
    if (r[3] == 0x02) {
      memcpy(out_data + out_len, (void *)r[4], (size_t)r[5]);
      out_len += r[5];
      r[0] = r[5];
      return 0;
    }
    if (r[3] == 0x81) {
      long n = r[5] < in_left ? r[5] : in_left;
      for (long i = 0; i < n; i++)
        ((unsigned char *)r[4])[i] = (unsigned char)(in_left - i);
      in_left -= n;
      r[0] = n;
      return 0;
    }
    if (r[3] == 0x83) {
      ((unsigned char *)r[4])[0] = 0x42;
      r[0] = 1;
      return 0;
    }
    return 0x81F1F2;
  }
  return 0x1E6;
}

/* --- the backend's side ------------------------------------------------------------------- */

static char attached[32];
static int  attaches;

static SANE_Status attach(SANE_String_Const name)
{
  snprintf(attached, sizeof attached, "%s", name);
  attaches++;
  return SANE_STATUS_GOOD;
}

int main(void)
{
  SANE_Int dn = -1, vendor = 0, product = 0;
  SANE_Byte buf[150000];
  size_t    n;
  struct sanei_usb_dev_descriptor desc;

  sanei_usb_init();
  CHECK(sanei_usb_find_devices(0x04A9, 0x1905, attach) == SANE_STATUS_GOOD, "find");
  CHECK(attaches == 1 && strcmp(attached, "USB3") == 0, "the scanner found as USB3 (%d, %s)",
        attaches, attached);
  attaches = 0;
  sanei_usb_find_devices(0x0781, 0x5581, attach);
  CHECK(attaches == 0, "a USB disc is not taken for a scanner");
  CHECK(sanei_usb_get_vendor_product_byname("USB3", &vendor, &product) == SANE_STATUS_GOOD &&
        vendor == 0x04A9 && product == 0x1905, "vendor and product by name");

  CHECK(sanei_usb_open("USB3", &dn) == SANE_STATUS_GOOD && dn >= 0, "open");
  CHECK(sanei_usb_get_endpoint(dn, USB_DIR_IN | USB_ENDPOINT_TYPE_BULK) == 0x81 &&
        sanei_usb_get_endpoint(dn, USB_DIR_OUT | USB_ENDPOINT_TYPE_BULK) == 0x02 &&
        sanei_usb_get_endpoint(dn, USB_DIR_IN | USB_ENDPOINT_TYPE_INTERRUPT) == 0x83,
        "endpoints from the configuration descriptor");
  CHECK(sanei_usb_set_configuration(dn, 1) == SANE_STATUS_GOOD, "set configuration");
  CHECK(sanei_usb_claim_interface(dn, 0) == SANE_STATUS_GOOD, "claim");

  for (int i = 0; i < 100000; i++)
    buf[i] = (SANE_Byte)(i * 7);
  n = 100000;
  CHECK(sanei_usb_write_bulk(dn, buf, &n) == SANE_STATUS_GOOD && n == 100000, "write 100000 bytes");
  CHECK(out_len == 100000 && memcmp(out_data, buf, 100000) == 0 && transfers == 2,
        "the write in two transfers of at most 64 KB (%d)", transfers);

  in_left = 70000;
  n = 120000;
  CHECK(sanei_usb_read_bulk(dn, buf, &n) == SANE_STATUS_GOOD && n == 70000,
        "a read of 120000 ends at the short packet: %zu", n);
  CHECK(buf[0] == (SANE_Byte)70000 && buf[69999] == 1, "the data read");
  in_left = 0;
  n = 64;
  CHECK(sanei_usb_read_bulk(dn, buf, &n) == SANE_STATUS_EOF && n == 0, "nothing to read is EOF");

  n = 8;
  CHECK(sanei_usb_read_int(dn, buf, &n) == SANE_STATUS_GOOD && n == 1 && buf[0] == 0x42, "interrupt");
  CHECK(sanei_usb_control_msg(dn, 0xC0, 0x0C, 0x1234, 0, 4, buf) == SANE_STATUS_GOOD &&
        buf[0] == 0x5A && vendor_requests == 1, "a vendor request in");
  CHECK(sanei_usb_control_msg(dn, 0x40, 0x0C, 0x1234, 0, 4, buf) == SANE_STATUS_GOOD &&
        vendor_requests == 2, "a vendor request out");
  CHECK(sanei_usb_get_descriptor(dn, &desc) == SANE_STATUS_GOOD && desc.bcd_dev == 0x100 &&
        desc.max_packet_size == 64 && desc.dev_class == 0, "device descriptor");
  CHECK(sanei_usb_clear_halt(dn) == SANE_STATUS_GOOD && clears == 2 && releases == 1,
        "clear halt clears both bulk endpoints and lets the pipes go");
  sanei_usb_close(dn);
  CHECK(releases == 2, "close releases the device");
  sanei_usb_exit();
  printf("usbtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
