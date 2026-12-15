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

/* The pieces the EHCI and OHCI host tests share (hcmodel.h). */

#include <stdlib.h>

#include "hcmodel.h"
#include "hcd.h"

unsigned failures, checks;

void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- the pool, as c.hcd's allocator ---------------------------------------- */

uint8_t *pool;
static uint8_t used[POOL_SIZE / 64];

void pool_init(void)
{
  if (pool == NULL)
    pool = aligned_alloc(4096, POOL_SIZE);
  memset(pool, 0xA5, POOL_SIZE);
  memset(used, 0, sizeof used);
}

void *bus_ptr(uint32_t bus)
{
  if (bus < POOL_BUS || bus >= POOL_BUS + POOL_SIZE) {
    check(false, "a bus address outside the pool");
    return pool;
  }
  return pool + (bus - POOL_BUS);
}

unsigned pool_used_units(void)
{
  unsigned n = 0;
  for (unsigned i = 0; i < POOL_SIZE / 64; i++)
    n += used[i];
  return n;
}

void *hcd_dma_alloc_aligned(unsigned bytes, unsigned align, uint64_t *bus)
{
  unsigned units = (bytes + 63) / 64, step = align <= 64 ? 1 : align / 64, run = 0;
  if (units == 0)
    units = 1;
  for (unsigned i = 0; i < POOL_SIZE / 64; i++) {
    if (run == 0 && i % step != 0)
      continue;
    run = used[i] ? 0 : run + 1;
    if (run == units) {
      unsigned first = i + 1 - units;
      memset(&used[first], 1, units);
      memset(pool + first * 64, 0, units * 64);
      if (bus != NULL)
        *bus = POOL_BUS + first * 64;
      return pool + first * 64;
    }
  }
  return NULL;
}

void *hcd_dma_alloc(unsigned bytes, uint64_t *bus)
{
  return hcd_dma_alloc_aligned(bytes, 64, bus);
}

void hcd_dma_free(void *at, unsigned bytes)
{
  unsigned units = (bytes + 63) / 64, first;
  if (at == NULL)
    return;
  if (units == 0)
    units = 1;
  first = (unsigned)(((uint8_t *)at - pool) / 64);
  for (unsigned i = 0; i < units; i++) {
    if (!used[first + i])
      check(false, "memory freed that was not allocated");
    used[first + i] = 0;
  }
}

/* --- the clock and the rest of the module the drivers use -------------------- */

uint64_t now_us;
void (*model_tick)(unsigned us);

void usb_hc_delay_us(unsigned us)
{
  now_us += us;
  if (model_tick != NULL)
    model_tick(us);
}

void usb_wait(unsigned cs)
{
  usb_hc_delay_us(cs * 10000u);
}

uint64_t usb_hc_lock(volatile int *word)
{
  if (*word != 0)
    check(false, "the controller's lock taken twice");
  *word = 1;
  return 0;
}

void usb_hc_unlock(volatile int *word, uint64_t daif)
{
  (void)daif;
  *word = 0;
}

void usb_say(const char *line)
{
  if (getenv("HCTEST_VERBOSE") != NULL)
    printf("  say: %s\n", line);
}

usbd_xfer_t *completed[64];
unsigned completed_count;

void (*model_on_complete)(usbd_xfer_t *x);

void usbd_transfer_complete(usbd_xfer_t *x)
{
  if (completed_count < 64)
    completed[completed_count++] = x;
  x->done = true;
  if (model_on_complete != NULL)
    model_on_complete(x);
}

/* --- devices, pipes and transfers by hand ---------------------------------- */

usbd_device_t *make_device(usb_hc_t *hc, unsigned address, unsigned speed)
{
  usbd_device_t *d = calloc(1, sizeof *d);
  d->hc = hc;
  d->address = address;
  d->speed = speed;
  return d;
}

usbd_pipe_t *make_pipe(usbd_device_t *d, unsigned endpoint, unsigned type, unsigned mps)
{
  usbd_pipe_t *p = calloc(1, sizeof *p);
  p->device = d;
  p->endpoint = endpoint;
  p->type = type;
  p->max_packet = mps;
  p->interval = 1;
  d->hc->ops->pipe_init(d->hc, p);
  return p;
}

usbd_xfer_t *make_xfer(usbd_pipe_t *p, unsigned length, unsigned flags)
{
  usbd_xfer_t *x = calloc(1, sizeof *x);
  uint64_t     bus;
  uint8_t     *mem = hcd_dma_alloc(64 + (length ? length : 1), &bus);

  x->pipe = p;
  x->request = (usb_setup_t *)mem;
  x->request_dma = bus;
  x->buffer = mem + 64;
  x->buffer_dma = bus + 64;
  x->size = length;
  x->length = length;
  x->flags = flags;
  return x;
}

void set_request(usbd_xfer_t *x, uint8_t type, uint8_t request, uint16_t value, uint16_t index,
                 uint16_t length)
{
  x->request->type = type;
  x->request->request = request;
  x->request->value = value;
  x->request->index = index;
  x->request->length = length;
  x->length = length;
}

/* --- the fake device -------------------------------------------------------- */

fake_dev_t dev0;

void fake_reset(fake_dev_t *d)
{
  memset(d, 0, sizeof *d);
  d->max_packet = 64;
  for (unsigned i = 0; i < 18; i++)
    d->descriptor[i] = (uint8_t)(0x10 + i);
  d->descriptor[0] = 18;
  d->descriptor[1] = 1;
  d->descriptor_length = 18;
}

int fake_transaction(fake_dev_t *d, unsigned address, unsigned endpoint, unsigned pid,
                     unsigned toggle, uint8_t *buf, unsigned length, unsigned max_packet)
{
  fake_ep_t *ep;
  unsigned   n;

  d->seen_address = address;
  if (address != d->address || (endpoint & 0xF) > 3)
    return -1;                          /* nobody answers: as a NAK, so it waits */
  ep = &d->ep[endpoint & 0xF];
  if (pid == 2) {                       /* SETUP: always DATA0 */
    if (length != 8 || toggle != 0)
      ep->toggle_errors++;
    memcpy(d->setup, buf, 8);
    d->setups++;
    ep->stall = false;
    ep->toggle = 1;
    d->control_in = (buf[0] & 0x80) != 0;
    d->control_out_length = 0;
    ep->taken = 0;
    if (buf[1] == 6) {                  /* GET_DESCRIPTOR */
      unsigned want = (unsigned)buf[6] | ((unsigned)buf[7] << 8);
      memcpy(ep->data, d->descriptor, d->descriptor_length);
      ep->length = want < d->descriptor_length ? want : d->descriptor_length;
    } else {
      ep->length = 0;
    }
    d->control_phase = ((unsigned)buf[6] | ((unsigned)buf[7] << 8)) != 0 ? 1 : 2;
    return 8;
  }
  if (ep->stall)
    return -2;
  if (ep->naks != 0) {
    ep->naks--;
    return -1;
  }
  if ((endpoint & 0xF) == 0) {
    /* The control endpoint's data and status stages; the status stage is
     * always DATA1. */
    bool status = !(d->control_phase == 1 && (pid == 1) == d->control_in);
    if (toggle != (status ? 1u : ep->toggle))
      ep->toggle_errors++;
    if (pid == 1) {
      ep->in_tokens++;
      if (d->control_in && d->control_phase == 1) {
        n = ep->length - ep->taken;
        if (n > max_packet)
          n = max_packet;
        if (n > length)
          n = length;
        memcpy(buf, ep->data + ep->taken, n);
        ep->taken += n;
        ep->toggle ^= 1;
        return (int)n;
      }
      d->status_in++;                   /* an IN with no data: the status of an OUT */
      d->control_phase = 0;
      return 0;
    }
    ep->out_tokens++;
    if (!d->control_in && d->control_phase == 1) {
      d->control_out_length += length;
      ep->toggle ^= 1;
      return (int)length;
    }
    d->status_out++;
    d->control_phase = 0;
    return 0;
  }
  if (toggle != ep->toggle) {
    ep->toggle_errors++;
  }
  if (pid == 1) {
    ep->in_tokens++;
    if (ep->shorted) {
      ep->in_after_short++;
      return -1;
    }
    if (ep->taken >= ep->length)
      return -1;                        /* nothing to say: NAK */
    n = ep->length - ep->taken;
    if (n > max_packet)
      n = max_packet;
    if (n > length)
      n = length;
    memcpy(buf, ep->data + ep->taken, n);
    ep->taken += n;
    ep->toggle ^= 1;
    if (n < max_packet && (endpoint & 0xF) == 3)
      ep->shorted = true;
    return (int)n;
  }
  ep->out_tokens++;
  memcpy(ep->data + ep->taken, buf, length);
  ep->taken += length;
  ep->toggle ^= 1;
  return (int)length;
}
