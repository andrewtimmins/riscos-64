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

/* uaudiodrvtest: c.uaudiodrv, the USB Audio Class driver, on a fake usbdi
 * and a fake SoundStream: attach on the hand-written headsets of
 * test.uaudiodesc, what it registers, the requests it makes to start a
 * capture (setting, rate on the endpoint or the clock), its isochronous
 * transfers, the samples a transfer's packets become and reach push from
 * the worker, the level requests, stop and detach. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "swis.h"
#include "soundinput.h"
#include "uaudio.h"
#include "uaudiodesc.h"
#include "usb.h"
#include "usbdi.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- the fake SoundStream and OS_Worker ---------------------------------- */

static soundstream_input_t *registered;
static unsigned             registers, deregisters, wakes, workers_started, workers_stopped;
static int16_t              pushed[4096];
static unsigned             pushed_frames, pushed_calls;
static bool                 started;

static void fake_push(uint32_t device, const int16_t *frames, uint32_t count)
{
  check(device == 5, "push names the device SoundStream gave");
  for (uint32_t i = 0; i < count * registered->channels && pushed_frames * 2 + i < 4096; i++)
    pushed[pushed_frames * registered->channels + i] = frames[i];
  pushed_frames += count;
  pushed_calls++;
}

_kernel_oserror *fake_swix(int swi, unsigned mask, ...)
{
  va_list a;

  (void)mask;
  va_start(a, mask);
  if (swi == OS_Worker) {
    long reason = va_arg(a, long);
    if (reason == 0 || reason == 3) {   /* 3: with a real-time level, as the driver asks */
      (void)va_arg(a, void *);
      (void)va_arg(a, void *);
      (void)va_arg(a, const char *);
      (void)va_arg(a, long);
      if (reason == 3)
        (void)va_arg(a, long);
      *va_arg(a, unsigned long *) = 77;
      workers_started++;
    } else if (reason == 1) {
      wakes++;
    } else if (reason == 2) {
      workers_stopped++;
    }
  } else if (swi == SoundStream_Register) {
    registered = va_arg(a, soundstream_input_t *);
    *va_arg(a, long *) = 5;
    *va_arg(a, long *) = (long)(uintptr_t)fake_push;
    registers++;
  } else if (swi == SoundStream_Deregister) {
    long n = va_arg(a, long);
    check(n == 5, "deregistered by its number");
    if (started)
      registered->stop(registered->ctx);   /* as SoundStream does */
    started = false;
    deregisters++;
  }
  va_end(a);
  return NULL;
}

void *usb_private_word;
void  usb_audio_entry(void) {}
_kernel_oserror *usb_audio(_kernel_swi_regs *r, void *pw);

void usb_say(const char *line)
{
  if (getenv("HCTEST_VERBOSE") != NULL)
    printf("  %s\n", line);
}

/* --- the fake usbdi ------------------------------------------------------- */

typedef struct {
  usb_setup_t s;
  uint8_t     data[16];
} req_t;

static req_t        reqs[64];
static unsigned     nreqs;
static int16_t      answer_min = -0x2800, answer_max = 0x0600, answer_cur = -0x0A00;
static unsigned     alt_set[8], set_interfaces;
static usbd_pipe_t  pipe_made;
static unsigned     pipes_opened, pipes_closed;
static usbd_xfer_t *queued[64];
static unsigned     nqueued, transfers;

int usbd_do_request(usbd_device_t *dev, const usb_setup_t *req, void *data, unsigned *actual)
{
  uint8_t *d = data;

  (void)dev;
  if (nreqs < 64) {
    reqs[nreqs].s = *req;
    if ((req->type & USB_DIR_IN) == 0 && data != NULL)
      memcpy(reqs[nreqs].data, data, req->length < 16 ? req->length : 16);
    nreqs++;
  }
  if ((req->type & USB_DIR_IN) != 0) {
    unsigned cs = req->value >> 8;
    memset(d, 0, req->length);
    if (req->request == UA2_RANGE && cs == UA2_CS_SAM_FREQ_CONTROL && (req->index >> 8) == 10) {
      /* One subrange: 44100 to 48000 by 3900. */
      static const uint8_t r[] = { 1, 0, 0x44, 0xAC, 0, 0, 0x80, 0xBB, 0, 0, 0x3C, 0x0F, 0, 0 };
      memcpy(d, r, req->length < sizeof r ? req->length : sizeof r);
    } else if (cs == UA_FU_VOLUME_CONTROL) {
      int16_t v = req->request == UA1_GET_MIN ? answer_min
                : req->request == UA1_GET_MAX ? answer_max : answer_cur;
      if (req->request == UA2_RANGE) {
        d[0] = 1;
        d[2] = (uint8_t)answer_min;
        d[3] = (uint8_t)((uint16_t)answer_min >> 8);
        d[4] = (uint8_t)answer_max;
        d[5] = (uint8_t)((uint16_t)answer_max >> 8);
        d[6] = 0x80;
      } else {
        d[0] = (uint8_t)v;
        d[1] = (uint8_t)((uint16_t)v >> 8);
      }
    } else if (cs == UA_FU_MUTE_CONTROL) {
      d[0] = 0;
    }
  }
  if (actual != NULL)
    *actual = req->length;
  return USBD_NORMAL_COMPLETION;
}

void usb_wait(unsigned centiseconds)
{
  (void)centiseconds;
}

/* As c.usbdi's: the interface's endpoint of that address. */
const usb_endpoint_descriptor_t *usbd_endpoint(usbd_interface_t *iface, unsigned address)
{
  for (unsigned i = 0; i < iface->endpoints; i++)
    if (iface->edesc[i] != NULL && iface->edesc[i]->address == address)
      return iface->edesc[i];
  return NULL;
}

int usbd_set_interface(usbd_interface_t *iface, unsigned alternate)
{
  alt_set[iface->idesc->number] = alternate;
  set_interfaces++;
  return USBD_NORMAL_COMPLETION;
}

int usbd_open_pipe(usbd_interface_t *iface, unsigned endpoint, usbd_pipe_t **pipe)
{
  memset(&pipe_made, 0, sizeof pipe_made);
  pipe_made.device = iface->device;
  pipe_made.endpoint = endpoint;
  pipe_made.type = UE_ISOCHRONOUS;
  *pipe = &pipe_made;
  pipes_opened++;
  nqueued = 0;
  return USBD_NORMAL_COMPLETION;
}

void usbd_close_pipe(usbd_pipe_t *pipe)
{
  pipe->closing = true;
  for (unsigned i = 0; i < nqueued; i++)
    if (queued[i] != NULL) {
      usbd_xfer_t *x = queued[i];
      queued[i] = NULL;
      x->callback(x, x->priv, USBD_CANCELLED);
    }
  nqueued = 0;
  pipes_closed++;
}

usbd_xfer_t *usbd_alloc_xfer(usbd_device_t *dev, unsigned size)
{
  usbd_xfer_t *x = calloc(1, sizeof *x);
  (void)dev;
  x->buffer = calloc(1, size);
  x->size = size;
  return x;
}

void usbd_free_xfer(usbd_xfer_t *x)
{
  if (x != NULL) {
    free(x->buffer);
    free(x);
  }
}

void usbd_setup_isoc_xfer(usbd_xfer_t *x, usbd_pipe_t *pipe, void *priv,
                          usbd_isoc_frame_t *frames, unsigned nframes, unsigned flags,
                          usbd_callback *callback)
{
  unsigned total = 0;
  for (unsigned i = 0; i < nframes; i++) {
    total += frames[i].length;
    frames[i].actual = 0;
    frames[i].status = USBD_IN_PROGRESS;
  }
  x->pipe = pipe;
  x->priv = priv;
  x->length = total;
  x->flags = flags;
  x->callback = callback;
  x->frames = frames;
  x->nframes = nframes;
}

int usbd_transfer(usbd_xfer_t *x)
{
  if (x->pipe->closing)
    return USBD_CANCELLED;
  check(x->frames != NULL && x->pipe->type == UE_ISOCHRONOUS, "only isochronous transfers");
  for (unsigned i = 0; i < nqueued; i++)
    if (queued[i] == NULL) {
      queued[i] = x;
      transfers++;
      return USBD_IN_PROGRESS;
    }
  if (nqueued < 64)
    queued[nqueued++] = x;
  transfers++;
  return USBD_IN_PROGRESS;
}

/* The oldest queued transfer back, its first packet with these bytes. */
static usbd_xfer_t *complete_one(const uint8_t *bytes, unsigned n)
{
  usbd_xfer_t *x = queued[0];
  if (x == NULL)
    return NULL;
  memmove(queued, queued + 1, (nqueued - 1) * sizeof queued[0]);
  queued[--nqueued] = NULL;
  memcpy(x->buffer, bytes, n);
  x->frames[0].actual = (uint16_t)n;
  x->frames[0].status = USBD_NORMAL_COMPLETION;
  for (unsigned i = 1; i < x->nframes; i++) {
    x->frames[i].actual = 0;
    x->frames[i].status = USBD_NORMAL_COMPLETION;
  }
  x->callback(x, x->priv, USBD_NORMAL_COMPLETION);
  return x;
}

/* --- a device ------------------------------------------------------------ */

static usbd_device_t dev;

static void make_device(const uint8_t *cdesc, unsigned length, unsigned speed)
{
  uint8_t *c = malloc(length);

  memcpy(c, cdesc, length);
  c[2] = (uint8_t)length;
  c[3] = (uint8_t)(length >> 8);
  memset(&dev, 0, sizeof dev);
  dev.address = 3;
  dev.speed = speed;
  dev.cdesc = c;
  dev.cdesc_length = length;
  strcpy(dev.product, "Headset");
  for (unsigned at = c[0]; at + 2 <= length; at += c[at])
    if (c[at + 1] == 4 && c[at + 3] == 0 && dev.interfaces < USBD_INTERFACES_MAX) {
      dev.iface[dev.interfaces].device = &dev;
      dev.iface[dev.interfaces].idesc = (const usb_interface_descriptor_t *)(c + at);
      dev.interfaces++;
    }
}

static const req_t *find_req(unsigned type, unsigned request, unsigned value, unsigned index)
{
  for (unsigned i = 0; i < nreqs; i++)
    if (reqs[i].s.type == type && reqs[i].s.request == request && reqs[i].s.value == value &&
        reqs[i].s.index == index)
      return &reqs[i];
  return NULL;
}

static void test_uac1(void)
{
  const req_t *r;
  uint8_t      pkt[96];
  char         line[400];

  make_device(head1, sizeof head1, USB_SPEED_FULL);
  check(dev.interfaces == 3, "head1: three interfaces");
  check(uaudio_driver.match_interface(&dev.iface[0]) && !uaudio_driver.match_interface(&dev.iface[1]),
        "matches the AudioControl interface, not a streaming one");
  check(uaudio_driver.attach_interface(&dev.iface[0]), "attaches");
  dev.iface[0].driver = &uaudio_driver;
  check(dev.iface[1].driver == &uaudio_driver && dev.iface[2].driver == &uaudio_driver &&
            dev.iface[1].softc == NULL,
        "and claims both streaming interfaces");
  check(workers_started == 1, "its worker started");
  check(registers == 1 && registered != NULL, "one capture registered (playback not yet)");
  check(strcmp(registered->name, "USB: Headset") == 0 && registered->rate == 48000 &&
            registered->channels == 1 && (registered->flags & SOUNDINPUT_HAS_LEVEL) != 0,
        "as \"USB: Headset\", 48000 Hz, mono, with a level");
  check(registered->min_gain == -640 && registered->max_gain == 96,
        "its gain -40 to +6 dB, from GET_MIN and GET_MAX (dB x 16)");
  check(find_req(0xA1, UA1_GET_MIN, 0x0200, 0x0500) != NULL,
        "GET_MIN of feature unit 5's master volume");

  nreqs = 0;
  check(registered->start(registered->ctx), "start");
  started = true;
  check(alt_set[2] == 1, "interface 2 to setting 1");
  r = find_req(0x22, UA1_SET_CUR, 0x0100, 0x82);
  check(r != NULL && r->s.length == 3 && r->data[0] == 0x80 && r->data[1] == 0xBB && r->data[2] == 0,
        "SET_CUR sampling frequency 48000 on endpoint &82, three bytes");
  check(pipes_opened == 1 && pipe_made.endpoint == 0x82 && nqueued == 8,
        "the endpoint's pipe opened, eight transfers queued");
  check(queued[0]->nframes == 1 && queued[0]->frames[0].length == 98,
        "each one packet (full speed: 1 ms) of wMaxPacketSize");

  for (unsigned i = 0; i < 48; i++) {
    int16_t v = (int16_t)(i * 1000 - 20000);
    pkt[2 * i] = (uint8_t)v;
    pkt[2 * i + 1] = (uint8_t)((uint16_t)v >> 8);
  }
  wakes = 0;
  complete_one(pkt, 96);
  check(nqueued == 8 && transfers == 9, "a transfer back is queued again at once");
  check(wakes == 1 && pushed_calls == 0, "the worker is woken; nothing pushed from the callback");
  usb_audio(NULL, NULL);
  check(pushed_frames == 48 && pushed[0] == -20000 && pushed[47] == 27000,
        "the worker pushes the packet's 48 frames, as they came");
  complete_one(pkt, 50);                   /* 25 frames */
  complete_one(pkt, 1);                    /* half a frame: none */
  usb_audio(NULL, NULL);
  check(pushed_frames == 48 + 25, "short packets: whole frames only");

  nreqs = 0;
  registered->set_level(registered->ctx, -320, true);
  r = find_req(0x21, UA1_SET_CUR, 0x0200, 0x0500);
  check(r != NULL && r->s.length == 2 && r->data[0] == 0x00 && r->data[1] == 0xEC,
        "set level -20 dB: SET_CUR volume -5120 (1/256 dB) on unit 5's master");
  r = find_req(0x21, UA1_SET_CUR, 0x0100, 0x0500);
  check(r != NULL && r->s.length == 1 && r->data[0] == 1, "and mute");
  registered->set_level(registered->ctx, -32000, false);
  r = &reqs[nreqs - 2];
  check(r->s.value == 0x0200 && (int16_t)(r->data[0] | r->data[1] << 8) == -0x2800,
        "a gain below the least is the least");
  {
    int32_t g;
    bool    m;
    registered->get_level(registered->ctx, &g, &m);
    check(g == -160 && !m, "get level: GET_CUR -10 dB is -160");
  }
  uaudio_info(&dev, usb_say);
  (void)line;

  registered->stop(registered->ctx);
  started = false;
  check(pipes_closed == 1 && alt_set[2] == 0 && nqueued == 0,
        "stop: the pipe closed, setting 0 (no bandwidth)");
  check(registered->start(registered->ctx) && nqueued == 8, "and it starts again");
  started = true;

  dev.gone = true;
  set_interfaces = 0;
  uaudio_driver.detach(&dev, dev.iface[1].softc);       /* a streaming one: nothing */
  check(deregisters == 0, "a streaming interface's detach does nothing");
  uaudio_driver.detach(&dev, dev.iface[0].softc);
  check(deregisters == 1 && pipes_closed == 2 && set_interfaces == 0,
        "unplugged: deregistered, its pipe closed, no requests to a gone device");
  free(dev.cdesc);
}

static void test_uac2(void)
{
  const req_t *r;
  uint8_t      pkt[16];

  registered = NULL;
  registers = deregisters = 0;
  nreqs = 0;
  answer_min = -0x3000;
  answer_max = 0;
  make_device(head2, sizeof head2, USB_SPEED_HIGH);
  check(uaudio_driver.attach_interface(&dev.iface[0]), "head2: attaches");
  check(find_req(0xA1, UA2_RANGE, 0x0100, 0x0A00) != NULL,
        "the clock source's rates asked for (RANGE, CS_SAM_FREQ_CONTROL, clock 10)");
  check(registers == 1 && registered->rate == 48000 && registered->channels == 1,
        "the microphone registered at 48000, from the clock's 44100 and 48000");
  check(find_req(0xA1, UA2_RANGE, 0x0200, 0x0500) != NULL && registered->min_gain == -768 &&
            registered->max_gain == 0,
        "its gain from the feature unit's RANGE: -48 to 0 dB");
  check((registered->flags & SOUNDINPUT_HAS_LEVEL) != 0, "with a level (volume; mute read-only)");
  nreqs = 0;
  check(registered->start(registered->ctx), "start");
  started = true;
  r = find_req(0x21, UA2_CUR, 0x0100, 0x0A00);
  check(r != NULL && r->s.length == 4 && r->data[0] == 0x80 && r->data[1] == 0xBB &&
            r->data[2] == 0 && r->data[3] == 0,
        "CUR 48000 on clock source 10, four bytes");
  check(nqueued == 8 && queued[0]->nframes == 8 && queued[0]->frames[0].length == 16,
        "high speed, bInterval 1: eight packets of 16 bytes a transfer");
  for (unsigned i = 0; i < 6; i++) {
    pkt[2 * i] = (uint8_t)(i + 1);
    pkt[2 * i + 1] = 0x10;
  }
  pushed_frames = 0;
  complete_one(pkt, 12);
  usb_audio(NULL, NULL);
  check(pushed_frames == 6 && pushed[0] == 0x1001 && pushed[5] == 0x1006,
        "six frames from a microframe's packet");
  registered->stop(registered->ctx);
  started = false;
  dev.gone = true;
  uaudio_driver.detach(&dev, dev.iface[0].softc);
  check(deregisters == 1, "detached");
  free(dev.cdesc);
}

int main(void)
{
  test_uac1();
  test_uac2();
  printf("uaudiodrvtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
