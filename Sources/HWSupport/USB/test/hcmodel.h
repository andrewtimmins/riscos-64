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

/* What the host tests of the EHCI and OHCI drivers share: the DMA pool
 * the drivers' descriptors live in (with bus addresses the models turn
 * back into pointers), a clock that the drivers' waits move on, the
 * fake USB device the models talk to, and the checks. */

#ifndef hcmodel_h
#define hcmodel_h

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "usbdi.h"
#include "usbhc.h"

extern unsigned failures, checks;
void check(bool ok, const char *what);

/* The pool: 256 KB at bus address POOL_BUS. */
#define POOL_BUS  0x40000000u
#define POOL_SIZE (256u * 1024u)
extern uint8_t *pool;
void   pool_init(void);
void  *bus_ptr(uint32_t bus);
unsigned pool_used_units(void);

/* The clock, in microseconds; each driver wait moves it on, and calls
 * the model's tick (set by each test) every so often. */
extern uint64_t now_us;
extern void (*model_tick)(unsigned us);

/* A fake device's endpoint behaviour. */
typedef struct {
  uint8_t  data[65536];
  unsigned length;                 /* what it has to give on IN, or took on OUT */
  unsigned taken;                  /* OUT bytes received */
  unsigned naks;                   /* NAKs to give before answering */
  bool     stall;
  unsigned toggle;                 /* the toggle it expects next */
  unsigned toggle_errors;
  unsigned in_tokens, out_tokens;
  unsigned in_after_short;         /* IN tokens seen after a short packet */
  bool     shorted;
} fake_ep_t;

typedef struct {
  unsigned address;
  unsigned max_packet;
  fake_ep_t ep[4];                 /* 0 control, 1 interrupt IN, 2 bulk OUT, 3 bulk IN */
  uint8_t  setup[8];               /* the last setup packet */
  unsigned setups, status_in, status_out;
  uint8_t  descriptor[256];
  unsigned descriptor_length;
  unsigned control_out_length;
  unsigned seen_address;           /* the address the last token was sent to */
  unsigned control_phase;          /* 0 setup next, 1 data, 2 status */
  bool     control_in;
} fake_dev_t;

extern fake_dev_t dev0;
void fake_reset(fake_dev_t *d);

/* A transaction to the fake device.  pid 0 OUT, 1 IN, 2 SETUP; answers
 * the bytes moved (IN: into buf), or -1 NAK, -2 STALL, -3 toggle wrong
 * (the packet ignored, as a device ignores a repeated one: reported as
 * moved for OUT so the host goes on, as USB has it). */
int fake_transaction(fake_dev_t *d, unsigned address, unsigned endpoint, unsigned pid,
                     unsigned toggle, uint8_t *buf, unsigned length, unsigned max_packet);

/* usbd things the drivers call, recorded. */
extern usbd_xfer_t *completed[64];
extern unsigned completed_count;
/* Called as each is handed over, after it is recorded: a driver's
 * callback, for a test that needs one. */
extern void (*model_on_complete)(usbd_xfer_t *x);

/* A device, pipe and transfer made by hand, as usbdi makes them. */
usbd_device_t *make_device(usb_hc_t *hc, unsigned address, unsigned speed);
usbd_pipe_t   *make_pipe(usbd_device_t *d, unsigned endpoint, unsigned type, unsigned mps);
usbd_xfer_t   *make_xfer(usbd_pipe_t *p, unsigned length, unsigned flags);
void           set_request(usbd_xfer_t *x, uint8_t type, uint8_t request, uint16_t value,
                           uint16_t index, uint16_t length);

#endif
