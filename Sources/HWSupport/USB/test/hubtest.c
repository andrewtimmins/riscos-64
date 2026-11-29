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

/* The host test of c.hub (23/11/2026): the hub driver against a fake hub
 * answering its class requests, as a USB 2 hub and as a USB 3 hub's
 * SuperSpeed side.  For the latter, from USB 3.2 chapter 10: its
 * descriptor is asked for as type &2A, it is told its depth before its
 * ports are used, its ports' power is bit 9 (which a USB 2 reading would
 * take for low speed), a stuck link is warm reset (BH_PORT_RESET), its
 * own changes are cleared, and a port whose device never answers is
 * disabled through its link state.  usbdi is stubbed: a device "made"
 * on a port is recorded with its speed. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hub.h"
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

/* --- the fake hub ------------------------------------------------------------ */

#define PORTS 4u

typedef struct {
  bool     connected;
  unsigned speed_bits;                  /* USB 2: low (bit 9) or high (bit 10) */
  unsigned link;                        /* USB 3: the link state */
  bool     stuck_until_warm;            /* USB 3: SS.Inactive until a warm reset */
  bool     powered, enabled;
  uint16_t change;
  unsigned resets, warm_resets;
  unsigned disabled_link;               /* USB 3: the state a PORT_LINK_STATE asked for */
} fport_t;

static struct {
  bool     ss;
  fport_t  port[PORTS + 1];
  unsigned desc_type_asked;
  int      depth_set;                   /* -1 until SET_HUB_DEPTH */
  bool     depth_before_power;          /* SET_HUB_DEPTH came before any port was powered */
  bool     any_powered;
  unsigned cleared[32];                 /* CLEAR_FEATUREs by feature */
  unsigned requests;
} fh;

static void fh_reset(bool ss)
{
  memset(&fh, 0, sizeof fh);
  fh.ss = ss;
  fh.depth_set = -1;
  for (unsigned p = 1; p <= PORTS; p++)
    fh.port[p].link = USB_SS_LINK_RX_DETECT;
}

static uint16_t fh_status(const fport_t *p)
{
  uint16_t s = 0;
  if (p->connected && !(fh.ss && p->link == USB_SS_LINK_INACTIVE))
    s |= USB_PORT_STS_CONNECTION;
  if (p->enabled)
    s |= USB_PORT_STS_ENABLE;
  if (fh.ss) {
    s |= (uint16_t)(p->link << 5);
    if (p->powered)
      s |= USB_SS_PORT_STS_POWER;       /* bit 9: power, on a USB 3 hub */
  } else {
    if (p->powered)
      s |= USB_PORT_STS_POWER;
    if (p->connected)
      s |= (uint16_t)p->speed_bits;
  }
  return s;
}

static int fh_request(const usb_setup_t *req, void *data, unsigned *actual)
{
  unsigned port = req->index & 0xFFu;
  fport_t *p = port >= 1 && port <= PORTS ? &fh.port[port] : NULL;

  fh.requests++;
  if (actual != NULL)
    *actual = 0;
  if (req->type == (USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_DEVICE) &&
      req->request == USB_GET_DESCRIPTOR) {
    uint8_t d[12] = { 12, 0, PORTS, 0, 0, 50, 0, 0, 0, 0, 0, 0 };
    unsigned n = req->length < sizeof d ? req->length : sizeof d;
    fh.desc_type_asked = req->value >> 8;
    if (fh.desc_type_asked != (fh.ss ? USB_DESC_SS_HUB : USB_DESC_HUB))
      return USBD_STALLED;                /* a hub answers only its own type */
    d[1] = (uint8_t)fh.desc_type_asked;
    memcpy(data, d, n);
    if (actual != NULL)
      *actual = n;
    return USBD_NORMAL_COMPLETION;
  }
  if (req->type == (USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_DEVICE) &&
      req->request == USB_HUB_SET_DEPTH) {
    if (!fh.ss)
      return USBD_STALLED;
    fh.depth_set = req->value;
    fh.depth_before_power = !fh.any_powered;
    return USBD_NORMAL_COMPLETION;
  }
  if (p == NULL)
    return USBD_STALLED;
  if (req->type == (USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_OTHER) &&
      req->request == USB_HUB_GET_STATUS) {
    uint16_t a[2] = { fh_status(p), p->change };
    memcpy(data, a, 4);
    if (actual != NULL)
      *actual = 4;
    return USBD_NORMAL_COMPLETION;
  }
  if (req->type == (USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_OTHER) &&
      req->request == USB_HUB_SET_FEATURE) {
    switch (req->value) {
    case USB_PORT_POWER:
      p->powered = true;
      fh.any_powered = true;
      return USBD_NORMAL_COMPLETION;
    case USB_PORT_RESET:
      p->resets++;
      if (fh.ss && p->link == USB_SS_LINK_INACTIVE) {
        p->change |= USB_C_PORT_RESET_BIT;
        return USBD_NORMAL_COMPLETION;    /* a hot reset cannot bring a stuck link back */
      }
      if (p->connected) {
        p->enabled = true;
        p->link = USB_SS_LINK_U0;
      }
      p->change |= USB_C_PORT_RESET_BIT;
      return USBD_NORMAL_COMPLETION;
    case USB_BH_PORT_RESET:
      if (!fh.ss)
        return USBD_STALLED;
      p->warm_resets++;
      if (p->connected) {
        p->enabled = true;
        p->link = USB_SS_LINK_U0;
        p->stuck_until_warm = false;
      }
      p->change |= USB_C_PORT_BH_RESET_BIT | USB_C_PORT_RESET_BIT | USB_C_PORT_LINK_STATE_BIT;
      return USBD_NORMAL_COMPLETION;
    case USB_PORT_LINK_STATE:
      if (!fh.ss)
        return USBD_STALLED;
      p->disabled_link = req->index >> 8;
      p->link = req->index >> 8;
      p->enabled = false;
      return USBD_NORMAL_COMPLETION;
    default:
      return USBD_STALLED;
    }
  }
  if (req->type == (USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_OTHER) &&
      req->request == USB_HUB_CLEAR_FEATURE) {
    if (req->value < 32)
      fh.cleared[req->value]++;
    switch (req->value) {
    case USB_C_PORT_CONNECTION:   p->change &= (uint16_t)~1u; break;
    case USB_C_PORT_ENABLE:
      if (fh.ss)
        return USBD_STALLED;              /* a USB 3 hub has no enable change */
      p->change &= (uint16_t)~USB_C_PORT_ENABLE_BIT;
      break;
    case USB_C_PORT_RESET:        p->change &= (uint16_t)~USB_C_PORT_RESET_BIT; break;
    case USB_C_PORT_SUSPEND:      p->change &= (uint16_t)~USB_C_PORT_SUSPEND_BIT; break;
    case USB_C_PORT_OVER_CURRENT: p->change &= (uint16_t)~USB_C_PORT_OVER_CURRENT_BIT; break;
    case USB_C_BH_PORT_RESET:     p->change &= (uint16_t)~USB_C_PORT_BH_RESET_BIT; break;
    case USB_C_PORT_LINK_STATE:   p->change &= (uint16_t)~USB_C_PORT_LINK_STATE_BIT; break;
    case USB_C_PORT_CONFIG_ERROR: p->change &= (uint16_t)~USB_C_PORT_CONFIG_ERROR_BIT; break;
    case USB_PORT_ENABLE:
      if (fh.ss)
        return USBD_STALLED;
      p->enabled = false;
      break;
    default:
      return USBD_STALLED;
    }
    return USBD_NORMAL_COMPLETION;
  }
  return USBD_STALLED;
}

/* --- usbdi, stubbed ----------------------------------------------------------- */

static unsigned made_speed[PORTS + 1], made_count[PORTS + 1], tries_count[PORTS + 1];
static bool     refuse_device[PORTS + 1];
static usbd_device_t children[PORTS + 1];

int usbd_do_request(usbd_device_t *dev, const usb_setup_t *req, void *data, unsigned *actual)
{
  (void)dev;
  return fh_request(req, data, actual);
}

int usbd_new_device_try(usbd_device_t *parent, unsigned port, unsigned speed,
                        usbd_device_t **made, unsigned try)
{
  (void)parent;
  (void)try;
  tries_count[port]++;
  if (refuse_device[port])
    return USBD_IOERROR;
  made_speed[port] = speed;
  made_count[port]++;
  children[port].speed = speed;
  children[port].port = port;
  *made = &children[port];
  return USBD_NORMAL_COMPLETION;
}

static unsigned disconnects[PORTS + 1];

void usbd_disconnect(usbd_device_t *dev)
{
  dev->gone = true;
  if (dev->port <= PORTS)
    disconnects[dev->port]++;
}

const usb_endpoint_descriptor_t *usbd_find_endpoint(usbd_interface_t *iface, unsigned type,
                                                    unsigned direction)
{
  (void)iface;
  (void)type;
  (void)direction;
  return NULL;                          /* no interrupt pipe: every port is looked at once */
}

int usbd_open_pipe_intr(usbd_interface_t *iface, unsigned endpoint, void *priv,
                        unsigned length, usbd_callback *callback, usbd_pipe_t **pipe)
{
  (void)iface;
  (void)endpoint;
  (void)priv;
  (void)length;
  (void)callback;
  *pipe = NULL;
  return USBD_NOMEM;
}

const char *usbd_errstr(int status)
{
  return status == USBD_NORMAL_COMPLETION ? "done" : "failed";
}

void usb_wait(unsigned centiseconds)
{
  (void)centiseconds;
}

void usb_say(const char *line)
{
  if (getenv("HCTEST_VERBOSE") != NULL)
    printf("  say: %s\n", line);
}

void usb_needs_explore(void)
{
}

/* --- the test ------------------------------------------------------------------ */

static usbd_device_t *hub_device(unsigned speed, unsigned depth)
{
  static usbd_device_t d[4];
  static unsigned      n;
  usbd_device_t       *h = &d[n++ % 4];

  memset(h, 0, sizeof *h);
  h->address = 5;
  h->speed = speed;
  h->depth = depth;
  h->interfaces = 1;
  h->ddesc.device_class = USB_CLASS_HUB;
  h->ddesc.device_protocol = speed == USB_SPEED_SUPER ? 3 : 1;
  return h;
}

static void counts_clear(void)
{
  memset(made_speed, 0, sizeof made_speed);
  memset(made_count, 0, sizeof made_count);
  memset(tries_count, 0, sizeof tries_count);
  memset(refuse_device, 0, sizeof refuse_device);
  memset(children, 0, sizeof children);
  memset(disconnects, 0, sizeof disconnects);
}

int main(void)
{
  usbd_device_t *h;

  /* A USB 2 hub: descriptor &29, no depth, power bit 8, low speed bit 9. */
  fh_reset(false);
  counts_clear();
  fh.port[1].connected = true;
  fh.port[1].speed_bits = USB_PORT_STS_LOW_SPEED;
  fh.port[2].connected = true;
  fh.port[2].speed_bits = USB_PORT_STS_HIGH_SPEED;
  /* An empty port with a reset change and a resume change it never had
   * cleared (a Terminus FE1.1 on a dock reported &0010 on an empty port
   * at every interrupt, 25/11/2026). */
  fh.port[3].change = USB_C_PORT_RESET_BIT | USB_C_PORT_SUSPEND_BIT;
  h = hub_device(USB_SPEED_HIGH, 0);
  check(uhub_driver.match_device(h), "a hub is matched by its class");
  check(uhub_driver.attach_device(h), "a USB 2 hub attaches");
  check(fh.desc_type_asked == USB_DESC_HUB && fh.depth_set == -1,
        "a USB 2 hub's descriptor is type &29, and it is not told a depth");
  check(uhub_ports(h) == PORTS, "its ports are known");
  check(made_count[1] == 1 && made_speed[1] == USB_SPEED_LOW, "low speed read from bit 9");
  check(made_count[2] == 1 && made_speed[2] == USB_SPEED_HIGH, "high speed from bit 10");
  check(made_count[3] == 0 && made_count[4] == 0, "nothing made for empty ports");
  check(fh.port[1].warm_resets == 0, "a USB 2 hub's port is never warm reset");
  check(fh.port[3].change == 0, "an empty port's stray reset and resume changes are cleared");

  /* Port 1's device unplugged and another plugged in before the next
   * explore: connected at both looks, C_PORT_CONNECTION set.  The old
   * device is dropped and the new one enumerated (USB 2.0 11.24.2.7.2.1).
   * The explore is asked for through port 2's reattach, which has its
   * own reason to look at port 2 and must leave port 1's change to it. */
  fh.port[1].change |= USB_PORT_STS_CONNECTION;
  fh.port[1].speed_bits = 0;            /* full speed now, as an ISP loader */
  fh.port[1].enabled = false;
  children[2].parent = h;
  children[1].gone = false;
  check(uhub_reattach(&children[2]), "an explore is asked for");
  uhub_explore_pending();
  check(disconnects[1] == 1, "a disconnect and reconnect within one explore drops the old device");
  check(made_count[1] == 2 && made_speed[1] == USB_SPEED_FULL,
        "and enumerates the new one afresh, at its own speed");
  check((fh.port[1].change & USB_PORT_STS_CONNECTION) == 0, "the connect change cleared");
  check(disconnects[3] == 0 && made_count[3] == 0 && disconnects[4] == 0,
        "nothing done to unchanged ports");
  uhub_driver.detach(h, h->softc);

  /* A USB 3 hub's SuperSpeed side, at depth 1 (behind another hub). */
  fh_reset(true);
  counts_clear();
  fh.port[2].connected = true;          /* a SuperSpeed device whose link trained */
  fh.port[2].link = USB_SS_LINK_U0;
  fh.port[3].connected = true;          /* one whose link is stuck */
  fh.port[3].link = USB_SS_LINK_INACTIVE;
  fh.port[4].change = USB_C_PORT_LINK_STATE_BIT;   /* a link change with nothing there */
  h = hub_device(USB_SPEED_SUPER, 1);
  check(uhub_driver.attach_device(h), "a USB 3 hub attaches");
  check(fh.desc_type_asked == USB_DESC_SS_HUB, "its descriptor is asked for as type &2A");
  check(fh.depth_set == 1 && fh.depth_before_power,
        "it is told its depth (1) with SET_HUB_DEPTH before any port is powered");
  check(fh.port[1].powered && fh.port[4].powered, "every port powered");
  check(made_count[1] == 0, "a powered empty port (bit 9 set) is not taken for a low-speed device");
  check(made_count[2] == 1 && made_speed[2] == USB_SPEED_SUPER && fh.port[2].resets == 1 &&
            fh.port[2].warm_resets == 0,
        "a trained link: a hot reset, then a SuperSpeed device");
  check(made_count[3] == 1 && made_speed[3] == USB_SPEED_SUPER && fh.port[3].warm_resets == 1,
        "a link stuck in SS.Inactive: a warm reset, then a SuperSpeed device");
  check(fh.cleared[USB_C_BH_PORT_RESET] >= 1, "the warm reset's change is cleared");
  check(fh.port[4].change == 0 && fh.cleared[USB_C_PORT_LINK_STATE] >= 1 && made_count[4] == 0,
        "a link state change on an empty port is cleared and nothing more");
  check(fh.cleared[USB_C_PORT_ENABLE] == 0, "no enable change is ever cleared on a USB 3 hub");
  uhub_driver.detach(h, h->softc);

  /* A device on a USB 3 hub that never answers: warm resets for the
   * tries after the first, then its link sent to SS.Disabled. */
  fh_reset(true);
  counts_clear();
  fh.port[1].connected = true;
  fh.port[1].link = USB_SS_LINK_U0;
  refuse_device[1] = true;
  h = hub_device(USB_SPEED_SUPER, 0);
  check(uhub_driver.attach_device(h), "a USB 3 hub on a root port attaches");
  check(fh.depth_set == 0, "told depth 0 on a root port");
  check(tries_count[1] == 4 && fh.port[1].resets == 1 && fh.port[1].warm_resets == 3,
        "four tries: a hot reset first, warm resets after");
  check(fh.port[1].disabled_link == USB_SS_LINK_DISABLED && fh.cleared[USB_PORT_ENABLE] == 0,
        "the port is disabled by sending its link to SS.Disabled, not by PORT_ENABLE");
  uhub_driver.detach(h, h->softc);

  printf("hubtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
