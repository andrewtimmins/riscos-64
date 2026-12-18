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

/* dwc2test: c.hcd (the Pi's Synopsys DWC) against a model of its host
 * channels, for the isochronous transfers of 04/12/2026, and a bulk
 * transfer beside them.
 *
 * The model: GINTSTS and HCINT are write-1-to-clear, HAINT is made from
 * each channel's HCINT and HCINTMSK, and a channel enabled (HCCHAR CHENA)
 * runs its transfer: a bulk one at once, a periodic one at the first
 * (micro)frame after whose parity is its ODDFRM, as the core does.
 * model_frame moves HFNUM on, raises SOF, runs what is due, and calls
 * the interrupt handler if anything unmasked is pending.  One fake
 * high-speed device, address 5: endpoint 1 isochronous IN (gives
 * iso_in_len bytes a transaction), endpoint 2 isochronous OUT (keeps what
 * it is sent), endpoint 3 bulk IN. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dwc2.h"
#include "hcd.h"
#include "kernel.h"
#include "usbdi.h"
#include "usbhc.h"

/* c.usb's count of finished transfers for the silent-interrupt check,
 * which c.hcd adds to (9cf107bb7). */
volatile unsigned long usb_dwc_done;

/* The routines under their DWC names (c.hcd renames them). */
void dwc2_pipe_init(usbd_pipe_t *pipe);
int  dwc2_enqueue(usbd_xfer_t *xfer);
void dwc2_abort(usbd_xfer_t *xfer, int status);
bool dwc2_idle(const usbd_pipe_t *pipe);
void dwc2_interrupt(void);

static unsigned failures, checks;

/* The test's own transfers and pipes are never freed: no leak report. */
const char *__asan_default_options(void);
const char *__asan_default_options(void)
{
  return "detect_leaks=0";
}

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

_kernel_oserror *fake_swix(int swi, unsigned mask, ...)
{
  (void)swi;
  (void)mask;
  return NULL;
}

/* --- the model ----------------------------------------------------------- */

#define CHANNELS 8u
#define DMA_BUS  0x20000000u
#define DMA_SIZE (256u * 1024u)

static uint32_t reg[0x1000 / 4];
static uint8_t *dma;
static bool     pending[CHANNELS];
static unsigned iso_in_len = 192, overrun_next, executed_iso, bulk_len = 100;
static uint32_t last_iso_hcchar, last_iso_hctsiz, programmed_frame[CHANNELS];
static uint8_t  out_sink[8192];
static unsigned out_taken;
static bool     parity_wrong;

static uint32_t *ch(unsigned n, unsigned at)
{
  return &reg[(DWC_CHANNEL(n) + at) / 4];
}

static uint8_t *bus_ptr(uint32_t bus)
{
  return dma + (bus - DMA_BUS);
}

static void execute(unsigned n)
{
  uint32_t hcchar = *ch(n, DWC_HCCHAR), hctsiz = *ch(n, DWC_HCTSIZ);
  unsigned ep = (hcchar >> 11) & 0xFu, type = (hcchar >> 18) & 3u, mps = hcchar & 0x7FFu;
  unsigned size = DWC_HCTSIZ_XFERSIZE(hctsiz), pkts = DWC_HCTSIZ_PKTCNT(hctsiz), moved = 0;
  bool     in = (hcchar & DWC_HCCHAR_EPDIR_IN) != 0;
  uint8_t *buf = bus_ptr(*ch(n, DWC_HCDMA));

  pending[n] = false;
  *ch(n, DWC_HCCHAR) = hcchar & ~DWC_HCCHAR_CHENA;
  if (type == DWC_EP_ISO) {
    executed_iso++;
    last_iso_hcchar = hcchar;
    last_iso_hctsiz = hctsiz;
    if (overrun_next != 0) {
      overrun_next--;
      *ch(n, DWC_HCINT) |= DWC_HCINT_FRMOVRUN | DWC_HCINT_CHHLTD;
      return;
    }
  }
  if (((hcchar >> 22) & 0x7Fu) != 5u) {
    *ch(n, DWC_HCINT) |= DWC_HCINT_XACTERR | DWC_HCINT_CHHLTD;
    return;
  }
  if (in) {
    unsigned give = ep == 1 ? iso_in_len : bulk_len;
    for (unsigned p = 0; p < pkts && moved < size; p++) {
      unsigned n1 = give - moved < mps ? give - moved : mps;
      if (moved + n1 > size)
        n1 = size - moved;
      for (unsigned i = 0; i < n1; i++)
        buf[moved + i] = (uint8_t)(moved + i + ep * 16u);
      moved += n1;
      if (n1 < mps)
        break;
    }
    *ch(n, DWC_HCTSIZ) = (hctsiz & ~0x7FFFFu) | (size - moved);
  } else {
    if (out_taken + size <= sizeof out_sink)
      memcpy(out_sink + out_taken, buf, size);
    out_taken += size;
  }
  *ch(n, DWC_HCINT) |= DWC_HCINT_XFERCOMPL | DWC_HCINT_CHHLTD;
}

static uint32_t haint(void)
{
  uint32_t h = 0;
  for (unsigned n = 0; n < CHANNELS; n++)
    if ((*ch(n, DWC_HCINT) & *ch(n, DWC_HCINTMSK)) != 0)
      h |= 1u << n;
  return h;
}

uint32_t dwc2_model_read(unsigned at)
{
  if (at == DWC_HAINT)
    return haint();
  if (at == DWC_GINTSTS)
    return reg[at / 4] | ((haint() & reg[DWC_HAINTMSK / 4]) != 0 ? DWC_GINTSTS_HCHINT : 0u);
  if (at == DWC_GSNPSID)
    return 0x4F54280Au;
  return at / 4 < sizeof reg / 4 ? reg[at / 4] : 0;
}

void dwc2_model_write(unsigned at, uint32_t v)
{
  if (at == DWC_GINTSTS) {
    reg[at / 4] &= ~v;
    return;
  }
  for (unsigned n = 0; n < CHANNELS; n++) {
    if (at == DWC_CHANNEL(n) + DWC_HCINT) {
      *ch(n, DWC_HCINT) &= ~v;
      return;
    }
    if (at == DWC_CHANNEL(n) + DWC_HCCHAR) {
      *ch(n, DWC_HCCHAR) = v;
      if ((v & DWC_HCCHAR_CHDIS) != 0) {
        pending[n] = false;
        *ch(n, DWC_HCCHAR) = v & ~(DWC_HCCHAR_CHENA | DWC_HCCHAR_CHDIS);
        *ch(n, DWC_HCINT) |= DWC_HCINT_CHHLTD;
      } else if ((v & DWC_HCCHAR_CHENA) != 0) {
        unsigned type = (v >> 18) & 3u;
        if (type == DWC_EP_ISO || type == DWC_EP_INTERRUPT) {
          pending[n] = true;
          programmed_frame[n] = reg[DWC_HFNUM / 4];
        } else {
          execute(n);
        }
      }
      return;
    }
  }
  if (at / 4 < sizeof reg / 4)
    reg[at / 4] = v;
}

static void interrupt_if_pending(void)
{
  if ((dwc2_model_read(DWC_GINTSTS) & reg[DWC_GINTMSK / 4]) != 0)
    dwc2_interrupt();
}

/* One (micro)frame on. */
static void model_frame(void)
{
  uint32_t f = (reg[DWC_HFNUM / 4] + 1u) & DWC_HFNUM_FRNUM;

  reg[DWC_HFNUM / 4] = f;
  reg[DWC_GINTSTS / 4] |= DWC_GINTSTS_SOF;
  for (unsigned n = 0; n < CHANNELS; n++)
    if (pending[n] && (((*ch(n, DWC_HCCHAR) & DWC_HCCHAR_ODDFRM) != 0) == ((f & 1u) != 0))) {
      if (f != ((programmed_frame[n] + 1u) & DWC_HFNUM_FRNUM))
        parity_wrong = true;              /* not the frame after it was programmed */
      execute(n);
    }
  interrupt_if_pending();
}

/* --- usbd ------------------------------------------------------------------- */

static unsigned completions;

void usbd_transfer_complete(usbd_xfer_t *x)
{
  (void)x;
  completions++;
}

static usbd_device_t dev;

static usbd_pipe_t *pipe(unsigned endpoint, unsigned type, unsigned mps, unsigned mult)
{
  usbd_pipe_t *p = calloc(1, sizeof *p);
  p->device = &dev;
  p->endpoint = endpoint;
  p->type = type;
  p->max_packet = mps;
  p->mult = mult;
  p->interval = 1;
  dwc2_pipe_init(p);
  return p;
}

static usbd_xfer_t *xfer(usbd_pipe_t *p, unsigned size)
{
  usbd_xfer_t *x = calloc(1, sizeof *x);
  uint64_t     bus;
  x->buffer = hcd_dma_alloc(size, &bus);
  x->buffer_dma = bus;
  x->size = size;
  x->pipe = p;
  return x;
}

static usbd_xfer_t *iso(usbd_pipe_t *p, usbd_isoc_frame_t *f, unsigned n, unsigned len)
{
  usbd_xfer_t *x = xfer(p, n * len + 1024);
  for (unsigned i = 0; i < n; i++) {
    f[i].length = (uint16_t)len;
    f[i].actual = 0;
    f[i].status = USBD_IN_PROGRESS;
  }
  x->frames = f;
  x->nframes = n;
  x->length = n * len;
  return x;
}

/* Frames until the next isochronous packet has gone. */
static void until_packet(void)
{
  unsigned before = executed_iso;
  for (unsigned i = 0; i < 8 && executed_iso == before; i++)
    model_frame();
}

static bool run(usbd_xfer_t *x, unsigned frames)
{
  for (unsigned i = 0; i < frames && x->status == USBD_IN_PROGRESS; i++)
    model_frame();
  return x->status != USBD_IN_PROGRESS;
}

int main(void)
{
  usbd_pipe_t       *pi, *po, *pb, *ph;
  usbd_xfer_t       *a, *b, *c;
  usbd_isoc_frame_t  fa[8], fb[8];
  bool               ok;

  dma = aligned_alloc(4096, DMA_SIZE);
  memset(dma, 0, DMA_SIZE);
  reg[DWC_HFNUM / 4] = 100;
  hcd_start((volatile uint8_t *)reg, CHANNELS, USB_SPEED_HIGH, dma, DMA_BUS, DMA_SIZE);
  check(reg[DWC_GINTMSK / 4] == DWC_GINTSTS_HCHINT, "started: only the channel interrupt");
  dev.address = 5;
  dev.speed = USB_SPEED_HIGH;

  /* Bulk first, as it always was. */
  pb = pipe(0x83, UE_BULK, 512, 0);
  a = xfer(pb, 512);
  a->length = 512;
  a->flags = USBD_SHORT_XFER_OK;
  check(dwc2_enqueue(a) == USBD_IN_PROGRESS, "a bulk IN queued");
  interrupt_if_pending();
  check(a->status == USBD_NORMAL_COMPLETION && a->actual == 100, "and done: 100 bytes");
  check(reg[DWC_GINTMSK / 4] == DWC_GINTSTS_HCHINT, "no SOF interrupt for it");

  /* Isochronous IN, high speed, bInterval 1: a packet every microframe. */
  pi = pipe(0x81, UE_ISOCHRONOUS, 192, 0);
  check(pi->interval_frames == 1, "bInterval 1 at high speed: every microframe");
  a = iso(pi, fa, 8, 192);
  b = iso(pi, fb, 8, 192);
  check(dwc2_enqueue(a) == USBD_IN_PROGRESS && dwc2_enqueue(b) == USBD_IN_PROGRESS,
        "two isochronous transfers of eight packets queued");
  check((reg[DWC_GINTMSK / 4] & DWC_GINTSTS_SOF) != 0, "the SOF interrupt let through");
  run(b, 40);
  check(a->status == USBD_NORMAL_COMPLETION && b->status == USBD_NORMAL_COMPLETION &&
            a->actual == 8u * 192u && b->actual == 8u * 192u,
        "both done, every packet whole");
  ok = true;
  for (unsigned i = 0; i < 8; i++)
    ok = ok && fa[i].actual == 192 && fa[i].status == USBD_NORMAL_COMPLETION &&
         fb[i].actual == 192 && ((uint8_t *)a->buffer)[i * 192u + 5u] == (uint8_t)(5u + 16u);
  check(ok, "each packet's length and data in its place");
  check(executed_iso == 16 && !parity_wrong,
        "sixteen packets, each in the microframe after it was programmed (ODDFRM)");
  check(((last_iso_hcchar >> 18) & 3u) == DWC_EP_ISO && ((last_iso_hcchar >> 20) & 3u) == 1u &&
            ((last_iso_hctsiz >> 29) & 3u) == DWC_PID_DATA0 && DWC_HCTSIZ_PKTCNT(last_iso_hctsiz) == 1,
        "EPTYPE isochronous, MC 1, DATA0, one packet");
  check(completions == 3, "both handed over (and the bulk one before)");
  model_frame();
  model_frame();
  check((reg[DWC_GINTMSK / 4] & DWC_GINTSTS_SOF) == 0, "the SOF interrupt shut off when idle");

  /* Short packets, a frame overrun. */
  iso_in_len = 100;
  a = iso(pi, fa, 8, 192);
  dwc2_enqueue(a);
  until_packet();                         /* the first runs */
  overrun_next = 1;                       /* the second's frame is missed */
  run(a, 30);
  if (getenv("HCTEST_VERBOSE") != NULL)
    for (unsigned i = 0; i < 8; i++)
      printf("  packet %u: %u, status %d (transfer %d, %u)\n", i, fa[i].actual, fa[i].status, a->status, a->actual);
  check(a->status == USBD_NORMAL_COMPLETION && fa[0].actual == 100 && fa[1].actual == 0 &&
            fa[1].status == USBD_IOERROR && fa[2].actual == 100 &&
            fa[7].status == USBD_NORMAL_COMPLETION && a->actual == 700,
        "a short packet keeps its length; an overrun fails only its packet");

  /* A bulk transfer while it streams. */
  iso_in_len = 192;
  a = iso(pi, fa, 8, 192);
  b = iso(pi, fb, 8, 192);
  dwc2_enqueue(a);
  dwc2_enqueue(b);
  model_frame();
  c = xfer(pb, 512);
  c->length = 512;
  c->flags = USBD_SHORT_XFER_OK;
  dwc2_enqueue(c);
  interrupt_if_pending();
  check(c->status == USBD_NORMAL_COMPLETION && c->actual == 100,
        "a bulk transfer in the middle of a stream is done at once");
  /* Aborted half-way: the next goes on. */
  model_frame();
  model_frame();
  dwc2_abort(a, USBD_CANCELLED);
  run(b, 30);
  check(a->status == USBD_CANCELLED && b->status == USBD_NORMAL_COMPLETION &&
            b->actual == 8u * 192u,
        "an abort half-way: cancelled, and the next transfer whole");
  for (unsigned i = 0; i < 4; i++)
    model_frame();
  check(dwc2_idle(pi), "idle after");

  /* High bandwidth: 1024 bytes, Mult 2. */
  ph = pipe(0x81, UE_ISOCHRONOUS, 1024, 2);
  iso_in_len = 3072;
  a = iso(ph, fa, 2, 3072);
  dwc2_enqueue(a);
  until_packet();
  if (getenv("HCTEST_VERBOSE") != NULL)
    printf("  HCCHAR &%08X HCTSIZ &%08X\n", (unsigned)last_iso_hcchar, (unsigned)last_iso_hctsiz);
  check(((last_iso_hcchar >> 20) & 3u) == 3u && ((last_iso_hctsiz >> 29) & 3u) == DWC_PID_DATA2 &&
            DWC_HCTSIZ_PKTCNT(last_iso_hctsiz) == 3 && DWC_HCTSIZ_XFERSIZE(last_iso_hctsiz) == 3072,
        "high bandwidth IN: MC 3, DATA2, three packets, 3072 bytes");
  run(a, 10);
  check(a->status == USBD_NORMAL_COMPLETION && fa[0].actual == 3072 && fa[1].actual == 3072,
        "both microframes' 3072 bytes");

  /* Isochronous OUT, 44.1 kHz's packets of 196 and one of 200. */
  po = pipe(0x02, UE_ISOCHRONOUS, 200, 0);
  a = iso(po, fa, 8, 196);
  fa[3].length = 200;
  a->length = 7u * 196u + 200u;
  for (unsigned i = 0; i < a->length; i++)
    ((uint8_t *)a->buffer)[i] = (uint8_t)(i ^ 0x5A);
  out_taken = 0;
  dwc2_enqueue(a);
  run(a, 30);
  check(a->status == USBD_NORMAL_COMPLETION && out_taken == a->length &&
            memcmp(out_sink, a->buffer, a->length) == 0 && fa[3].actual == 200,
        "eight packets OUT, each its own length, end to end");
  check(((last_iso_hcchar & DWC_HCCHAR_EPDIR_IN) == 0) &&
            ((last_iso_hctsiz >> 29) & 3u) == DWC_PID_DATA0,
        "an OUT of one transaction is DATA0");

  /* A full-speed device behind a hub: no isochronous splits. */
  {
    usbd_device_t fs = dev;
    usbd_pipe_t  *pf;
    fs.speed = USB_SPEED_FULL;
    fs.tt_hub = 1;
    fs.tt_port = 2;
    pf = calloc(1, sizeof *pf);
    pf->device = &fs;
    pf->endpoint = 0x81;
    pf->type = UE_ISOCHRONOUS;
    pf->max_packet = 196;
    pf->interval = 1;
    dwc2_pipe_init(pf);
    a = iso(pf, fa, 1, 196);
    check(pf->do_split && dwc2_enqueue(a) == USBD_INVAL,
          "a full-speed device behind a transaction translator is refused");
  }
  /* A full-speed isochronous endpoint's interval is 2^(bInterval-1) frames. */
  {
    usbd_device_t fs = dev;
    usbd_pipe_t  *pf = calloc(1, sizeof *pf);
    fs.speed = USB_SPEED_FULL;
    pf->device = &fs;
    pf->endpoint = 0x81;
    pf->type = UE_ISOCHRONOUS;
    pf->interval = 4;
    dwc2_pipe_init(pf);
    check(pf->interval_frames == 8u * 8u, "full-speed bInterval 4: 8 frames, 64 microframes");
  }
  {
    hcd_stats_t s;
    hcd_stats(&s);
    check(s.iso_packets >= 40 && s.iso_failed == 1 && s.iso_overruns == 1,
          "the stats count isochronous packets and the overrun");
  }
  printf("dwc2test: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
