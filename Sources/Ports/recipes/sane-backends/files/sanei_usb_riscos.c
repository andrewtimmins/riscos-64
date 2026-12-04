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

/* sanei_usb_riscos.c: SANE's USB access on RiscOS-64 (Doc.Plans.Scanners
 * 2.2).  Included by sanei_usb.c (patches/1) after store_device, so it
 * reaches that file's device table; built only with SANEI_USB_RISCOS64.
 *
 * The USB module gives programs two SWIs (Sources.HWSupport.USB
 * h.usbprogram): USB_ControlRequest (&5520A) for endpoint 0 and
 * USB_Transfer (&5520C) for bulk and interrupt endpoints.  A device is
 * named "USB<address>" as Service_USB names it, and that is its SANE
 * device name.  Devices are found by asking each address for its device
 * descriptor: an address with no device fails without touching the bus.
 *
 * The SWIs are reached through riscos_usb_swi, which the host test
 * (Sources.Desktop.Scan test) replaces with a fake device. */

#ifndef RISCOS_USB_SWI
#include "kernel.h"
static int riscos_usb_swi(int swi, long r[8])
{
  _kernel_swi_regs regs;
  _kernel_oserror *e;
  int              i;

  for (i = 0; i < 8; i++)
    regs.r[i] = r[i];
  e = _kernel_swi(swi, &regs, &regs);
  if (e != NULL)
    {
      DBG (5, "sanei_usb (RiscOS-64): SWI &%X: %s (&%X)\n", swi, e->errmess, e->errnum);
      return e->errnum;
    }
  for (i = 0; i < 8; i++)
    r[i] = regs.r[i];
  return 0;
}
#else
static int riscos_usb_swi(int swi, long r[8]);
#endif

#define RISCOS_USB_CONTROL  0x5520A
#define RISCOS_USB_TRANSFER 0x5520C
#define RISCOS_USB_STALLED  0x81F1F3
#define RISCOS_USB_TIMEOUT  0x81F1F4

static int riscos_timeout_cs = 3000;      /* sanei_usb_set_timeout's, 30 s at first */

static int riscos_control (const char *name, int rtype, int req, int value,
                           int index, int len, void *data, long *moved)
{
  long r[8] = { 0 };
  int  e;

  r[0] = 0;
  r[1] = (long) name;
  r[2] = riscos_timeout_cs > 6000 ? 6000 : riscos_timeout_cs;
  r[3] = (rtype & 0xFF) | (req & 0xFF) << 8 | (long) (value & 0xFFFF) << 16;
  r[4] = (index & 0xFFFF) | (long) (len & 0xFFFF) << 16;
  r[5] = (long) data;
  r[6] = 0;
  e = riscos_usb_swi (RISCOS_USB_CONTROL, r);
  if (moved)
    *moved = e == 0 ? r[0] : 0;
  return e;
}

/* A bulk or interrupt transfer: bytes moved, or -1. */
static long riscos_transfer (const char *name, int ep, void *buf, size_t n)
{
  long   total = 0;
  char  *p = buf;

  while (n > 0)
    {
      long   r[8] = { 0 };
      size_t chunk = n > 65536 ? 65536 : n;

      r[0] = 0;
      r[1] = (long) name;
      r[2] = riscos_timeout_cs > 6000 ? 6000 : riscos_timeout_cs;
      r[3] = ep;
      r[4] = (long) p;
      r[5] = (long) chunk;
      if (riscos_usb_swi (RISCOS_USB_TRANSFER, r) != 0)
        return total > 0 ? total : -1;
      total += r[0];
      p += r[0];
      n -= (size_t) r[0];
      if ((size_t) r[0] < chunk)
        break;                            /* a short packet ends it */
    }
  return total;
}

static void riscos_release (const char *name)
{
  long r[8] = { 0 };

  r[0] = 1;
  r[1] = (long) name;
  (void) riscos_usb_swi (RISCOS_USB_TRANSFER, r);
}

/* The configuration descriptor, whole, into buf (size bytes): its length,
 * or 0. */
static int riscos_config (const char *name, unsigned char *buf, int size)
{
  long got = 0;
  int  total;

  if (riscos_control (name, 0x80, 6, 0x0200, 0, 9, buf, &got) != 0 || got < 9)
    return 0;
  total = buf[2] | buf[3] << 8;
  if (total > size)
    total = size;
  if (riscos_control (name, 0x80, 6, 0x0200, 0, total, buf, &got) != 0 || got < 9)
    return 0;
  return (int) got;
}

/* The first interface that looks like a scanner's, as libusb_scan_devices
 * chooses: any, if the device's class is vendor specific; else one whose
 * class is vendor specific, per interface, still image or data.  -1 if
 * none. */
static int riscos_scanner_interface (int device_class, const unsigned char *c, int n)
{
  int i;

  for (i = 0; i + 2 <= n && c[i] >= 2; i += c[i])
    if (c[i + 1] == 4 && i + 9 <= n && c[i + 3] == 0)
      {
        int cls = c[i + 5];

        if (device_class == 0xFF)
          return c[i + 2];
        if (device_class == 0 && (cls == 0xFF || cls == 0 || cls == 6 || cls == 16))
          return c[i + 2];
      }
  return -1;
}

static void riscos_scan_devices (void)
{
  int address;

  DBG (4, "%s: looking for USB devices (RiscOS-64 USB_ControlRequest)\n", __func__);
  for (address = 1; address <= 127; address++)
    {
      char             name[8];
      unsigned char    d[18], c[512];
      long             got = 0;
      int              n, interface;
      device_list_type device;

      snprintf (name, sizeof name, "USB%d", address);
      if (riscos_control (name, 0x80, 6, 0x0100, 0, 18, d, &got) != 0 || got < 18)
        continue;
      if (d[4] == 9)
        continue;                         /* a hub */
      if ((n = riscos_config (name, c, sizeof c)) == 0)
        continue;
      if ((interface = riscos_scanner_interface (d[4], c, n)) < 0)
        {
          DBG (5, "%s: %s (0x%04x/0x%04x) doesn't look like a scanner\n", __func__,
               name, d[8] | d[9] << 8, d[10] | d[11] << 8);
          continue;
        }
      memset (&device, 0, sizeof (device));
      device.devname = strdup (name);
      if (!device.devname)
        return;
      device.vendor = d[8] | d[9] << 8;
      device.product = d[10] | d[11] << 8;
      device.method = sanei_usb_method_riscos;
      device.interface_nr = interface;
      device.alt_setting = 0;
      DBG (4, "%s: found USB device (0x%04x/0x%04x) interface %d at %s\n", __func__,
           device.vendor, device.product, interface, name);
      store_device (device);
    }
}

/* The endpoints of the device's interface (alternate setting 0). */
static SANE_Status riscos_open (device_list_type *dev)
{
  unsigned char c[512];
  int           n = riscos_config (dev->devname, c, sizeof c), i, mine = 0;

  if (n == 0)
    {
      DBG (1, "sanei_usb_open: no configuration descriptor from %s\n", dev->devname);
      return SANE_STATUS_IO_ERROR;
    }
  dev->bulk_in_ep = dev->bulk_out_ep = 0;
  dev->int_in_ep = dev->int_out_ep = 0;
  dev->iso_in_ep = dev->iso_out_ep = 0;
  dev->control_in_ep = dev->control_out_ep = 0;
  for (i = 0; i + 2 <= n && c[i] >= 2; i += c[i])
    {
      if (c[i + 1] == 4 && i + 9 <= n)
        mine = c[i + 2] == dev->interface_nr && c[i + 3] == 0;
      else if (c[i + 1] == 5 && i + 7 <= n && mine)
        {
          int  address = c[i + 2], type = c[i + 3] & 3, in = (address & 0x80) != 0;
          int *slot = NULL;

          switch (type)
            {
            case 1: slot = in ? &dev->iso_in_ep : &dev->iso_out_ep; break;
            case 2: slot = in ? &dev->bulk_in_ep : &dev->bulk_out_ep; break;
            case 3: slot = in ? &dev->int_in_ep : &dev->int_out_ep; break;
            }
          if (slot != NULL && *slot == 0)
            *slot = address;
          DBG (5, "sanei_usb_open: %s endpoint 0x%02x, type %d\n", dev->devname, address, type);
        }
    }
  return SANE_STATUS_GOOD;
}

/* After a halt is cleared the device's data toggle is DATA0: the pipes are
 * let go, so the next transfer opens them afresh at DATA0 too. */
static SANE_Status riscos_clear_halt (device_list_type *dev)
{
  int e = 0;

  if (dev->bulk_in_ep)
    e |= riscos_control (dev->devname, 0x02, 1, 0, dev->bulk_in_ep, 0, NULL, NULL);
  if (dev->bulk_out_ep)
    e |= riscos_control (dev->devname, 0x02, 1, 0, dev->bulk_out_ep, 0, NULL, NULL);
  riscos_release (dev->devname);
  return e == 0 ? SANE_STATUS_GOOD : SANE_STATUS_INVAL;
}
