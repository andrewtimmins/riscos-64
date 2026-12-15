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

/* The host test of c.xhci: the driver against a model of an xHCI (a
 * DWC3's register map: capabilities at 0, operational at &20, runtime at
 * &600, doorbells at &800, a USB 2 port 1 and a USB 3 port 2, the DWC3
 * globals at &C100), which runs its command ring and transfer rings
 * against the fake device of test.hcmodel, gives its events on its event
 * ring, and keeps endpoints' toggles itself as a real one does.  Written
 * from the xHCI specification, as the driver is; the two agreeing proves
 * the driver follows the model's reading of it, so every structure the
 * model reads is checked field by field against the specification's
 * layout. */

#include <stdlib.h>

#include "hcd.h"
#include "hcmodel.h"
#include "xhci.h"

#define REGS_WORDS (0xC400u / 4u)
#define OPB   0x20u
#define RTB   0x600u
#define DBB   0x800u
#define SLOTS 8u

static uint32_t reg[REGS_WORDS];
static int      port_speed = -1;        /* XHCI_SPEED_ on port 1, -1 none */
static bool     usb3_connected;
static bool     usb3_warm_fails;        /* a warm reset leaves port 2's link in SS.Inactive */
static unsigned usb3_hot_resets, usb3_warm_resets;
static bool     usb3_cycle_fails;       /* the link sent to SS.Disabled and back stays stuck too */
static unsigned usb3_link_cycles;       /* link state writes of Rx.Detect (LWS) */

typedef struct {
  bool     used;
  uint32_t deq;                         /* bus of the next TRB */
  uint32_t cycle;
  unsigned type, mps, interval, burst, esit;
  unsigned toggle;
  bool     halted, stopped;
  unsigned trb_done;                    /* bytes of the current TRB already moved */
  bool     control_in;                  /* a control TD's data direction */
  bool     skipping;                    /* after a short packet: to the TD's end */
} mep_t;

typedef struct {
  bool     used;
  unsigned address;                     /* on the wire: 0 until addressed */
  uint32_t slot_ctx[4];
  mep_t    ep[32];
} mslot_t;

static mslot_t mslot[SLOTS + 1];
static uint32_t cmd_deq, cmd_cycle;
static uint32_t ev_base, ev_size, ev_enq, ev_cycle;
static unsigned events_given, cmd_count[40];
static unsigned erst_writes;

static uint32_t *mem32(uint32_t bus) { return (uint32_t *)bus_ptr(bus); }

static void caps(void)
{
  reg[0] = 0x20u | (0x0110u << 16);      /* CAPLENGTH, HCIVERSION 1.10 */
  reg[XHCI_HCSPARAMS1 / 4] = SLOTS | (1u << 8) | (2u << 24);
  reg[XHCI_HCSPARAMS2 / 4] = 2u << 27;   /* two scratchpad pages */
  reg[XHCI_HCCPARAMS1 / 4] = XHCI_HCC1_AC64 | ((0x100u / 4u) << 16);
  reg[XHCI_DBOFF / 4] = DBB;
  reg[XHCI_RTSOFF / 4] = RTB;
  /* Supported Protocol: USB 2 port 1, USB 3 port 2. */
  reg[0x100 / 4] = XHCI_XCAP_PROTOCOL | (4u << 8) | (2u << 24);
  reg[0x108 / 4] = 1u | (1u << 8);
  reg[0x110 / 4] = XHCI_XCAP_PROTOCOL | (0u << 8) | (3u << 24);
  reg[0x118 / 4] = 2u | (1u << 8);
  reg[DWC3_GSNPSID / 4] = 0x5533300Au;
}

static void ports_reset(void)
{
  reg[(OPB + XHCI_PORTSC(1)) / 4] = XHCI_PS_PP |
      (port_speed >= 0 ? XHCI_PS_CCS | XHCI_PS_CSC : 0u);
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP |
      (usb3_connected ? XHCI_PS_CCS | XHCI_PS_PED | XHCI_PS_CSC |
                        (XHCI_SPEED_SUPER << 10) : (uint32_t)USB_SS_LINK_RX_DETECT << 5);
}

static void event(uint32_t ptr, unsigned cc, unsigned residue, unsigned type, unsigned slot,
                  unsigned ep)
{
  uint32_t *t;

  if (ev_size == 0) {
    check(false, "an event with no event ring");
    return;
  }
  t = mem32(ev_base + 16u * ev_enq);
  t[0] = ptr;
  t[1] = 0;
  t[2] = (cc << 24) | (residue & 0xFFFFFFu);
  t[3] = (type << 10) | (ep << 16) | (slot << 24) | ev_cycle;
  events_given++;
  if (++ev_enq == ev_size) {
    ev_enq = 0;
    ev_cycle ^= 1u;
  }
  reg[(OPB + XHCI_USBSTS) / 4] |= XHCI_STS_EINT;
  reg[(RTB + XHCI_IMAN) / 4] |= XHCI_IMAN_IP;
}

static uint32_t *dcbaa_entry(unsigned slot)
{
  uint32_t dcbaap = reg[(OPB + XHCI_DCBAAP) / 4];
  return mem32(dcbaap + 8u * slot);
}

/* An endpoint context's fields into the model's endpoint. */
static void ep_from(mep_t *e, const uint32_t *w)
{
  e->used = true;
  e->interval = (w[0] >> 16) & 0xFFu;
  e->type = (w[1] >> 3) & 7u;
  e->mps = w[1] >> 16;
  e->burst = (w[1] >> 8) & 0xFFu;
  e->esit = w[4] >> 16;
  e->deq = w[2] & ~0xFu;
  e->cycle = w[2] & 1u;
  e->toggle = 0;
  e->halted = e->stopped = e->skipping = false;
  e->trb_done = 0;
  if (((w[1] >> 1) & 3u) != 3u && e->type != EPT_ISOCH_IN && e->type != EPT_ISOCH_OUT)
    check(false, "CErr is 3 for a non-isochronous endpoint");
}

static void out_slot(unsigned slot)
{
  uint32_t *out = mem32(dcbaa_entry(slot)[0]);
  memcpy(out, mslot[slot].slot_ctx, 16);
  out[3] = (out[3] & ~0xFFu) | mslot[slot].address;
}

static void command_one(uint32_t *t, uint32_t bus)
{
  unsigned type = TRB_TYPE_OF(t[3]), slot = TRB_SLOT_OF(t[3]), cc = CC_SUCCESS;
  uint32_t in = t[0];
  unsigned csz = 32;

  if (type < 40)
    cmd_count[type]++;
  switch (type) {
  case TRB_ENABLE_SLOT:
    slot = 0;
    for (unsigned s = 1; s <= SLOTS && slot == 0; s++)
      if (!mslot[s].used)
        slot = s;
    if (slot == 0)
      cc = 9;                           /* no slots */
    else {
      memset(&mslot[slot], 0, sizeof mslot[slot]);
      mslot[slot].used = true;
    }
    break;
  case TRB_ADDRESS_DEVICE: {
    uint32_t *icc = mem32(in), *sc = mem32(in + csz), *e0 = mem32(in + 2u * csz);
    if (!mslot[slot].used || icc[1] != 3u) {
      cc = CC_TRB;
      break;
    }
    memcpy(mslot[slot].slot_ctx, sc, 16);
    ep_from(&mslot[slot].ep[1], e0);
    if (mslot[slot].ep[1].type != EPT_CONTROL)
      check(false, "endpoint 0's context says control");
    if ((t[3] & TRB_BSR) == 0) {
      /* SET_ADDRESS, as the controller sends it. */
      uint8_t setup[8] = { 0, 5, (uint8_t)slot, 0, 0, 0, 0, 0 };
      fake_transaction(&dev0, 0, 0, 2, 0, setup, 8, 64);
      fake_transaction(&dev0, 0, 0, 1, 1, NULL, 0, 64);
      dev0.address = slot;
      mslot[slot].address = slot;
    }
    out_slot(slot);
    break;
  }
  case TRB_CONFIGURE_EP: {
    uint32_t *icc = mem32(in);
    if (!mslot[slot].used) {
      cc = CC_TRB;
      break;
    }
    if ((icc[1] & 1u) != 0)
      memcpy(mslot[slot].slot_ctx, mem32(in + csz), 16);
    for (unsigned d = 2; d < 32; d++) {
      if ((icc[0] & (1u << d)) != 0)
        mslot[slot].ep[d].used = false;
      if ((icc[1] & (1u << d)) != 0)
        ep_from(&mslot[slot].ep[d], mem32(in + (d + 1u) * csz));
    }
    out_slot(slot);
    break;
  }
  case TRB_EVALUATE_CONTEXT: {
    uint32_t *icc = mem32(in);
    if ((icc[1] & 2u) != 0)
      mslot[slot].ep[1].mps = mem32(in + 2u * csz)[1] >> 16;
    break;
  }
  case TRB_RESET_EP: {
    mep_t *e = &mslot[slot].ep[TRB_EP_OF(t[3])];
    if (!e->halted)
      cc = 19;                          /* context state error */
    e->halted = false;
    e->stopped = true;
    e->toggle = 0;
    break;
  }
  case TRB_STOP_EP:
    mslot[slot].ep[TRB_EP_OF(t[3])].stopped = true;
    break;
  case TRB_SET_TR_DEQUEUE: {
    mep_t *e = &mslot[slot].ep[TRB_EP_OF(t[3])];
    if (!e->stopped && !e->halted)
      cc = 19;
    e->deq = t[0] & ~0xFu;
    e->cycle = t[0] & 1u;
    e->trb_done = 0;
    e->skipping = false;
    e->stopped = false;
    break;
  }
  case TRB_DISABLE_SLOT:
    memset(&mslot[slot], 0, sizeof mslot[slot]);
    break;
  default:
    cc = CC_TRB;
    break;
  }
  event(bus, cc, 0, TRB_COMMAND_COMPLETION, slot, 0);
}

static void commands_run(void)
{
  for (unsigned n = 0; n < 200; n++) {
    uint32_t *t = mem32(cmd_deq);
    if ((t[3] & 1u) != cmd_cycle)
      return;
    if (TRB_TYPE_OF(t[3]) == TRB_LINK) {
      if ((t[3] & TRB_TC) != 0)
        cmd_cycle ^= 1u;
      cmd_deq = t[0];
      continue;
    }
    command_one(t, cmd_deq);
    cmd_deq += 16;
  }
}

/* One endpoint's ring run as far as the device lets it. */
/* Isochronous endpoints: one TD a service interval, up to iso_per_run of
 * them each time the model runs; the TRBs' own fields checked as they
 * are met.  A TD that iso_miss_next says is missed is skipped with a
 * Missed Service Error event that names no TRB; a ring found empty after
 * TDs were run gives Ring Underrun (OUT) or Overrun (IN), as 4.10.3.1. */
static unsigned iso_per_run = 8, iso_miss_next, iso_tds, iso_sia_missing, iso_two_trbs;
static unsigned iso_last_tbc, iso_last_tlbpc, iso_last_bei_clear;

static void iso_run(unsigned slot, unsigned dci, mep_t *e)
{
  unsigned epn = dci / 2u, done = 0;
  bool     in = (dci & 1u) != 0;

  while (done < iso_per_run) {
    uint32_t *t = mem32(e->deq), w3 = t[3];
    uint32_t  tb[2], *tt[2];
    unsigned  n = 0, mps = e->mps != 0 ? e->mps : 1u;
    bool      shorted = false;

    if ((w3 & 1u) != e->cycle) {
      if (done > 0)
        event(0, in ? CC_RING_OVERRUN : CC_RING_UNDERRUN, 0, TRB_TRANSFER_EVENT, slot, dci);
      return;
    }
    if (TRB_TYPE_OF(w3) == TRB_LINK) {
      if ((w3 & TRB_TC) != 0)
        e->cycle ^= 1u;
      e->deq = t[0];
      continue;
    }
    if (TRB_TYPE_OF(w3) != TRB_ISOCH) {
      check(false, "an isochronous TD starts with an Isoch TRB");
      e->stopped = true;
      return;
    }
    if ((w3 & TRB_SIA) == 0)
      iso_sia_missing++;
    iso_last_tbc = (w3 >> 7) & 3u;
    iso_last_tlbpc = (w3 >> 16) & 0xFu;
    /* The TD's TRBs: the Isoch TRB and, chained, a Normal one. */
    for (;;) {
      t = mem32(e->deq);
      w3 = t[3];
      if (TRB_TYPE_OF(w3) == TRB_LINK) {
        if ((w3 & TRB_TC) != 0)
          e->cycle ^= 1u;
        e->deq = t[0];
        continue;
      }
      if (n == 2 || (w3 & 1u) != e->cycle) {
        check(false, "an isochronous TD of at most two TRBs, all the controller's");
        e->stopped = true;
        return;
      }
      tb[n] = e->deq;
      tt[n++] = t;
      e->deq += 16;
      if ((w3 & TRB_CH) == 0)
        break;
    }
    if (n == 2)
      iso_two_trbs++;
    if ((tt[n - 1][3] & TRB_BEI) == 0)
      iso_last_bei_clear++;
    iso_tds++;
    done++;
    if (iso_miss_next != 0) {
      iso_miss_next--;
      event(0, CC_MISSED_SERVICE, 0, TRB_TRANSFER_EVENT, slot, dci);
      continue;
    }
    for (unsigned k = 0; k < n && !shorted; k++) {
      unsigned len = TRB_LEN(tt[k][2]), moved = 0;
      while (moved < len) {
        unsigned want = len - moved < mps ? len - moved : mps;
        uint8_t *buf = (uint8_t *)bus_ptr(tt[k][0] + moved);
        int      r;
        dev0.ep[epn].shorted = false;
        r = fake_transaction(&dev0, mslot[slot].address, epn, in ? 1u : 0u, dev0.ep[epn].toggle,
                             buf, want, mps);
        if (r < 0)
          r = 0;                        /* nothing to send: a zero-length packet */
        moved += (unsigned)r;
        if (in && (unsigned)r < want) {
          shorted = true;
          break;
        }
      }
      if (shorted) {
        if ((tt[k][3] & TRB_ISP) != 0)
          event(tb[k], CC_SHORT_PACKET, len - moved, TRB_TRANSFER_EVENT, slot, dci);
        else if ((tt[n - 1][3] & TRB_IOC) != 0)
          event(tb[n - 1], CC_SHORT_PACKET, TRB_LEN(tt[n - 1][2]), TRB_TRANSFER_EVENT, slot, dci);
      }
    }
    if (!shorted && (tt[n - 1][3] & TRB_IOC) != 0)
      event(tb[n - 1], CC_SUCCESS, 0, TRB_TRANSFER_EVENT, slot, dci);
  }
}

static void ep_run(unsigned slot, unsigned dci)
{
  mep_t    *e = &mslot[slot].ep[dci];
  unsigned  epn = dci / 2u;

  if (!e->used || e->halted || e->stopped)
    return;
  if (e->type == EPT_ISOCH_IN || e->type == EPT_ISOCH_OUT) {
    iso_run(slot, dci, e);
    return;
  }
  for (unsigned n = 0; n < 400; n++) {
    uint32_t *t = mem32(e->deq), w3 = t[3];
    unsigned  type = TRB_TYPE_OF(w3), len = TRB_LEN(t[2]);
    bool      in;

    if ((w3 & 1u) != e->cycle)
      return;
    if (type == TRB_LINK) {
      if ((w3 & TRB_TC) != 0)
        e->cycle ^= 1u;
      e->deq = t[0];
      continue;
    }
    if (e->skipping) {
      /* Past the rest of a short TD: a normal TD to its last TRB, a
       * control one to its status stage. */
      if (type == TRB_STATUS)
        e->skipping = false;
      else {
        bool last = (w3 & TRB_CH) == 0;
        e->deq += 16;
        if (last && type == TRB_NORMAL && dci != 1)
          e->skipping = false;
        continue;
      }
    }
    if (type == TRB_SETUP) {
      uint8_t setup[8];
      if ((w3 & TRB_IDT) == 0 || len != 8)
        check(false, "a setup TRB carries its 8 bytes immediately");
      memcpy(setup, &t[0], 8);
      fake_transaction(&dev0, mslot[slot].address, 0, 2, 0, setup, 8, e->mps);
      e->control_in = (setup[0] & 0x80u) != 0;
      e->toggle = 1;
      e->deq += 16;
      continue;
    }
    if (type == TRB_STATUS) {
      int r = fake_transaction(&dev0, mslot[slot].address, 0, (w3 & TRB_DIR_IN) != 0 ? 1u : 0u,
                               1, NULL, 0, e->mps);
      if (r == -1)
        return;
      if (r == -2) {
        e->halted = true;
        event(e->deq, CC_STALL, 0, TRB_TRANSFER_EVENT, slot, dci);
        return;
      }
      if ((w3 & TRB_IOC) != 0)
        event(e->deq, CC_SUCCESS, 0, TRB_TRANSFER_EVENT, slot, dci);
      e->deq += 16;
      continue;
    }
    if (type != TRB_DATA && type != TRB_NORMAL) {
      check(false, "a TRB type the model does not know on a transfer ring");
      return;
    }
    in = dci == 1 ? e->control_in : (dci & 1u) != 0;
    if (type == TRB_DATA && (((w3 & TRB_DIR_IN) != 0) != in))
      check(false, "a data stage TRB's DIR agrees with its setup");
    while (e->trb_done < len || len == 0) {
      unsigned  want = len - e->trb_done < e->mps ? len - e->trb_done : e->mps;
      uint8_t  *buf = (uint8_t *)bus_ptr(t[0] + e->trb_done);
      int       r = fake_transaction(&dev0, mslot[slot].address, epn, in ? 1u : 0u, e->toggle,
                                     buf, want, e->mps);
      if (r == -1)
        return;                         /* NAK: tried again at the next tick */
      if (r == -2) {
        e->halted = true;
        event(e->deq, CC_STALL, len - e->trb_done, TRB_TRANSFER_EVENT, slot, dci);
        return;
      }
      e->toggle ^= 1u;
      e->trb_done += (unsigned)r;
      if (len == 0)
        break;
      if (in && (unsigned)r < e->mps && e->trb_done < len) {
        /* Short. */
        if ((w3 & TRB_ISP) != 0 || (w3 & TRB_IOC) != 0)
          event(e->deq, CC_SHORT_PACKET, len - e->trb_done, TRB_TRANSFER_EVENT, slot, dci);
        e->trb_done = 0;
        e->skipping = (w3 & TRB_CH) != 0 || dci == 1;
        e->deq += 16;
        goto next;
      }
    }
    if ((w3 & TRB_IOC) != 0)
      event(e->deq, CC_SUCCESS, 0, TRB_TRANSFER_EVENT, slot, dci);
    e->trb_done = 0;
    e->deq += 16;
  next:
    ;
  }
}

static void all_run(void)
{
  if ((reg[(OPB + XHCI_USBCMD) / 4] & XHCI_CMD_RS) == 0)
    return;
  for (unsigned s = 1; s <= SLOTS; s++)
    if (mslot[s].used)
      for (unsigned d = 1; d < 32; d++)
        ep_run(s, d);
}

static void tick(unsigned us)
{
  (void)us;
  all_run();
}

uint32_t xhci_model_read(unsigned at)
{
  return at / 4u < REGS_WORDS ? reg[at / 4u] : 0u;
}

void xhci_model_write(unsigned at, uint32_t v)
{
  if (at / 4u >= REGS_WORDS)
    return;
  if (at == OPB + XHCI_USBCMD) {
    if ((v & XHCI_CMD_HCRST) != 0) {
      memset(&reg[OPB / 4], 0, 0x40);     /* the operational registers, not the capabilities beside them */
      reg[(OPB + XHCI_USBSTS) / 4] = XHCI_STS_HCH;
      reg[(OPB + XHCI_PAGESIZE) / 4] = 1;
      ports_reset();
      memset(mslot, 0, sizeof mslot);
      return;
    }
    reg[at / 4] = v;
    if ((v & XHCI_CMD_RS) != 0)
      reg[(OPB + XHCI_USBSTS) / 4] &= ~XHCI_STS_HCH;
    else
      reg[(OPB + XHCI_USBSTS) / 4] |= XHCI_STS_HCH;
    return;
  }
  if (at == OPB + XHCI_USBSTS) {
    reg[at / 4] &= ~(v & (XHCI_STS_HSE | XHCI_STS_EINT | XHCI_STS_PCD));
    return;
  }
  if (at == OPB + XHCI_PORTSC(1)) {
    uint32_t old = reg[at / 4];
    uint32_t keep = old & ~(XHCI_PS_CHANGES | XHCI_PS_PR);
    keep &= ~(v & XHCI_PS_CHANGES);
    keep |= old & XHCI_PS_CHANGES & ~v;
    if ((v & XHCI_PS_PED) != 0)
      keep &= ~XHCI_PS_PED;
    if ((v & XHCI_PS_PR) != 0 && (old & XHCI_PS_CCS) != 0) {
      keep |= XHCI_PS_PED | XHCI_PS_PRC;
      keep = (keep & ~(0xFu << 10)) | ((uint32_t)port_speed << 10);
    }
    if ((v & XHCI_PS_WPR) != 0)
      check(false, "a USB 2 port is never warm reset");
    reg[at / 4] = keep | (v & XHCI_PS_PP) | (old & XHCI_PS_PP);
    return;
  }
  if (at == OPB + XHCI_PORTSC(2)) {
    /* The USB 3 port (xHCI 4.19.1.2): PED is cleared by software only by
     * writing 1; a hot reset (PR) keeps a trained link in U0; a warm
     * reset (WPR) trains it again, setting WRC and PRC, unless the test
     * says it stays stuck; a write of PR to a port whose link is not U0
     * is not what the driver should do. */
    uint32_t old = reg[at / 4];
    uint32_t keep = old & ~(XHCI_PS_CHANGES | XHCI_PS_PR | XHCI_PS_WPR);
    keep |= old & XHCI_PS_CHANGES & ~v;
    if ((v & XHCI_PS_PED) != 0)
      keep &= ~XHCI_PS_PED;
    if ((v & XHCI_PS_PR) != 0) {
      usb3_hot_resets++;
      if (XHCI_PS_PLS(old) != USB_SS_LINK_U0 || (old & XHCI_PS_PED) == 0)
        check(false, "a hot reset only on a USB 3 link that is up");
      keep |= XHCI_PS_PRC;
    }
    if ((v & XHCI_PS_WPR) != 0) {
      usb3_warm_resets++;
      keep &= ~(XHCI_PS_CAS | (0xFu << 5) | (0xFu << 10) | XHCI_PS_CCS | XHCI_PS_PED);
      if (usb3_connected && !usb3_warm_fails)
        keep |= XHCI_PS_CCS | XHCI_PS_PED | ((uint32_t)USB_SS_LINK_U0 << 5) |
                (XHCI_SPEED_SUPER << 10) | XHCI_PS_CSC;
      else
        keep |= (uint32_t)(usb3_connected ? USB_SS_LINK_INACTIVE : USB_SS_LINK_RX_DETECT) << 5;
      keep |= XHCI_PS_PRC | XHCI_PS_WRC;
    }
    if ((v & XHCI_PS_LWS) != 0) {
      /* Software's link state (xHCI 4.19.1.2.4): SS.Disabled, then
       * Rx.Detect, which detects and trains the link afresh. */
      keep &= ~((0xFu << 5) | (0xFu << 10) | XHCI_PS_CCS | XHCI_PS_PED | XHCI_PS_CAS);
      if (XHCI_PS_PLS(v) == USB_SS_LINK_RX_DETECT) {
        usb3_link_cycles++;
        if (usb3_connected && !usb3_cycle_fails)
          keep |= XHCI_PS_CCS | XHCI_PS_PED | ((uint32_t)USB_SS_LINK_U0 << 5) |
                  (XHCI_SPEED_SUPER << 10) | XHCI_PS_CSC;
        else
          keep |= (uint32_t)(usb3_connected ? USB_SS_LINK_INACTIVE : USB_SS_LINK_RX_DETECT) << 5;
      } else {
        keep |= (uint32_t)XHCI_PS_PLS(v) << 5;
      }
    }
    reg[at / 4] = keep | (v & XHCI_PS_PP) | (old & XHCI_PS_PP);
    return;
  }
  if (at == OPB + XHCI_CRCR) {
    cmd_deq = v & ~0x3Fu;
    cmd_cycle = v & 1u;
    reg[at / 4] = v;
    return;
  }
  if (at == RTB + XHCI_ERSTBA + 4u) {
    uint32_t *seg = mem32(reg[(RTB + XHCI_ERSTBA) / 4]);
    ev_base = seg[0];
    ev_size = seg[2];
    ev_enq = 0;
    ev_cycle = 1;
    erst_writes++;
    reg[at / 4] = v;
    return;
  }
  if (at == RTB + XHCI_IMAN) {
    reg[at / 4] = (reg[at / 4] & ~(v & XHCI_IMAN_IP)) | (v & XHCI_IMAN_IE);
    return;
  }
  if (at >= DBB && at < DBB + 4u * (SLOTS + 1u)) {
    unsigned slot = (at - DBB) / 4u;
    if (slot == 0)
      commands_run();
    else if (v >= 1 && v < 32)
      ep_run(slot, v);
    return;
  }
  reg[at / 4] = v;
}

/* --- the test ------------------------------------------------------------ */

usb_hc_t *xhci_start(volatile uint8_t *regs, unsigned number, unsigned device, bool dwc3_as_left,
                     char *why, unsigned why_size);

static usbd_device_t *hub_dev, *hub_dev2;

unsigned uhub_ports(const usbd_device_t *dev)
{
  return dev != NULL && (dev == hub_dev || dev == hub_dev2) ? 4u : 0u;
}

static usb_hc_t *hc;

/* The re-entry test's driver: its lock, and what its callback saw. */
static usbd_pipe_t *reentry_pipe;
static usbd_xfer_t *reentry_first, *reentry_second, *reentry_queued;
static bool         reentry_held, reentry_inside;

static void reentry_callback(usbd_xfer_t *x)
{
  if (reentry_held) {
    reentry_inside = true;              /* the real driver spins here for ever */
    return;
  }
  if (x != reentry_first)
    return;
  reentry_held = true;
  reentry_queued = make_xfer(reentry_pipe, 8, USBD_SHORT_XFER_OK);
  hc->ops->enqueue(hc, reentry_queued);
  reentry_held = false;
}

static bool run_until(usbd_xfer_t *x, unsigned ticks)
{
  for (unsigned i = 0; i < ticks; i++) {
    hc->ops->interrupt(hc);
    if (x->done)
      return true;
    usb_hc_delay_us(1000);
  }
  hc->ops->interrupt(hc);
  return x->done;
}

/* A pipe on a SuperSpeed endpoint, its companion's burst and bytes per
 * interval given before the controller sees it, as usbdi gives them. */
static usbd_pipe_t *make_ss_pipe(usbd_device_t *d, unsigned endpoint, unsigned type, unsigned mps,
                                 unsigned burst, unsigned bytes_per_interval, unsigned interval)
{
  usbd_pipe_t *p = calloc(1, sizeof *p);
  p->device = d;
  p->endpoint = endpoint;
  p->type = type;
  p->max_packet = mps;
  p->interval = interval;
  p->max_burst = burst;
  p->bytes_per_interval = bytes_per_interval;
  d->hc->ops->pipe_init(d->hc, p);
  return p;
}

static usbd_xfer_t *control(usbd_pipe_t *p, uint8_t type, uint8_t req, uint16_t value,
                            uint16_t length)
{
  usbd_xfer_t *x = make_xfer(p, length, 0);
  set_request(x, type, req, value, 0, length);
  hc->ops->enqueue(hc, x);
  run_until(x, 50);
  return x;
}

int main(void)
{
  char           why[200];
  usbd_device_t *d;
  usbd_pipe_t   *p0, *pi, *po, *pb;
  usbd_xfer_t   *x;
  unsigned       slot, before_units;

  pool_init();
  fake_reset(&dev0);
  memset(reg, 0, sizeof reg);
  caps();
  port_speed = XHCI_SPEED_HIGH;
  ports_reset();
  reg[(OPB + XHCI_USBSTS) / 4] = XHCI_STS_HCH;
  reg[(OPB + XHCI_USBCMD) / 4] = 0;
  model_tick = tick;
  before_units = pool_used_units();

  hc = xhci_start(NULL, 4, 137, false, why, sizeof why);
  check(hc != NULL, why);
  if (hc == NULL)
    return 1;
  if (getenv("HCTEST_VERBOSE") != NULL)
    printf("  start: %s\n", why);
  check(strstr(why, "DWC3") != NULL, "a DWC3 is recognised by GSNPSID");
  check((reg[DWC3_GCTL / 4] & DWC3_GCTL_PRTCAPDIR_MASK) == DWC3_GCTL_PRTCAP_HOST,
        "the DWC3 is put in host mode");
  check((reg[DWC3_GUSB2PHYCFG / 4] & (DWC3_GUSB2_SUSPHY | DWC3_GUSB2_ENBLSLPM)) == 0 &&
            (reg[DWC3_GUSB2PHYCFG / 4] & DWC3_GUSB2_PHYIF) != 0,
        "the USB 2 PHY is 16 bits wide and never suspended by the core");
  check((reg[DWC3_GUSB3PIPECTL / 4] & DWC3_GUSB3_SUSPHY) == 0, "nor the USB 3 PHY");
  check((reg[(OPB + XHCI_USBCMD) / 4] & (XHCI_CMD_RS | XHCI_CMD_INTE)) ==
            (XHCI_CMD_RS | XHCI_CMD_INTE),
        "it runs, its interrupt on");
  check(reg[(OPB + XHCI_CONFIG) / 4] == SLOTS, "every slot it has is enabled (up to 16)");
  check(erst_writes == 1 && ev_size == 1024, "one event ring segment of 1024 TRBs");
  check((reg[(RTB + XHCI_IMAN) / 4] & XHCI_IMAN_IE) != 0, "interrupter 0 is on");
  {
    uint32_t *dcbaa = mem32(reg[(OPB + XHCI_DCBAAP) / 4]);
    uint32_t *sp = mem32(dcbaa[0]);
    check(dcbaa[0] != 0 && sp[0] != 0 && sp[2] != 0 && (sp[0] & 0xFFFu) == 0 &&
              (sp[2] & 0xFFFu) == 0,
          "the scratchpad array names two page-aligned pages");
  }
  check((reg[(OPB + XHCI_CRCR) / 4] & 1u) == 1u, "the command ring starts at cycle 1");
  check(strstr(why, "1 USB 3") != NULL, "port 2 is known to be USB 3");

  /* Root ports. */
  check(hc->ops->root_ports(hc) == 2, "two root ports");
  check(hc->ops->root_changed(hc), "port 1's connection is a change");
  check(!hc->ops->root_changed(hc), "and is cleared once seen");
  check(usb_hc_root_take_change(hc, 1) && !usb_hc_root_take_change(hc, 1) &&
            !usb_hc_root_take_change(hc, 2),
        "port 1's connect change noted for the explore, once; none on port 2");
  check(hc->ops->root_connected(hc, 1) && !hc->ops->root_connected(hc, 2),
        "a device on port 1, none on port 2");
  check(hc->ops->root_reset(hc, 1) == (int)USB_SPEED_HIGH, "port 1 resets at high speed");
  check((reg[(OPB + XHCI_PORTSC(1)) / 4] & XHCI_PS_PRC) == 0, "its reset change is cleared");

  /* A device: a slot, addressed with BSR, its descriptor read at address 0. */
  d = make_device(hc, 0, USB_SPEED_HIGH);
  d->port = 1;
  p0 = make_pipe(d, 0, UE_CONTROL, 64);
  check(p0->hc_priv != NULL, "the control pipe opens");
  slot = 1;
  check(mslot[slot].used && cmd_count[TRB_ENABLE_SLOT] == 1 &&
            cmd_count[TRB_ADDRESS_DEVICE] == 1 && mslot[slot].address == 0,
        "a slot enabled and addressed with BSR: the device still at address 0");
  check((mslot[slot].slot_ctx[0] & 0xFFFFFu) == 0 &&
            ((mslot[slot].slot_ctx[0] >> 20) & 0xFu) == XHCI_SPEED_HIGH &&
            SLOT_ENTRIES_OF(mslot[slot].slot_ctx[0]) == 1 &&
            ((mslot[slot].slot_ctx[1] >> 16) & 0xFFu) == 1,
        "its slot context: route 0, high speed, one context, root port 1");
  check(mslot[slot].ep[1].mps == 64, "endpoint 0's packets are 64 bytes");

  x = control(p0, 0x80, 6, 0x100, 8);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 8 &&
            ((uint8_t *)x->buffer)[0] == 18,
        "GET_DESCRIPTOR's first 8 bytes at address 0");
  check(dev0.ep[0].toggle_errors == 0, "the control stages' toggles are right");

  /* usbdi's packet size from the descriptor, then SET_ADDRESS. */
  p0->max_packet = 32;
  x = control(p0, 0x00, 5, 9, 0);
  check(x->done && x->status == USBD_NORMAL_COMPLETION, "SET_ADDRESS completes");
  check(cmd_count[TRB_ADDRESS_DEVICE] == 2 && mslot[slot].address == slot &&
            dev0.address == slot,
        "as Address Device without BSR: the controller gave the address");
  check(mslot[slot].ep[1].mps == 32, "with the packet size usbdi read");
  d->address = 9;

  x = control(p0, 0x80, 6, 0x100, 18);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 18 &&
            dev0.seen_address == slot,
        "the whole descriptor at its new address, 32 bytes a packet");
  x = control(p0, 0x80, 6, 0x100, 64);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 18,
        "a control IN that comes back short goes on to its status stage");
  p0->max_packet = 64;
  x = control(p0, 0x80, 6, 0x100, 18);
  check(cmd_count[TRB_EVALUATE_CONTEXT] == 1 && mslot[slot].ep[1].mps == 64 &&
            x->status == USBD_NORMAL_COMPLETION,
        "a packet size changed later is evaluated before the next transfer");
  x = control(p0, 0x00, 9, 1, 0);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && dev0.status_in != 0,
        "a control transfer with no data: IN status");

  /* An interrupt IN pipe: configured, its interval, NAKs waited out. */
  pi = make_pipe(d, 0x81, UE_INTERRUPT, 8);
  pi->interval = 4;
  check(pi->hc_priv != NULL && cmd_count[TRB_CONFIGURE_EP] == 1 && mslot[slot].ep[3].used &&
            mslot[slot].ep[3].type == EPT_INT_IN && mslot[slot].ep[3].mps == 8,
        "an interrupt IN endpoint is configured as DCI 3, type 7");
  check(SLOT_ENTRIES_OF(mslot[slot].slot_ctx[0]) == 3, "the slot's context entries reach it");
  dev0.ep[1].length = 8;
  dev0.ep[1].naks = 5;
  for (unsigned i = 0; i < 8; i++)
    dev0.ep[1].data[i] = (uint8_t)(0xA0 + i);
  x = make_xfer(pi, 8, USBD_SHORT_XFER_OK);
  hc->ops->enqueue(hc, x);
  check(!x->done, "an interrupt transfer the device NAKs waits");
  run_until(x, 20);
  check(x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 8 &&
            ((uint8_t *)x->buffer)[7] == 0xA7,
        "and finishes when the device answers");

  /* Seventy more: round the ring past its Link TRB, toggles kept. */
  {
    bool all = true;
    for (unsigned i = 0; i < 70 && all; i++) {
      dev0.ep[1].taken = 0;
      x = make_xfer(pi, 8, USBD_SHORT_XFER_OK);
      hc->ops->enqueue(hc, x);
      run_until(x, 5);
      all = x->done && x->status == USBD_NORMAL_COMPLETION && x->actual == 8;
    }
    check(all, "seventy interrupt transfers, round the 64-TRB ring");
    check(dev0.ep[1].toggle_errors == 0, "their toggles alternate");
  }

  /* Bulk OUT and IN, a short IN, a stall, an abort. */
  po = make_pipe(d, 0x02, UE_BULK, 512);
  pb = make_pipe(d, 0x83, UE_BULK, 512);

  /* A callback that queues another transfer with its driver's lock held
   * (c.keyboard leds_done, set_leds), while a second of the driver's
   * transfers is on the done list: the second is handed over after the
   * first's callback has returned, not inside it, where it spun for the
   * lock for ever (Pi 5, 14/12/2026, the legacy interrupt thread). */
  {
    dev0.ep[1].naks = 0;
    dev0.ep[1].taken = 0;
    reentry_pipe = pi;
    reentry_first = make_xfer(pi, 8, USBD_SHORT_XFER_OK);
    reentry_second = make_xfer(p0, 18, 0);
    set_request(reentry_second, 0x80, 6, 0x100, 0, 18);
    hc->ops->enqueue(hc, reentry_first);
    hc->ops->enqueue(hc, reentry_second);
    usb_hc_delay_us(2000);              /* both finish before the interrupt */
    model_on_complete = reentry_callback;
    hc->ops->interrupt(hc);
    model_on_complete = NULL;
    check(reentry_first->done && reentry_second->done && reentry_queued != NULL,
          "two transfers finished in one interrupt, the first's callback queueing a third");
    check(!reentry_inside, "the second is not handed over inside the first's callback");
    dev0.ep[1].taken = 0;
    run_until(reentry_queued, 10);
    check(reentry_queued->done, "and the third finishes as any does");
  }
  check(po->hc_priv != NULL && pb->hc_priv != NULL && mslot[slot].ep[4].type == EPT_BULK_OUT &&
            mslot[slot].ep[7].type == EPT_BULK_IN,
        "bulk OUT as DCI 4, bulk IN as DCI 7");
  x = make_xfer(po, 1500, 0);
  for (unsigned i = 0; i < 1500; i++)
    ((uint8_t *)x->buffer)[i] = (uint8_t)i;
  hc->ops->enqueue(hc, x);
  run_until(x, 10);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 1500 && dev0.ep[2].taken == 1500 &&
            dev0.ep[2].data[1499] == (uint8_t)1499,
        "1500 bytes OUT, in three packets");
  dev0.ep[3].length = 100;
  for (unsigned i = 0; i < 100; i++)
    dev0.ep[3].data[i] = (uint8_t)(i * 3);
  x = make_xfer(pb, 2048, USBD_SHORT_XFER_OK);
  hc->ops->enqueue(hc, x);
  run_until(x, 10);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 100 &&
            ((uint8_t *)x->buffer)[99] == (uint8_t)(99 * 3),
        "a bulk IN that comes back short ends there, with what came");

  dev0.ep[3].stall = true;
  dev0.ep[3].shorted = false;
  dev0.ep[3].taken = 0;
  x = make_xfer(pb, 64, 0);
  hc->ops->enqueue(hc, x);
  run_until(x, 10);
  check(x->done && x->status == USBD_STALLED, "a stall is said");
  check(cmd_count[TRB_RESET_EP] == 1 && cmd_count[TRB_SET_TR_DEQUEUE] == 1 &&
            !mslot[slot].ep[7].halted,
        "and the endpoint is reset, its dequeue moved on");
  dev0.ep[3].stall = false;
  dev0.ep[3].length = 64;
  dev0.ep[3].taken = 0;
  dev0.ep[3].toggle = 0;
  x = make_xfer(pb, 64, 0);
  hc->ops->enqueue(hc, x);
  run_until(x, 10);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 64,
        "the next transfer on it works");

  dev0.ep[1].taken = dev0.ep[1].length;  /* nothing more to say: it NAKs */
  x = make_xfer(pi, 8, USBD_SHORT_XFER_OK);
  hc->ops->enqueue(hc, x);
  run_until(x, 3);
  check(!x->done, "an interrupt transfer waiting on NAKs");
  hc->ops->abort(hc, x, USBD_CANCELLED);
  check(x->status == USBD_CANCELLED && cmd_count[TRB_STOP_EP] == 1 &&
            cmd_count[TRB_SET_TR_DEQUEUE] == 2,
        "is aborted: the endpoint stopped and its dequeue moved past it");
  check(hc->ops->idle(hc, pi), "the pipe is idle after");
  dev0.ep[1].taken = 0;
  x = make_xfer(pi, 8, USBD_SHORT_XFER_OK);
  hc->ops->enqueue(hc, x);
  run_until(x, 10);
  check(x->status == USBD_NORMAL_COMPLETION && x->actual == 8, "and its next transfer works");

  /* A buffer across 64 KB: two data TRBs. */
  {
    uint64_t base_bus;
    uint8_t *base = hcd_dma_alloc_aligned(0x20000u, 0x10000u, &base_bus);
    check(base != NULL, "128 KB for the boundary test");
    if (base != NULL) {
      usbd_xfer_t xx;
      memset(&xx, 0, sizeof xx);
      xx.pipe = po;
      xx.buffer_dma = base_bus + 0x10000u - 100u;
      xx.buffer = base + 0x10000u - 100u;
      xx.length = xx.size = 300;
      for (unsigned i = 0; i < 300; i++)
        ((uint8_t *)xx.buffer)[i] = (uint8_t)(i ^ 0x55);
      dev0.ep[2].taken = 0;
      hc->ops->enqueue(hc, &xx);
      run_until(&xx, 10);
      check(xx.status == USBD_NORMAL_COMPLETION && xx.actual == 300 &&
                dev0.ep[2].taken == 300 && dev0.ep[2].data[299] == (uint8_t)(299 ^ 0x55),
            "300 bytes OUT across a 64 KB line: two TRBs, all of it sent");
      hcd_dma_free(base, 0x20000u);
    }
  }

  /* A low-speed device behind a high-speed hub: its route and translator. */
  {
    usbd_device_t *h, *ls;
    usbd_pipe_t   *hp0, *hpi, *lp0;
    unsigned       hslot, lslot;
    h = make_device(hc, 0, USB_SPEED_HIGH);
    h->port = 1;
    hub_dev = h;
    hp0 = make_pipe(h, 0, UE_CONTROL, 64);
    hslot = 2;
    hpi = make_pipe(h, 0x81, UE_INTERRUPT, 1);
    check(hp0->hc_priv != NULL && hpi->hc_priv != NULL &&
              (mslot[hslot].slot_ctx[0] & SLOT_HUB) != 0 &&
              ((mslot[hslot].slot_ctx[1] >> 24) & 0xFFu) == 4,
          "a hub's slot says it is a hub with 4 ports once its interrupt pipe opens");
    ls = make_device(hc, 0, USB_SPEED_LOW);
    ls->parent = h;
    ls->port = 3;
    ls->depth = 1;
    lp0 = make_pipe(ls, 0, UE_CONTROL, 8);
    lslot = 3;
    check(lp0->hc_priv != NULL && (mslot[lslot].slot_ctx[0] & 0xFFFFFu) == 3 &&
              ((mslot[lslot].slot_ctx[0] >> 20) & 0xFu) == XHCI_SPEED_LOW &&
              ((mslot[lslot].slot_ctx[1] >> 16) & 0xFFu) == 1 &&
              (mslot[lslot].slot_ctx[2] & 0xFFu) == hslot &&
              ((mslot[lslot].slot_ctx[2] >> 8) & 0xFFu) == 3,
          "a low-speed device on the hub's port 3: route 3, root port 1, the hub's TT");
    hc->ops->pipe_close(hc, lp0);
    hc->ops->pipe_close(hc, hpi);
    hc->ops->pipe_close(hc, hp0);
    check(!mslot[lslot].used && !mslot[hslot].used, "their slots are disabled as they close");
  }

  /* Closing: endpoints dropped, the slot disabled, the memory back. */
  hc->ops->pipe_close(hc, pb);
  hc->ops->pipe_close(hc, po);
  hc->ops->pipe_close(hc, pi);
  check(!mslot[slot].ep[3].used && !mslot[slot].ep[4].used && !mslot[slot].ep[7].used,
        "each endpoint is dropped from the context as its pipe closes");

  /* Isochronous IN and OUT (Doc.Plans.AudioInput 5), on the same device. */
  {
    usbd_pipe_t       *qi, *qo;
    usbd_xfer_t       *q[4];
    usbd_isoc_frame_t  fr[4][8];
    char               line[400];
    bool               ok;

    qi = make_pipe(d, 0x83, UE_ISOCHRONOUS, 192);
    check(qi->hc_priv != NULL && mslot[slot].ep[7].type == EPT_ISOCH_IN &&
              mslot[slot].ep[7].mps == 192 && mslot[slot].ep[7].interval == 0 &&
              mslot[slot].ep[7].esit == 192 && mslot[slot].ep[7].burst == 0,
          "an isochronous IN endpoint: type 5, bInterval 1 at high speed is 125 us, "
          "its ESIT payload one packet");
    /* Three transfers of eight packets queued at once: all on the ring. */
    dev0.ep[3].length = 192u * 8u + 100u;   /* the ninth packet short, then nothing */
    dev0.ep[3].taken = 0;
    for (unsigned i = 0; i < sizeof dev0.ep[3].data; i++)
      dev0.ep[3].data[i] = (uint8_t)(i * 7u);
    iso_per_run = 0;                        /* nothing moves while they are queued */
    for (unsigned k = 0; k < 3; k++) {
      q[k] = make_xfer(qi, 8u * 192u, USBD_SHORT_XFER_OK);
      for (unsigned i = 0; i < 8; i++) {
        fr[k][i].length = 192;
        fr[k][i].status = USBD_IN_PROGRESS;
      }
      q[k]->frames = fr[k];
      q[k]->nframes = 8;
      check(hc->ops->enqueue(hc, q[k]) == USBD_IN_PROGRESS, "an isochronous transfer is queued");
    }
    check(q[0]->in_process && q[1]->in_process && q[2]->in_process,
          "all three are on the ring together, not one at a time");
    iso_per_run = 8;
    run_until(q[2], 10);
    check(q[0]->done && q[1]->done && q[2]->done && iso_sia_missing == 0 && iso_tds == 24,
          "24 TDs, one a packet, each with Start Isoch ASAP");
    check(iso_last_bei_clear == 3, "only each transfer's last packet interrupts (BEI)");
    ok = q[0]->status == USBD_NORMAL_COMPLETION && q[0]->actual == 8u * 192u;
    for (unsigned i = 0; i < 8; i++)
      ok = ok && fr[0][i].actual == 192 && fr[0][i].status == USBD_NORMAL_COMPLETION;
    check(ok, "the first transfer: eight full packets");
    check(memcmp(q[0]->buffer, dev0.ep[3].data, 8u * 192u) == 0, "and the data is right");
    check(fr[1][0].actual == 100 && fr[1][0].status == USBD_NORMAL_COMPLETION &&
              fr[1][1].actual == 0 && fr[1][1].status == USBD_NORMAL_COMPLETION &&
              q[1]->actual == 100 && q[1]->status == USBD_NORMAL_COMPLETION &&
              memcmp(q[1]->buffer, dev0.ep[3].data + 8u * 192u, 100) == 0,
          "a short packet and empty ones: their lengths each, the transfer goes on");
    check(q[2]->status == USBD_NORMAL_COMPLETION && q[2]->actual == 0,
          "packets with nothing in them still complete");
    check(!mslot[slot].ep[7].halted && hc->ops->idle(hc, qi), "the pipe is idle after");

    /* A missed service: that packet failed, the others fine. */
    dev0.ep[3].length = sizeof dev0.ep[3].data;
    dev0.ep[3].taken = 0;
    iso_miss_next = 0;
    q[0] = make_xfer(qi, 8u * 192u, USBD_SHORT_XFER_OK);
    for (unsigned i = 0; i < 8; i++)
      fr[0][i].length = 192;
    q[0]->frames = fr[0];
    q[0]->nframes = 8;
    iso_per_run = 0;
    hc->ops->enqueue(hc, q[0]);
    iso_per_run = 3;
    hc->ops->interrupt(hc);
    usb_hc_delay_us(1000);                  /* three TDs */
    iso_miss_next = 1;                      /* the fourth missed */
    iso_per_run = 8;
    run_until(q[0], 10);
    check(q[0]->done && q[0]->status == USBD_NORMAL_COMPLETION && fr[0][3].actual == 0 &&
              fr[0][3].status == USBD_IOERROR && fr[0][2].actual == 192 &&
              fr[0][4].actual == 192 && fr[0][7].status == USBD_NORMAL_COMPLETION,
          "a missed service fails that packet only, found by the next one's event");

    /* 160 more one after another: round the 1024-TRB ring, none lost. */
    ok = true;
    for (unsigned n = 0; n < 160 && ok; n++) {
      dev0.ep[3].taken = 0;
      q[0] = make_xfer(qi, 8u * 192u, USBD_SHORT_XFER_OK);
      for (unsigned i = 0; i < 8; i++)
        fr[0][i].length = 192;
      q[0]->frames = fr[0];
      q[0]->nframes = 8;
      hc->ops->enqueue(hc, q[0]);
      run_until(q[0], 5);
      ok = q[0]->done && q[0]->status == USBD_NORMAL_COMPLETION && q[0]->actual == 8u * 192u;
      if (ok && n + 1u < 160u) {          /* the pool holds fewer than 160 at once */
        hcd_dma_free(q[0]->request, 64u + 8u * 192u);
        free(q[0]);
      }
    }
    check(ok, "160 transfers of eight packets, round the ring and its Link TRB");

    /* A packet across 64 KB: an Isoch TRB chained to a Normal one. */
    {
      uint64_t base_bus;
      uint8_t *base = hcd_dma_alloc_aligned(0x20000u, 0x10000u, &base_bus);
      if (base != NULL) {
        usbd_xfer_t xx;
        memset(&xx, 0, sizeof xx);
        xx.pipe = qi;
        xx.buffer_dma = base_bus + 0x10000u - 400u;
        xx.buffer = base + 0x10000u - 400u;
        xx.length = xx.size = 600;
        fr[3][0].length = 300;              /* below the line */
        fr[3][1].length = 150;              /* 100 below, 50 above */
        fr[3][2].length = 150;
        xx.frames = fr[3];
        xx.nframes = 3;
        dev0.ep[3].taken = 0;
        dev0.ep[3].length = 300u + 150u + 120u;  /* the last comes back short */
        qi->max_packet = 300;
        iso_two_trbs = 0;
        hc->ops->enqueue(hc, &xx);
        run_until(&xx, 10);
        check(xx.status == USBD_NORMAL_COMPLETION && iso_two_trbs == 1 &&
                  fr[3][1].actual == 150 && fr[3][2].actual == 120 && xx.actual == 570 &&
                  memcmp(xx.buffer, dev0.ep[3].data, 570) == 0,
              "a packet across a 64 KB line: two TRBs, all of it, in place");
        qi->max_packet = 192;
        hcd_dma_free(base, 0x20000u);
      }
    }

    /* Abort one of two queued: the other goes back on and completes. */
    dev0.ep[3].length = sizeof dev0.ep[3].data;
    dev0.ep[3].taken = 0;
    iso_per_run = 0;
    for (unsigned k = 0; k < 2; k++) {
      q[k] = make_xfer(qi, 8u * 192u, USBD_SHORT_XFER_OK);
      for (unsigned i = 0; i < 8; i++)
        fr[k][i].length = 192;
      q[k]->frames = fr[k];
      q[k]->nframes = 8;
      hc->ops->enqueue(hc, q[k]);
    }
    {
      unsigned stops = cmd_count[TRB_STOP_EP], deqs = cmd_count[TRB_SET_TR_DEQUEUE];
      hc->ops->abort(hc, q[0], USBD_CANCELLED);
      check(q[0]->status == USBD_CANCELLED && cmd_count[TRB_STOP_EP] == stops + 1 &&
                cmd_count[TRB_SET_TR_DEQUEUE] == deqs + 1 && q[1]->in_process,
            "an isochronous abort: stopped, dequeue moved, the other written again");
    }
    iso_per_run = 8;
    run_until(q[1], 10);
    check(q[1]->status == USBD_NORMAL_COMPLETION && q[1]->actual == 8u * 192u,
          "and the other completes whole");

    /* High-bandwidth: 1024 bytes, two more transactions a microframe. */
    {
      usbd_pipe_t *qh = calloc(1, sizeof *qh);
      usbd_xfer_t *xh;
      qh->device = d;
      qh->endpoint = 0x81;
      qh->type = UE_ISOCHRONOUS;
      qh->max_packet = 1024;
      qh->mult = 2;
      qh->interval = 1;
      d->hc->ops->pipe_init(d->hc, qh);
      check(qh->hc_priv != NULL && mslot[slot].ep[3].burst == 2 && mslot[slot].ep[3].esit == 3072,
            "a high-bandwidth endpoint: Max Burst its Mult, ESIT payload 3072");
      dev0.ep[1].length = sizeof dev0.ep[1].data;
      dev0.ep[1].taken = 0;
      xh = make_xfer(qh, 4000, USBD_SHORT_XFER_OK);
      fr[2][0].length = 3000;
      fr[2][1].length = 1000;
      xh->frames = fr[2];
      xh->nframes = 2;
      iso_per_run = 1;
      hc->ops->enqueue(hc, xh);
      check(iso_last_tbc == 0 && iso_last_tlbpc == 2, "3000 bytes: one burst of three packets");
      run_until(xh, 10);
      check(iso_last_tbc == 0 && iso_last_tlbpc == 0 && xh->status == USBD_NORMAL_COMPLETION &&
                fr[2][0].actual == 3000 && fr[2][1].actual == 1000,
            "1000 bytes: one burst of one; both whole");
      iso_per_run = 8;
      hc->ops->pipe_close(hc, qh);
    }

    /* Isochronous OUT. */
    qo = make_pipe(d, 0x02, UE_ISOCHRONOUS, 200);
    check(qo->hc_priv != NULL && mslot[slot].ep[4].type == EPT_ISOCH_OUT,
          "an isochronous OUT endpoint: type 1");
    dev0.ep[2].taken = 0;
    q[0] = make_xfer(qo, 8u * 196u, 0);
    for (unsigned i = 0; i < 8; i++)
      fr[0][i].length = (uint16_t)(i == 3 ? 200 : 196);   /* 44.1 kHz's odd one out */
    q[0]->frames = fr[0];
    q[0]->nframes = 8;
    for (unsigned i = 0; i < 7u * 196u + 200u; i++)
      ((uint8_t *)q[0]->buffer)[i] = (uint8_t)(i ^ 0x3C);
    hc->ops->enqueue(hc, q[0]);
    run_until(q[0], 10);
    check(q[0]->status == USBD_NORMAL_COMPLETION && q[0]->actual == 7u * 196u + 200u &&
              dev0.ep[2].taken == 7u * 196u + 200u &&
              memcmp(dev0.ep[2].data, q[0]->buffer, 7u * 196u + 200u) == 0,
          "eight packets OUT, of the lengths asked for, end to end");

    /* Closed with one still on the ring: it comes back cancelled. */
    iso_per_run = 0;
    q[1] = make_xfer(qo, 196, 0);
    fr[1][0].length = 196;
    q[1]->frames = fr[1];
    q[1]->nframes = 1;
    hc->ops->enqueue(hc, q[1]);
    hc->ops->pipe_close(hc, qo);
    check(q[1]->status == USBD_CANCELLED && !mslot[slot].ep[4].used,
          "closing the pipe cancels what is on its ring and drops the endpoint");
    iso_per_run = 8;
    hc->ops->pipe_close(hc, qi);
    hc->ops->describe(hc, line, sizeof line);
    check(strstr(line, "isochronous") != NULL && strstr(line, "1 missed") != NULL,
          "*USBInfo's line counts isochronous packets and the missed one");
    if (getenv("HCTEST_VERBOSE") != NULL)
      printf("  %s\n", line);
  }

  hc->ops->pipe_close(hc, p0);
  check(!mslot[slot].used && cmd_count[TRB_DISABLE_SLOT] >= 1,
        "the slot is disabled when the control pipe closes");

  /* USB 3 root port: a trained link is hot reset (PR) and gives SuperSpeed. */
  usb3_connected = true;
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP | XHCI_PS_CCS | XHCI_PS_PED | XHCI_PS_CSC |
                                    (XHCI_SPEED_SUPER << 10);
  check(hc->ops->root_changed(hc), "a SuperSpeed device's arrival on port 2 is a change");
  check(hc->ops->root_connected(hc, 2), "and port 2 has a device on it");
  check(hc->ops->root_reset(hc, 2) == (int)USB_SPEED_SUPER && usb3_hot_resets == 1 &&
            usb3_warm_resets == 0,
        "a trained USB 3 link is given a hot reset and answers SuperSpeed");
  check((reg[(OPB + XHCI_PORTSC(2)) / 4] & XHCI_PS_CHANGES) == 0, "its changes are cleared");

  /* That device swapped for another between two looks: the port connected
   * at both, the connect change noted for the explore. */
  (void)usb_hc_root_take_change(hc, 2);
  reg[(OPB + XHCI_PORTSC(2)) / 4] |= XHCI_PS_CSC;
  check(hc->ops->root_changed(hc) && hc->ops->root_connected(hc, 2),
        "a disconnect and reconnect within one look is a change, the port connected now");
  check(usb_hc_root_take_change(hc, 2) && !usb_hc_root_take_change(hc, 2),
        "the connect change noted for the explore, once");

  /* A link stuck in SS.Inactive, no connection seen: warm reset (WPR). */
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP | ((uint32_t)USB_SS_LINK_INACTIVE << 5) |
                                    XHCI_PS_PLC;
  check(hc->ops->root_changed(hc), "a USB 3 link falling into SS.Inactive is looked at");
  check(hc->ops->root_connected(hc, 2), "and counted as something there to warm reset");
  check(hc->ops->root_reset(hc, 2) == (int)USB_SPEED_SUPER && usb3_warm_resets == 1 &&
            usb3_hot_resets == 1,
        "a stuck link is warm reset, never hot reset, and comes up SuperSpeed");
  check((reg[(OPB + XHCI_PORTSC(2)) / 4] & (XHCI_PS_WRC | XHCI_PS_PRC)) == 0,
        "the warm reset's changes are cleared");

  /* A link that a warm reset cannot bring up: tried three times, then
   * started from the beginning once (no port power switching here, so
   * its link is sent to SS.Disabled and back to Rx.Detect), tried three
   * times more, then left. */
  usb3_warm_fails = true;
  usb3_cycle_fails = true;
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP | ((uint32_t)USB_SS_LINK_COMPLIANCE << 5);
  check(hc->ops->root_reset(hc, 2) == USB_ROOT_FAILED, "a link stuck in Compliance fails");
  check(hc->ops->root_reset(hc, 2) == USB_ROOT_FAILED && usb3_link_cycles == 1,
        "and again, its link started afresh once after three warm resets");
  check(hc->ops->root_connected(hc, 2), "and it is tried again after that");
  check(hc->ops->root_reset(hc, 2) == USB_ROOT_FAILED, "and fails");
  check(!hc->ops->root_connected(hc, 2) && usb3_warm_resets == 7 && usb3_link_cycles == 1,
        "after three warm resets, a fresh start and three more, it is left alone until it is "
        "unplugged");
  usb3_warm_fails = false;
  usb3_cycle_fails = false;
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP | XHCI_PS_CCS | XHCI_PS_PED | XHCI_PS_CSC |
                                    (XHCI_SPEED_SUPER << 10);
  check(hc->ops->root_changed(hc) && hc->ops->root_connected(hc, 2),
        "plugged in again: a connection change starts it afresh");
  check(hc->ops->root_reset(hc, 2) == (int)USB_SPEED_SUPER, "and it comes up");

  /* A link warm resets cannot bring back but a fresh start can (a dock
   * whose supply dipped, 25/11/2026). */
  usb3_warm_fails = true;
  reg[(OPB + XHCI_PORTSC(2)) / 4] = XHCI_PS_PP | ((uint32_t)USB_SS_LINK_INACTIVE << 5) |
                                    XHCI_PS_PLC;
  check(hc->ops->root_changed(hc) && hc->ops->root_connected(hc, 2),
        "a link fallen into SS.Inactive again is looked at");
  (void)hc->ops->root_reset(hc, 2);
  check(hc->ops->root_reset(hc, 2) == (int)USB_SPEED_SUPER && usb3_link_cycles == 2,
        "after three warm resets its link is started afresh, and comes up SuperSpeed");
  usb3_warm_fails = false;

  /* A SuperSpeed device on port 2: slot context, 512-byte endpoint 0, no TT. */
  {
    usbd_device_t *s3;
    usbd_pipe_t   *sp0, *sbo, *sbi, *sin;
    unsigned       sslot;

    fake_reset(&dev0);
    s3 = make_device(hc, 0, USB_SPEED_SUPER);
    s3->port = 2;
    sp0 = make_pipe(s3, 0, UE_CONTROL, 512);
    sslot = 1;
    check(sp0->hc_priv != NULL && mslot[sslot].used && mslot[sslot].address == 0,
          "a SuperSpeed device's slot, addressed with BSR");
    check(((mslot[sslot].slot_ctx[0] >> 20) & 0xFu) == XHCI_SPEED_SUPER &&
              (mslot[sslot].slot_ctx[0] & 0xFFFFFu) == 0 &&
              ((mslot[sslot].slot_ctx[1] >> 16) & 0xFFu) == 2 && mslot[sslot].slot_ctx[2] == 0,
          "its slot context: SuperSpeed, route 0, root port 2, no transaction translator");
    check(mslot[sslot].ep[1].mps == 512, "endpoint 0's packets are 512 bytes");
    dev0.descriptor[7] = 9;             /* bMaxPacketSize0: 2^9 */
    x = control(sp0, 0x80, 6, 0x100, 8);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == 8 &&
              ((uint8_t *)x->buffer)[7] == 9,
          "GET_DESCRIPTOR's first 8 bytes at 512 a packet: bMaxPacketSize0 9");
    x = control(sp0, 0x00, 5, 7, 0);
    check(x->status == USBD_NORMAL_COMPLETION && mslot[sslot].address == sslot &&
              mslot[sslot].ep[1].mps == 512,
          "SET_ADDRESS as Address Device, endpoint 0 still 512");
    x = control(sp0, 0x80, 6, 0x100, 18);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == 18 &&
              dev0.ep[0].toggle_errors == 0,
          "the whole descriptor at its address");

    /* Bulk endpoints of 1024 bytes with a burst of 4 (bMaxBurst 3), an
     * interrupt endpoint with its bytes per interval. */
    sbo = make_ss_pipe(s3, 0x02, UE_BULK, 1024, 3, 0, 0);
    sbi = make_ss_pipe(s3, 0x83, UE_BULK, 1024, 3, 0, 0);
    sin = make_ss_pipe(s3, 0x81, UE_INTERRUPT, 16, 0, 2, 8);
    check(sbo->hc_priv != NULL && sbi->hc_priv != NULL && sin->hc_priv != NULL,
          "its bulk and interrupt pipes open");
    check(mslot[sslot].ep[4].type == EPT_BULK_OUT && mslot[sslot].ep[4].mps == 1024 &&
              mslot[sslot].ep[4].burst == 3 && mslot[sslot].ep[7].type == EPT_BULK_IN &&
              mslot[sslot].ep[7].burst == 3,
          "bulk endpoints of 1024 bytes, Max Burst Size 3 from the companion descriptor");
    check(mslot[sslot].ep[3].interval == 7, "a SuperSpeed interrupt's bInterval 8 is 2^7 x 125 us");
    check(mslot[sslot].ep[3].esit == 2 && mslot[sslot].ep[3].burst == 0,
          "its Max ESIT Payload is the companion's wBytesPerInterval");
    x = make_xfer(sbo, 5000, 0);
    for (unsigned i = 0; i < 5000; i++)
      ((uint8_t *)x->buffer)[i] = (uint8_t)(i * 7);
    hc->ops->enqueue(hc, x);
    run_until(x, 10);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == 5000 &&
              dev0.ep[2].taken == 5000 && dev0.ep[2].data[4999] == (uint8_t)(4999 * 7),
          "5000 bytes OUT at 1024 a packet");
    dev0.ep[3].length = 3000;
    for (unsigned i = 0; i < 3000; i++)
      dev0.ep[3].data[i] = (uint8_t)(i ^ 0x3C);
    x = make_xfer(sbi, 4096, USBD_SHORT_XFER_OK);
    hc->ops->enqueue(hc, x);
    run_until(x, 10);
    check(x->status == USBD_NORMAL_COMPLETION && x->actual == 3000 &&
              ((uint8_t *)x->buffer)[2999] == (uint8_t)(2999 ^ 0x3C),
          "a 4096-byte bulk IN that comes back short at 3000");
    hc->ops->pipe_close(hc, sin);
    hc->ops->pipe_close(hc, sbi);
    hc->ops->pipe_close(hc, sbo);
    hc->ops->pipe_close(hc, sp0);
    check(!mslot[sslot].used, "its slot is disabled as it goes");
  }

  /* A USB 3 hub's SuperSpeed side on port 2, a second below its port 1,
   * and SuperSpeed devices below each: hub slots, route strings, no TT. */
  {
    usbd_device_t *h1, *h2, *a, *b;
    usbd_pipe_t   *h1p0, *h1pi, *h2p0, *h2pi, *ap0, *bp0;
    unsigned       s1, s2, sa, sb;

    h1 = make_device(hc, 0, USB_SPEED_SUPER);
    h1->port = 2;
    hub_dev = h1;
    h1p0 = make_pipe(h1, 0, UE_CONTROL, 512);
    s1 = 1;
    h1pi = make_ss_pipe(h1, 0x81, UE_INTERRUPT, 2, 0, 2, 12);
    check(h1p0->hc_priv != NULL && h1pi->hc_priv != NULL &&
              (mslot[s1].slot_ctx[0] & SLOT_HUB) != 0 &&
              ((mslot[s1].slot_ctx[1] >> 24) & 0xFFu) == 4 &&
              ((mslot[s1].slot_ctx[0] >> 20) & 0xFu) == XHCI_SPEED_SUPER &&
              mslot[s1].slot_ctx[2] == 0,
          "a USB 3 hub's slot: SuperSpeed, a hub with 4 ports, no TT fields");
    a = make_device(hc, 0, USB_SPEED_SUPER);
    a->parent = h1;
    a->port = 3;
    a->depth = 1;
    ap0 = make_pipe(a, 0, UE_CONTROL, 512);
    sa = 2;
    check(ap0->hc_priv != NULL && (mslot[sa].slot_ctx[0] & 0xFFFFFu) == 3 &&
              ((mslot[sa].slot_ctx[0] >> 20) & 0xFu) == XHCI_SPEED_SUPER &&
              ((mslot[sa].slot_ctx[1] >> 16) & 0xFFu) == 2 && mslot[sa].slot_ctx[2] == 0,
          "a SuperSpeed device on the hub's port 3: route 3, root port 2, no TT");
    h2 = make_device(hc, 0, USB_SPEED_SUPER);
    h2->parent = h1;
    h2->port = 1;
    h2->depth = 1;
    hub_dev2 = h2;
    h2p0 = make_pipe(h2, 0, UE_CONTROL, 512);
    s2 = 3;
    h2pi = make_ss_pipe(h2, 0x81, UE_INTERRUPT, 2, 0, 2, 12);
    check(h2pi->hc_priv != NULL && (mslot[s2].slot_ctx[0] & SLOT_HUB) != 0 &&
              (mslot[s2].slot_ctx[0] & 0xFFFFFu) == 1,
          "a second USB 3 hub on the first's port 1: route 1, a hub");
    b = make_device(hc, 0, USB_SPEED_SUPER);
    b->parent = h2;
    b->port = 4;
    b->depth = 2;
    bp0 = make_pipe(b, 0, UE_CONTROL, 512);
    sb = 4;
    check(bp0->hc_priv != NULL && (mslot[sb].slot_ctx[0] & 0xFFFFFu) == 0x41 &&
              ((mslot[sb].slot_ctx[1] >> 16) & 0xFFu) == 2,
          "a device on the second hub's port 4: route &41 (the root's side in the low nibble)");
    hc->ops->pipe_close(hc, bp0);
    hc->ops->pipe_close(hc, h2pi);
    hc->ops->pipe_close(hc, h2p0);
    hc->ops->pipe_close(hc, ap0);
    hc->ops->pipe_close(hc, h1pi);
    hc->ops->pipe_close(hc, h1p0);
    check(!mslot[s1].used && !mslot[s2].used && !mslot[sa].used && !mslot[sb].used,
          "every slot disabled as its pipes close");
    hub_dev = hub_dev2 = NULL;
  }

  {
    char line[300];
    hc->ops->describe(hc, line, sizeof line);
    check(strstr(line, "xHCI") != NULL, "it describes itself");
    if (getenv("HCTEST_VERBOSE") != NULL)
      printf("  %s\n", line);
  }
  hc->ops->stop(hc);
  check((reg[(OPB + XHCI_USBCMD) / 4] & XHCI_CMD_RS) == 0, "it stops");
  (void)before_units;

  printf("xhcitest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
