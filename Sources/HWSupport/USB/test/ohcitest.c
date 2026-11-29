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

/* The host test of c.ohci: the driver against a model of an OHCI
 * controller that walks the driver's EDs and TDs as the specification's
 * chapter 6 says a controller does, frame by frame, talking to a fake
 * full-speed device such as the Pinebook Pro's keyboard. */

#include <stdlib.h>

#include "hcmodel.h"
#include "ohci.h"

static uint32_t reg[0x60];
static int      port_speed = -1;
static uint64_t frame_acc;
static bool     reset_done_flag;

uint32_t ohci_model_read(unsigned at)
{
  return reg[at / 4];
}

void ohci_model_write(unsigned at, uint32_t v)
{
  switch (at) {
  case OHCI_INTERRUPT_STATUS:
    reg[at / 4] &= ~v;
    return;
  case OHCI_INTERRUPT_ENABLE:
    reg[OHCI_INTERRUPT_ENABLE / 4] |= v;
    return;
  case OHCI_INTERRUPT_DISABLE:
    reg[OHCI_INTERRUPT_ENABLE / 4] &= ~v;
    return;
  case OHCI_COMMAND_STATUS:
    if ((v & OHCI_CS_HCR) != 0) {
      uint32_t fmi = reg[OHCI_FM_INTERVAL / 4];
      memset(reg, 0, sizeof reg);
      reg[OHCI_REVISION / 4] = 0x10;
      reg[OHCI_CONTROL / 4] = OHCI_CTL_HCFS_SUSPEND;
      reg[OHCI_FM_INTERVAL / 4] = fmi;
      reg[OHCI_RH_DESCRIPTOR_A / 4] = 1u | OHCI_RHA_PSM | (10u << 24);
      reg[OHCI_RH_PORT_STATUS(0) / 4] = port_speed >= 0 ? OHCI_PS_CCS | OHCI_PS_CSC : 0;
      reset_done_flag = true;
      return;
    }
    reg[at / 4] |= v & (OHCI_CS_CLF | OHCI_CS_BLF);
    return;
  case OHCI_RH_PORT_STATUS(0): {
    uint32_t r = reg[at / 4];
    r &= ~(v & (OHCI_PS_CSC | OHCI_PS_PESC | OHCI_PS_PSSC | OHCI_PS_OCIC | OHCI_PS_PRSC));
    if ((v & OHCI_PS_PPS) != 0)
      r |= OHCI_PS_PPS;
    if ((v & OHCI_PS_PRS) != 0 && (r & OHCI_PS_CCS) != 0) {
      /* The reset done at once: enabled, the change bit set. */
      r |= OHCI_PS_PES | OHCI_PS_PRSC;
      if (port_speed == (int)USB_SPEED_LOW)
        r |= OHCI_PS_LSDA;
    }
    reg[at / 4] = r;
    return;
  }
  default:
    reg[at / 4] = v;
  }
}

static void raise_int(uint32_t bits)
{
  reg[OHCI_INTERRUPT_STATUS / 4] |= bits;
}

static void retire(volatile uint32_t *ed, volatile uint32_t *td, uint32_t td_bus, unsigned cc,
                   bool halt)
{
  volatile uint8_t *hcca = bus_ptr(reg[OHCI_HCCA / 4]);
  uint32_t          next = td[TD_NEXT] & ED_PTR_MASK;

  td[TD_INFO] = (td[TD_INFO] & 0x0FFFFFFFu) | ((uint32_t)cc << 28);
  td[TD_NEXT] = *(volatile uint32_t *)(hcca + HCCA_DONE_HEAD);
  *(volatile uint32_t *)(hcca + HCCA_DONE_HEAD) = td_bus;
  ed[ED_HEADP] = next | (ed[ED_HEADP] & ED_CARRY) | (halt ? ED_HALTED : 0);
  raise_int(OHCI_INT_WDH);
}

/* Up to max packets of one ED (6.4). */
static void visit_ed(volatile uint32_t *ed, unsigned max)
{
  while (max-- > 0) {
    uint32_t info = ed[ED_INFO], headp = ed[ED_HEADP];
    uint32_t td_bus = headp & ED_PTR_MASK;
    volatile uint32_t *td;
    unsigned mps = (info >> 16) & 0x7FF, pid, toggle, packet;
    uint32_t tinfo, cbp, be;
    uint8_t  *buf;
    static uint8_t none[8];
    int       r;

    if ((info & ED_SKIP) != 0 || (headp & ED_HALTED) != 0 || td_bus == (ed[ED_TAILP] & ED_PTR_MASK))
      return;
    td = bus_ptr(td_bus);
    tinfo = td[TD_INFO];
    cbp = td[TD_CBP];
    be = td[TD_BE];
    switch ((info >> 11) & 3) {
    case 1: pid = 0; break;
    case 2: pid = 1; break;
    default: {
      unsigned dp = (tinfo >> 19) & 3;
      pid = dp == 0 ? 2 : dp == 1 ? 0 : 1;
    }
    }
    toggle = (tinfo & (2u << 24)) != 0 ? (tinfo >> 24) & 1u : (headp & ED_CARRY) != 0;
    packet = cbp == 0 ? 0 : be - cbp + 1;
    if (packet > mps)
      packet = mps;
    buf = packet != 0 ? bus_ptr(cbp) : none;
    r = fake_transaction(&dev0, info & 0x7F, (info >> 7) & 0xF, pid, toggle, buf, packet, mps);
    if (r == -1)
      return;
    if (r == -2) {
      retire(ed, td, td_bus, CC_STALL, true);
      return;
    }
    if ((tinfo & (2u << 24)) != 0)
      td[TD_INFO] = tinfo ^ (1u << 24);
    else
      ed[ED_HEADP] ^= ED_CARRY;
    if (packet != 0)
      cbp += (unsigned)r;
    {
      bool shorted = pid == 1 && (unsigned)r < packet;
      bool all = packet == 0 || cbp > be;
      td[TD_CBP] = all ? 0 : cbp;
      if (all) {
        if ((td[TD_INFO] & (2u << 24)) != 0)
          ed[ED_HEADP] = (ed[ED_HEADP] & ~ED_CARRY) | (((td[TD_INFO] >> 24) & 1u) ? ED_CARRY : 0);
        retire(ed, td, td_bus, CC_NOERROR, false);
      } else if (shorted) {
        if ((td[TD_INFO] & TD_ROUNDING) != 0)
          retire(ed, td, td_bus, CC_NOERROR, false);
        else
          retire(ed, td, td_bus, CC_UNDERRUN, true);
      }
    }
  }
}

static void run_list(uint32_t first, unsigned max)
{
  unsigned guard = 0;
  for (uint32_t at = first; at != 0 && ++guard < 64;) {
    volatile uint32_t *ed = bus_ptr(at & ED_PTR_MASK);
    visit_ed(ed, max);
    at = ed[ED_NEXT] & ED_PTR_MASK;
  }
}

static void ohci_tick(unsigned us)
{
  if ((reg[OHCI_CONTROL / 4] & OHCI_CTL_HCFS_MASK) != OHCI_CTL_HCFS_OPER)
    return;
  frame_acc += us;
  while (frame_acc >= 1000) {
    volatile uint8_t *hcca = bus_ptr(reg[OHCI_HCCA / 4]);
    uint32_t          fn = (reg[OHCI_FM_NUMBER / 4] + 1) & 0xFFFFu;
    frame_acc -= 1000;
    reg[OHCI_FM_NUMBER / 4] = fn;
    *(volatile uint16_t *)(hcca + HCCA_FRAME_NUMBER) = (uint16_t)fn;
    if ((reg[OHCI_CONTROL / 4] & OHCI_CTL_PLE) != 0)
      run_list(((volatile uint32_t *)(hcca + HCCA_INTERRUPT_TABLE))[fn % 32], 1);
    if ((reg[OHCI_CONTROL / 4] & OHCI_CTL_CLE) != 0)
      run_list(reg[OHCI_CONTROL_HEAD_ED / 4], 16);
    if ((reg[OHCI_CONTROL / 4] & OHCI_CTL_BLE) != 0)
      run_list(reg[OHCI_BULK_HEAD_ED / 4], 64);
  }
}

/* --- the tests ---------------------------------------------------------------- */

static usb_hc_t *hc;

static void run_until(usbd_xfer_t *x)
{
  for (unsigned i = 0; i < 400 && !x->done; i++) {
    usb_hc_delay_us(500);
    hc->ops->interrupt(hc);
  }
}

static void test_start(void)
{
  char why[160];

  pool_init();
  memset(reg, 0, sizeof reg);
  reg[OHCI_REVISION / 4] = 0x10;
  reg[OHCI_FM_INTERVAL / 4] = 11999;
  reg[OHCI_CONTROL / 4] = OHCI_CTL_HCFS_OPER;   /* firmware left it running */
  port_speed = (int)USB_SPEED_FULL;
  model_tick = ohci_tick;
  hc = ohci_start((volatile uint8_t *)reg, 1, 28, why, sizeof why);
  check(hc != NULL, "the controller starts");
  if (hc == NULL) {
    printf("  why: %s\n", why);
    exit(1);
  }
  check(reset_done_flag, "it was reset");
  check((reg[OHCI_CONTROL / 4] & OHCI_CTL_HCFS_MASK) == OHCI_CTL_HCFS_OPER, "operational");
  check((reg[OHCI_CONTROL / 4] & (OHCI_CTL_PLE | OHCI_CTL_CLE | OHCI_CTL_BLE)) ==
            (OHCI_CTL_PLE | OHCI_CTL_CLE | OHCI_CTL_BLE), "every list enabled");
  check((reg[OHCI_FM_INTERVAL / 4] & 0x3FFF) == 11999 &&
            (reg[OHCI_FM_INTERVAL / 4] >> 16 & 0x7FFF) == (11999 - 210) * 6 / 7,
        "the frame interval kept, FSMPS from it");
  check((reg[OHCI_HCCA / 4] & 0xFF) == 0, "the HCCA is 256-byte aligned");
  check(reg[OHCI_PERIODIC_START / 4] == 11999 * 9 / 10, "periodic start at 90%");
  check((reg[OHCI_INTERRUPT_ENABLE / 4] & (OHCI_INT_MIE | OHCI_INT_WDH)) ==
            (OHCI_INT_MIE | OHCI_INT_WDH), "done-head interrupts on");
  check((reg[OHCI_RH_PORT_STATUS(0) / 4] & OHCI_PS_PPS) != 0, "the port powered");
}

static void test_root(void)
{
  check(hc->ops->root_ports(hc) == 1, "one root port");
  check(hc->ops->root_connected(hc, 1), "the handed-over device is seen");
  check(hc->ops->root_changed(hc), "as a change");
  check(!hc->ops->root_changed(hc), "cleared once read");
  check(hc->ops->root_reset(hc, 1) == (int)USB_SPEED_FULL, "reset, it is full speed");
  port_speed = (int)USB_SPEED_LOW;
  reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS;
  check(hc->ops->root_reset(hc, 1) == (int)USB_SPEED_LOW, "a low-speed device is low speed");
  port_speed = -1;
  reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_PPS;
  check(hc->ops->root_reset(hc, 1) == USB_ROOT_EMPTY, "an empty port is empty");
  port_speed = (int)USB_SPEED_FULL;

  /* The port disabled under a device (a port error): a change, and the
   * device to be found again; with nothing on the port, only cleared. */
  {
    static usbd_device_t on_port;
    hc->root[0] = &on_port;
    reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS | OHCI_PS_PESC;
    check(hc->ops->root_changed(hc), "a port disabled under its device is a change");
    check(hc->root_lost[0], "and its device is to be found again");
    check((reg[OHCI_RH_PORT_STATUS(0) / 4] & OHCI_PS_PESC) == 0, "the enable change cleared");
    hc->root_lost[0] = false;
    reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS | OHCI_PS_PES | OHCI_PS_PSSC;
    check(!hc->ops->root_changed(hc) && !hc->root_lost[0], "a suspend change alone is not");
    check((reg[OHCI_RH_PORT_STATUS(0) / 4] & OHCI_PS_PSSC) == 0, "but is cleared");
    hc->root[0] = NULL;
    reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS | OHCI_PS_PESC;
    check(!hc->ops->root_changed(hc) && !hc->root_lost[0], "nor with no device on the port");
    reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS | OHCI_PS_PES;
  }

  /* Unplugged and plugged in again between two looks (the keyboard into
   * its ISP loader, 29/11/2026): connected at both, but its connect
   * change noted for the explore, which then drops the old device. */
  {
    static usbd_device_t on_port;
    hc->root[0] = &on_port;
    (void)usb_hc_root_take_change(hc, 1);
    (void)hc->ops->root_changed(hc);
    (void)usb_hc_root_take_change(hc, 1);
    check(!usb_hc_root_take_change(hc, 1), "no connect change noted with none set");
    reg[OHCI_RH_PORT_STATUS(0) / 4] = OHCI_PS_CCS | OHCI_PS_PPS | OHCI_PS_PES | OHCI_PS_CSC;
    check(hc->ops->root_changed(hc), "a disconnect and reconnect within one look is a change");
    check(hc->ops->root_connected(hc, 1), "though the port is connected now");
    check(usb_hc_root_take_change(hc, 1), "and the connect change is noted for the explore");
    check(!usb_hc_root_take_change(hc, 1), "taken once");
    check((reg[OHCI_RH_PORT_STATUS(0) / 4] & OHCI_PS_CSC) == 0, "CSC cleared in the port");
    hc->root[0] = NULL;
  }
}

static void test_control(void)
{
  usbd_device_t *d = make_device(hc, 0, USB_SPEED_FULL);
  usbd_pipe_t   *p = make_pipe(d, 0, UE_CONTROL, 8);
  usbd_xfer_t   *x;

  fake_reset(&dev0);
  dev0.max_packet = 8;
  x = make_xfer(p, 18, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  set_request(x, 0x80, 6, 0x0100, 0, 18);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 18,
        "GET_DESCRIPTOR in three 8-byte packets");
  check(memcmp(x->buffer, dev0.descriptor, 18) == 0, "the device's bytes");
  check(dev0.status_out == 1 && dev0.ep[0].toggle_errors == 0, "toggles, then an OUT status");

  x = make_xfer(p, 64, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  set_request(x, 0x80, 6, 0x0100, 0, 64);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 18 && dev0.status_out == 2,
        "a short control IN rounds, and the status stage follows");

  x = make_xfer(p, 0, USBD_SYNCHRONOUS);
  set_request(x, 0x00, 5, 5, 0, 0);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && dev0.status_in == 1, "SET_ADDRESS, IN status");
  d->address = 5;
  dev0.address = 5;
  x = make_xfer(p, 18, USBD_SYNCHRONOUS);
  set_request(x, 0x80, 6, 0x0100, 0, 18);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && dev0.seen_address == 5,
        "the ED follows the new address");

  dev0.ep[0].stall = false;
  x = make_xfer(p, 18, USBD_SYNCHRONOUS);
  set_request(x, 0x80, 6, 0x0300, 0, 18);
  dev0.ep[0].naks = 0;
  (void)hc->ops->enqueue(hc, x);
  /* The device refuses the data stage. */
  for (unsigned i = 0; i < 3; i++)
    usb_hc_delay_us(100);
  dev0.ep[0].stall = true;
  run_until(x);
  check(x->status == USBD_STALLED || x->status == USBD_NORMAL_COMPLETION,
        "a refused request finishes");
  dev0.ep[0].stall = false;
  x = make_xfer(p, 18, USBD_SYNCHRONOUS);
  set_request(x, 0x80, 6, 0x0100, 0, 18);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 18,
        "and the next request on the halted ED works");
  hc->ops->pipe_close(hc, p);
}

static void test_bulk(void)
{
  usbd_device_t *d = make_device(hc, 6, USB_SPEED_FULL);
  usbd_pipe_t   *out = make_pipe(d, 0x02, UE_BULK, 64);
  usbd_pipe_t   *in = make_pipe(d, 0x83, UE_BULK, 64);
  usbd_xfer_t   *x;

  fake_reset(&dev0);
  dev0.address = 6;
  for (unsigned n = 0; n < 3; n++) {
    x = make_xfer(out, 64u * 3u + 10u, USBD_SYNCHRONOUS);
    (void)hc->ops->enqueue(hc, x);
    run_until(x);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == x->length, "a bulk OUT");
  }
  check(dev0.ep[2].taken == 3u * 202u && dev0.ep[2].toggle_errors == 0,
        "every byte, the toggle carried in the ED");

  dev0.ep[3].length = 10000;
  for (unsigned i = 0; i < 10000; i++)
    dev0.ep[3].data[i] = (uint8_t)(i * 3);
  x = make_xfer(in, 10000, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 10000 &&
        memcmp(x->buffer, dev0.ep[3].data, 10000) == 0, "10000 bytes in three TDs");

  dev0.ep[3].length = 100;
  dev0.ep[3].taken = 0;
  dev0.ep[3].shorted = false;
  x = make_xfer(in, 10000, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 100,
        "a short packet in the first TD ends the transfer (an underrun)");
  for (unsigned i = 0; i < 20; i++)
    usb_hc_delay_us(1000);
  check(dev0.ep[3].in_after_short == 0, "and nothing more is asked for");
  dev0.ep[3].length = 64;
  dev0.ep[3].taken = 0;
  dev0.ep[3].shorted = false;
  x = make_xfer(in, 64, USBD_SYNCHRONOUS | USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 64 &&
        dev0.ep[3].toggle_errors == 0, "the pipe goes on after it, its toggle right");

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
  check(x->status == USBD_NORMAL_COMPLETION && dev0.ep[2].toggle_errors == 0,
        "after the stall, from DATA0");
  hc->ops->pipe_close(hc, out);
  hc->ops->pipe_close(hc, in);
}

static void test_interrupt(void)
{
  usbd_device_t *d = make_device(hc, 7, USB_SPEED_FULL);
  usbd_pipe_t   *p = make_pipe(d, 0x81, UE_INTERRUPT, 8);
  usbd_xfer_t   *x;
  unsigned       used;

  fake_reset(&dev0);
  dev0.address = 7;
  dev0.ep[1].naks = 4;
  dev0.ep[1].length = 8;
  memcpy(dev0.ep[1].data, "\x00\x00\x0B\x00\x00\x00\x00\x00", 8);   /* the H key */
  completed_count = 0;
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 8 &&
        ((uint8_t *)x->buffer)[2] == 0x0B, "a keyboard report after four NAKs");
  check(completed_count == 1, "through the callback");

  /* Two reports in a row: the toggle alternates between them. */
  for (unsigned n = 0; n < 2; n++) {
    dev0.ep[1].taken = 0;
    x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
    (void)hc->ops->enqueue(hc, x);
    run_until(x);
    check(x->status == USBD_NORMAL_COMPLETION, "another report");
  }
  check(dev0.ep[1].toggle_errors == 0, "interrupt toggles alternate");

  /* Aborted while NAKed: idle again after two frames, then usable. */
  dev0.ep[1].taken = 8;                 /* nothing to say */
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  usb_hc_delay_us(3000);
  hc->ops->abort(hc, x, USBD_CANCELLED);
  check(x->status == USBD_CANCELLED, "aborted at once");
  check(!hc->ops->idle(hc, p), "the ED is skipped, not yet idle");
  for (unsigned i = 0; i < 10 && !hc->ops->idle(hc, p); i++) {
    usb_hc_delay_us(1000);
    hc->ops->poll(hc);
  }
  check(hc->ops->idle(hc, p), "idle two frames on");
  dev0.ep[1].taken = 0;
  x = make_xfer(p, 8, USBD_SHORT_XFER_OK);
  (void)hc->ops->enqueue(hc, x);
  run_until(x);
  check(x->status == USBD_NORMAL_COMPLETION, "and works after the abort");

  used = pool_used_units();
  hc->ops->pipe_close(hc, p);
  check(pool_used_units() < used, "closing frees its ED and TDs");
}

static void test_ring_wraps(void)
{
  usbd_device_t *d = make_device(hc, 8, USB_SPEED_FULL);
  usbd_pipe_t   *p = make_pipe(d, 0, UE_CONTROL, 8);
  unsigned       ok = 0;

  fake_reset(&dev0);
  dev0.address = 8;
  dev0.max_packet = 8;
  for (unsigned n = 0; n < 40; n++) {
    usbd_xfer_t *x = make_xfer(p, 18, USBD_SYNCHRONOUS);
    set_request(x, 0x80, 6, 0x0100, 0, 18);
    (void)hc->ops->enqueue(hc, x);
    run_until(x);
    ok += x->status == USBD_NORMAL_COMPLETION && x->actual == 18;
  }
  check(ok == 40, "forty requests round the TD ring");
  hc->ops->pipe_close(hc, p);
}

int main(void)
{
  test_start();
  test_root();
  test_control();
  test_bulk();
  test_interrupt();
  test_ring_wraps();
  hc->ops->stop(hc);
  check((reg[OHCI_CONTROL / 4] & OHCI_CTL_HCFS_MASK) == OHCI_CTL_HCFS_RESET, "stopped");
  printf("ohcitest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
