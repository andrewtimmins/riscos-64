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

/* The host test of c.ehci: the driver run against a model of an EHCI
 * controller that walks the driver's own queue heads and qTDs in the
 * pool as the specification says a controller does (4.8 to 4.12), and
 * talks to a fake device.  Nobody here has an RK3399 board, so this is
 * the most of the driver that can be run before the first serial log. */

#include <stdlib.h>

#include "ehci.h"
#include "hcmodel.h"

/* --- the controller model ---------------------------------------------------- */

static uint8_t  cap[0x20];
static uint32_t op[0x30];             /* the operational registers, by word */
static int      port_speed = -1;      /* the device on the port: USB_SPEED_*, or -1 */
static bool     port_po;              /* handed to the companion */
static bool     port_reset_seen;
static uint64_t frame_us;             /* time not yet counted into FRINDEX */
static unsigned babble_next;          /* the next IN gets babble */

uint32_t ehci_model_read(unsigned at)
{
  return op[at / 4];
}

void ehci_model_write(unsigned at, uint32_t v)
{
  if (at == EHCI_USBSTS) {
    op[at / 4] &= ~(v & EHCI_STS_ACK);  /* write 1 to clear */
    return;
  }
  if (at == EHCI_USBCMD) {
    if ((v & EHCI_CMD_HCRESET) != 0) {
      memset(op, 0, sizeof op);
      op[EHCI_USBCMD / 4] = 0x00080000u;
      op[EHCI_USBSTS / 4] = EHCI_STS_HALTED;
      op[EHCI_PORTSC(0) / 4] = port_speed >= 0 ? EHCI_PS_CCS | EHCI_PS_CSC : 0;
      port_po = false;
      return;                           /* done at once */
    }
    op[at / 4] = v;
    if ((v & EHCI_CMD_RS) != 0)
      op[EHCI_USBSTS / 4] &= ~EHCI_STS_HALTED;
    else
      op[EHCI_USBSTS / 4] |= EHCI_STS_HALTED;
    return;
  }
  if (at == EHCI_PORTSC(0)) {
    uint32_t old = op[at / 4];
    uint32_t keep = old & ~(v & EHCI_PS_CLEAR);
    uint32_t now = (keep & (EHCI_PS_CLEAR | EHCI_PS_CCS | EHCI_PS_LS_MASK)) |
                   (v & (EHCI_PS_PE | EHCI_PS_PR | EHCI_PS_PP | EHCI_PS_PO));
    if ((v & EHCI_PS_PR) != 0)
      port_reset_seen = true;
    if ((old & EHCI_PS_PR) != 0 && (v & EHCI_PS_PR) == 0) {
      /* The reset over: enabled if the device chirped, high speed. */
      if (port_speed == (int)USB_SPEED_HIGH)
        now |= EHCI_PS_PE;
      else
        now &= ~EHCI_PS_PE;
    }
    if ((v & EHCI_PS_PO) != 0) {
      port_po = true;
      now &= ~(EHCI_PS_CCS | EHCI_PS_PE);
    }
    op[at / 4] = now;
    return;
  }
  op[at / 4] = v;
}

static void attach(int speed)
{
  port_speed = speed;
  op[EHCI_PORTSC(0) / 4] |= EHCI_PS_CCS | EHCI_PS_CSC;
  if (speed == (int)USB_SPEED_LOW)
    op[EHCI_PORTSC(0) / 4] = (op[EHCI_PORTSC(0) / 4] & ~EHCI_PS_LS_MASK) | EHCI_PS_LS_K;
  else
    op[EHCI_PORTSC(0) / 4] &= ~EHCI_PS_LS_MASK;
}

/* Where each qTD's data has got to, by its bus address. */
static struct { uint32_t bus; unsigned length; } fetched[64];

static unsigned *fetched_length(uint32_t bus)
{
  for (unsigned i = 0; i < 64; i++)
    if (fetched[i].bus == bus)
      return &fetched[i].length;
  for (unsigned i = 0; i < 64; i++)
    if (fetched[i].bus == 0) {
      fetched[i].bus = bus;
      return &fetched[i].length;
    }
  return &fetched[0].length;
}

static void raise_sts(uint32_t bits)
{
  op[EHCI_USBSTS / 4] |= bits;
}

/* One visit to a QH: fetch a qTD if idle, then up to max packets
 * (4.10). */
static void visit_qh(volatile uint32_t *qh, unsigned max)
{
  uint32_t info1 = qh[QH_INFO1];
  unsigned addr = info1 & 0x7F, endpt = (info1 >> 8) & 0xF, mps = (info1 >> 16) & 0x7FF;
  bool     dtc = (info1 & QH_DTC) != 0;

  while (max-- > 0) {
    uint32_t tok = qh[QH_OVERLAY + QTD_TOKEN];
    if ((tok & QTD_STS_HALTED) != 0)
      return;
    if ((tok & QTD_STS_ACTIVE) == 0) {
      uint32_t next = qh[QH_OVERLAY + QTD_NEXT];
      volatile uint32_t *td;
      if ((next & EHCI_LINK_T) != 0)
        return;
      td = bus_ptr(next & ~0x1Fu);
      if ((td[QTD_TOKEN] & QTD_STS_ACTIVE) == 0)
        return;                         /* the dead qTD, or one already done */
      for (unsigned i = 0; i < QTD_WORDS; i++) {
        if (i == QTD_TOKEN && !dtc)
          qh[QH_OVERLAY + i] = (td[i] & ~QTD_TOGGLE) | (qh[QH_OVERLAY + QTD_TOKEN] & QTD_TOGGLE);
        else
          qh[QH_OVERLAY + i] = td[i];
      }
      qh[QH_CURRENT] = next & ~0x1Fu;
      *fetched_length(next & ~0x1Fu) = QTD_BYTES_OF(td[QTD_TOKEN]);
      continue;
    }
    {
      uint32_t           cur = qh[QH_CURRENT];
      volatile uint32_t *td = bus_ptr(cur);
      unsigned           length = *fetched_length(cur), left = QTD_BYTES_OF(tok);
      unsigned           done = length - left, pid = (tok >> 8) & 3;
      unsigned           packet = left < mps ? left : mps;
      uint32_t           buf_bus = qh[QH_OVERLAY + QTD_BUF(0)] + done;
      static uint8_t     none[8];
      uint8_t           *buf = packet != 0 ? bus_ptr(buf_bus) : none;
      unsigned           toggle = (tok & QTD_TOGGLE) != 0;
      int                r;

      if (packet == 0 && left == 0 && length != 0)
        packet = 0;
      if (pid == 1 && babble_next) {
        babble_next = 0;
        tok = (tok & ~QTD_STS_ACTIVE) | QTD_STS_HALTED | QTD_STS_BABBLE;
        qh[QH_OVERLAY + QTD_TOKEN] = tok;
        td[QTD_TOKEN] = tok;
        raise_sts(EHCI_STS_USBERRINT);
        return;
      }
      r = fake_transaction(&dev0, addr, endpt, pid, toggle, buf, packet, mps);
      if (r == -1)
        return;                         /* NAK: next visit */
      if (r == -2) {
        tok = (tok & ~QTD_STS_ACTIVE) | QTD_STS_HALTED;
        qh[QH_OVERLAY + QTD_TOKEN] = tok;
        td[QTD_TOKEN] = tok;
        raise_sts(EHCI_STS_USBERRINT);
        return;
      }
      left -= (unsigned)r;
      tok = (tok & ~(0x7FFFu << 16)) | QTD_BYTES(left);
      tok ^= QTD_TOGGLE;
      {
        bool shorted = pid == 1 && (unsigned)r < packet;
        bool zero_done = packet == 0;
        if (left == 0 || shorted || zero_done) {
          uint32_t alt = qh[QH_OVERLAY + QTD_ALT], nxt = qh[QH_OVERLAY + QTD_NEXT];
          tok &= ~QTD_STS_ACTIVE;
          qh[QH_OVERLAY + QTD_TOKEN] = tok;
          td[QTD_TOKEN] = tok;          /* written back */
          if ((tok & QTD_IOC) != 0 || shorted)
            raise_sts(EHCI_STS_USBINT);
          qh[QH_OVERLAY + QTD_NEXT] = shorted && left != 0 && (alt & EHCI_LINK_T) == 0 ? alt : nxt;
        } else {
          qh[QH_OVERLAY + QTD_TOKEN] = tok;
        }
      }
    }
  }
}

static void run_async(void)
{
  uint32_t           start = op[EHCI_ASYNCLISTADDR / 4], at = start;
  unsigned           guard = 0;

  if ((op[EHCI_USBCMD / 4] & (EHCI_CMD_ASE | EHCI_CMD_RS)) != (EHCI_CMD_ASE | EHCI_CMD_RS))
    return;
  do {
    volatile uint32_t *qh = bus_ptr(at & ~0x1Fu);
    if ((qh[QH_INFO1] & QH_HEAD) == 0)
      visit_qh(qh, 16);
    at = qh[QH_LINK];
  } while ((at & ~0x1Fu) != (start & ~0x1Fu) && ++guard < 64 && (at & EHCI_LINK_T) == 0);
}

static void run_periodic(unsigned frame)
{
  volatile uint32_t *frames;
  uint32_t           at;
  unsigned           guard = 0;

  if ((op[EHCI_USBCMD / 4] & (EHCI_CMD_PSE | EHCI_CMD_RS)) != (EHCI_CMD_PSE | EHCI_CMD_RS))
    return;
  frames = bus_ptr(op[EHCI_PERIODICLISTBASE / 4]);
  at = frames[frame % EHCI_FRAMES];
  while ((at & EHCI_LINK_T) == 0 && ++guard < 64) {
    volatile uint32_t *qh = bus_ptr(at & ~0x1Fu);
    if ((qh[QH_INFO2] & 0xFFu) == 0)
      check(false, "a periodic QH with no start mask");
    visit_qh(qh, 1);
    at = qh[QH_LINK];
  }
}

static void ehci_tick(unsigned us)
{
  if ((op[EHCI_USBCMD / 4] & EHCI_CMD_IAAD) != 0) {
    op[EHCI_USBCMD / 4] &= ~EHCI_CMD_IAAD;
    raise_sts(EHCI_STS_IAA);
  }
  if ((op[EHCI_USBCMD / 4] & EHCI_CMD_RS) == 0)
    return;
  run_async();
  frame_us += us;
  while (frame_us >= 125) {
    uint32_t f = op[EHCI_FRINDEX / 4];
    frame_us -= 125;
    op[EHCI_FRINDEX / 4] = (f + 1) & 0x3FFFu;
    if (((f + 1) & 7u) == 0) {
      run_periodic(((f + 1) >> 3) & 0x3FFu);
      run_async();
    }
  }
}

/* --- the tests ---------------------------------------------------------------- */

static usb_hc_t *hc;

/* Runs the controller until the transfer finishes or 200 ms pass,
 * servicing as the module's interrupt and tick would. */
static void run_until(usbd_xfer_t *x)
{
  for (unsigned i = 0; i < 2000 && !x->done; i++) {
    usb_hc_delay_us(100);
    hc->ops->interrupt(hc);
  }
}

static void start_controller(void)
{
  char why[160];

  pool_init();
  memset(op, 0, sizeof op);
  memset(cap, 0, sizeof cap);
  cap[EHCI_CAPLENGTH] = 0x20;
  cap[EHCI_HCIVERSION] = 0x00;
  cap[EHCI_HCIVERSION + 1] = 0x01;
  *(uint32_t *)(cap + EHCI_HCSPARAMS) = 1u | EHCI_HCS_PPC | (1u << 12);
  op[EHCI_USBCMD / 4] = EHCI_CMD_RS;    /* firmware left it running */
  model_tick = ehci_tick;
  hc = ehci_start(cap, 0, 26, why, sizeof why);
  check(hc != NULL, "the controller starts");
  if (hc == NULL) {
    printf("  why: %s\n", why);
    exit(1);
  }
}

static void test_start(void)
{
  check((op[EHCI_USBCMD / 4] & (EHCI_CMD_RS | EHCI_CMD_ASE | EHCI_CMD_PSE)) ==
            (EHCI_CMD_RS | EHCI_CMD_ASE | EHCI_CMD_PSE), "running, both schedules on");
  check(op[EHCI_CONFIGFLAG / 4] == 1, "every port routed to the EHCI");
  check((op[EHCI_PERIODICLISTBASE / 4] & 0xFFFu) == 0, "the frame list is page aligned");
  check((op[EHCI_ASYNCLISTADDR / 4] & 0x1Fu) == 0, "the ring is 32-byte aligned");
  check((op[EHCI_PORTSC(0) / 4] & EHCI_PS_PP) != 0, "the port powered");
  check((op[EHCI_USBINTR / 4] & EHCI_STS_USBINT) != 0, "transfer interrupts on");
  {
    volatile uint32_t *head = bus_ptr(op[EHCI_ASYNCLISTADDR / 4]);
    check((head[QH_INFO1] & QH_HEAD) != 0, "the ring's head has its H bit");
    check((head[QH_LINK] & ~0x1Fu) == op[EHCI_ASYNCLISTADDR / 4], "the ring is the head alone");
  }
}

static void test_root(void)
{
  int r;

  check(hc->ops->root_ports(hc) == 1, "one root port");
  port_speed = -1;
  op[EHCI_PORTSC(0) / 4] = EHCI_PS_PP;
  check(hc->ops->root_reset(hc, 1) == USB_ROOT_EMPTY, "an empty port is empty");

  attach((int)USB_SPEED_LOW);
  check(hc->ops->root_changed(hc), "a connection is a change");
  check(!hc->ops->root_changed(hc), "and is cleared once read");
  port_reset_seen = false;
  r = hc->ops->root_reset(hc, 1);
  check(r == USB_ROOT_HANDED && port_po && !port_reset_seen,
        "a low-speed device goes to the companion without a reset");

  op[EHCI_PORTSC(0) / 4] = EHCI_PS_PP;
  port_po = false;
  attach((int)USB_SPEED_FULL);
  r = hc->ops->root_reset(hc, 1);
  check(r == USB_ROOT_HANDED && port_po && port_reset_seen,
        "a full-speed device is reset, not enabled, and goes to the companion");

  op[EHCI_PORTSC(0) / 4] = EHCI_PS_PP;
  port_po = false;
  attach((int)USB_SPEED_HIGH);
  r = hc->ops->root_reset(hc, 1);
  check(r == (int)USB_SPEED_HIGH && !port_po, "a high-speed device stays, high speed");
  check((op[EHCI_PORTSC(0) / 4] & EHCI_PS_PE) != 0, "and its port is enabled");

  /* That device swapped for another between two looks: still connected,
   * the connect change noted for the explore. */
  (void)hc->ops->root_changed(hc);
  (void)usb_hc_root_take_change(hc, 1);
  op[EHCI_PORTSC(0) / 4] |= EHCI_PS_CSC;
  check(hc->ops->root_changed(hc), "a disconnect and reconnect within one look is a change");
  check(hc->ops->root_connected(hc, 1), "though the port is connected now");
  check(usb_hc_root_take_change(hc, 1) && !usb_hc_root_take_change(hc, 1),
        "the connect change noted for the explore, once");
  check((op[EHCI_PORTSC(0) / 4] & EHCI_PS_CSC) == 0, "CSC cleared in the port");
}

static void test_control(void)
{
  usbd_device_t *d = make_device(hc, 0, USB_SPEED_HIGH);
  usbd_pipe_t   *p = make_pipe(d, 0, UE_CONTROL, 64);
  usbd_xfer_t   *x;
  unsigned       base_status_out;

  fake_reset(&dev0);
  x = make_xfer(p, 64, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  set_request(x, 0x80, 6, 0x0100, 0, 18);
  check(hc->ops->enqueue(hc, x) == USBD_IN_PROGRESS, "a control transfer is queued");
  run_until(x);
  check(x->done && x->status == USBD_NORMAL_COMPLETION, "GET_DESCRIPTOR finishes");
  check(x->actual == 18, "with 18 bytes");
  check(memcmp(x->buffer, dev0.descriptor, 18) == 0, "the bytes the device sent");
  check(dev0.setups == 1 && dev0.setup[1] == 6, "the setup went out once");
  check(dev0.status_out == 1, "the status stage is an OUT");
  check(dev0.ep[0].toggle_errors == 0, "setup DATA0, data DATA1, status DATA1");

  /* Asked for 64, given 18: short, then the status stage all the same. */
  base_status_out = dev0.status_out;
  x = make_xfer(p, 64, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  set_request(x, 0x80, 6, 0x0100, 0, 64);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 18,
        "a short control IN finishes with what came");
  check(dev0.status_out == base_status_out + 1, "and still has its status stage");

  /* No data: SET_ADDRESS's status is an IN. */
  x = make_xfer(p, 0, USBD_SYNCHRONOUS);
  set_request(x, 0x00, 5, 7, 0, 0);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && dev0.status_in == 1,
        "a request with no data has an IN status stage");

  /* The new address is used from the next transfer on. */
  dev0.address = 7;
  d->address = 7;
  x = make_xfer(p, 18, USBD_SYNCHRONOUS);
  set_request(x, 0x80, 6, 0x0100, 0, 18);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && dev0.seen_address == 7,
        "the QH follows the device's new address");

  /* A large configuration descriptor in pieces of max packet. */
  dev0.descriptor_length = 200;
  for (unsigned i = 0; i < 200; i++)
    dev0.descriptor[i] = (uint8_t)i;
  x = make_xfer(p, 200, USBD_SYNCHRONOUS);
  set_request(x, 0x80, 6, 0x0200, 0, 200);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 200 &&
        memcmp(x->buffer, dev0.descriptor, 200) == 0, "200 bytes in four packets");
  check(dev0.ep[0].toggle_errors == 0, "the data stage's toggles alternate");

  /* A control OUT with data. */
  x = make_xfer(p, 100, USBD_SYNCHRONOUS);
  set_request(x, 0x21, 9, 0x0200, 0, 100);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && dev0.control_out_length == 100,
        "a control OUT's data goes out");
  hc->ops->pipe_close(hc, p);
}

static void test_bulk(void)
{
  usbd_device_t *d = make_device(hc, 3, USB_SPEED_HIGH);
  usbd_pipe_t   *out = make_pipe(d, 0x02, UE_BULK, 512);
  usbd_pipe_t   *in = make_pipe(d, 0x83, UE_BULK, 512);
  usbd_xfer_t   *x;

  fake_reset(&dev0);
  dev0.address = 3;
  /* Three OUTs of an odd number of packets: the toggle carries over. */
  for (unsigned n = 0; n < 3; n++) {
    x = make_xfer(out, 512u * 3u + 100u, USBD_SYNCHRONOUS);
    memset(x->buffer, 0x40 + (int)n, x->length);
    (void)hc->ops->enqueue(hc, x);
    run_until(x);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == x->length, "a bulk OUT finishes");
  }
  check(dev0.ep[2].taken == 3u * (512u * 3u + 100u), "every byte arrived");
  check(dev0.ep[2].toggle_errors == 0, "the bulk toggle carried between transfers");

  /* 40 KB IN, more than one qTD holds. */
  dev0.ep[3].length = 40000;
  for (unsigned i = 0; i < 40000; i++)
    dev0.ep[3].data[i] = (uint8_t)(i * 7);
  x = make_xfer(in, 40000, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 40000, "40000 bytes in");
  check(memcmp(x->buffer, dev0.ep[3].data, 40000) == 0, "in order");

  /* Asked for 40000, 1000 come: it stops there, nothing more asked for. */
  dev0.ep[3].length = 1000;
  dev0.ep[3].taken = 0;
  dev0.ep[3].shorted = false;
  x = make_xfer(in, 40000, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 1000, "a short bulk IN stops short");
  for (unsigned i = 0; i < 50; i++)
    usb_hc_delay_us(1000);
  check(dev0.ep[3].in_after_short == 0, "and no IN is sent after the short packet");
  check(dev0.ep[3].toggle_errors == 0, "IN toggles right throughout");

  /* A stall, then the toggle reset as usbd_clear_endpoint_stall does. */
  dev0.ep[2].stall = true;
  x = make_xfer(out, 10, USBD_SYNCHRONOUS);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_STALLED, "a stall is USBD_STALLED");
  dev0.ep[2].stall = false;
  dev0.ep[2].toggle = 0;
  out->data_toggle = 0;
  x = make_xfer(out, 10, USBD_SYNCHRONOUS);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION, "the pipe works again after the stall");
  check(dev0.ep[2].toggle_errors == 0, "from DATA0");

  /* Babble is an I/O error. */
  dev0.ep[3].length = 512;
  dev0.ep[3].taken = 0;
  dev0.ep[3].shorted = false;
  babble_next = 1;
  x = make_xfer(in, 512, USBD_SYNCHRONOUS);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_IOERROR, "babble is USBD_IOERROR");

  /* Two transfers queued behind each other on one pipe both finish. */
  {
    usbd_xfer_t *a = make_xfer(out, 600, 0), *b = make_xfer(out, 700, 0);
    unsigned     before = dev0.ep[2].taken;
    completed_count = 0;
    (void)hc->ops->enqueue(hc, a);
    (void)hc->ops->enqueue(hc, b);
    run_until(b);
    check(a->done && b->done && completed_count == 2, "two queued transfers both complete");
    check(completed[0] == a && completed[1] == b, "in order, through the callback");
    check(dev0.ep[2].taken == before + 1300, "with all their bytes");
  }
  hc->ops->pipe_close(hc, out);
  hc->ops->pipe_close(hc, in);
}

static void test_interrupt_and_abort(void)
{
  usbd_device_t *d = make_device(hc, 4, USB_SPEED_HIGH);
  usbd_pipe_t   *p = make_pipe(d, 0x81, UE_INTERRUPT, 8);
  usbd_xfer_t   *x;
  unsigned       used;

  fake_reset(&dev0);
  dev0.address = 4;
  dev0.ep[1].naks = 5;
  dev0.ep[1].length = 8;
  memcpy(dev0.ep[1].data, "\x02\x00\x04\x00\x00\x00\x00\x00", 8);
  completed_count = 0;
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 8,
        "an interrupt IN comes back after the device's NAKs");
  check(completed_count == 1 && completed[0] == x, "through usbd_transfer_complete");
  check(dev0.ep[1].naks == 0, "asked once a frame until it answered");

  /* Aborted while the device NAKs: finished at once, the pipe busy until
   * the controller has let go, then usable again. */
  dev0.ep[1].taken = 0;
  dev0.ep[1].length = 0;               /* nothing to say: NAKs for ever */
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  completed_count = 0;
  (void)hc->ops->enqueue(hc, x);
  for (unsigned i = 0; i < 5; i++)
    usb_hc_delay_us(1000);
  hc->ops->abort(hc, x, USBD_CANCELLED);
  check(x->status == USBD_CANCELLED && completed_count == 1, "an abort finishes it at once");
  check(!hc->ops->idle(hc, p), "the pipe is not idle until the controller lets go");
  for (unsigned i = 0; i < 40 && !hc->ops->idle(hc, p); i++) {
    usb_hc_delay_us(250);
    hc->ops->poll(hc);
  }
  check(hc->ops->idle(hc, p), "then it is");
  dev0.ep[1].length = 8;
  dev0.ep[1].taken = 0;
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->done && x->status == USBD_NORMAL_COMPLETION, "and the pipe works after the abort");

  used = pool_used_units();
  hc->ops->pipe_close(hc, p);
  check(pool_used_units() < used, "closing a pipe frees its QH");
}

static void test_split(void)
{
  usbd_device_t *d = make_device(hc, 9, USB_SPEED_LOW);
  usbd_pipe_t   *p;
  volatile uint32_t *qh;

  d->tt_hub = 2;
  d->tt_port = 3;
  p = make_pipe(d, 0x81, UE_INTERRUPT, 8);
  qh = *(volatile uint32_t **)p->hc_priv;
  check((qh[QH_INFO1] & (3u << 12)) == QH_EPS_LOW, "a low-speed endpoint");
  check(((qh[QH_INFO2] >> 16) & 0x7F) == 2 && ((qh[QH_INFO2] >> 23) & 0x7F) == 3,
        "split through hub 2 port 3");
  check((qh[QH_INFO2] & 0xFFFFu) == (QH_SMASK(0x01) | QH_CMASK(0x1C)),
        "start split in microframe 0, complete splits in 2 to 4");
  hc->ops->pipe_close(hc, p);
  d->speed = USB_SPEED_FULL;
  p = make_pipe(d, 0, UE_CONTROL, 8);
  qh = *(volatile uint32_t **)p->hc_priv;
  check((qh[QH_INFO1] & QH_CONTROL) != 0 && (qh[QH_INFO1] & QH_DTC) != 0,
        "a full-speed control endpoint has its C bit and DTC");
  check((qh[QH_INFO1] >> 28) == 0, "and no NAK reload, being split");
  hc->ops->pipe_close(hc, p);
}

int main(void)
{
  unsigned baseline;

  start_controller();
  baseline = pool_used_units();
  test_start();
  test_root();
  test_control();
  test_bulk();
  test_interrupt_and_abort();
  test_split();
  (void)baseline;
  hc->ops->stop(hc);
  check(op[EHCI_CONFIGFLAG / 4] == 0, "stopping gives the ports back to the companion");
  printf("ehcitest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
