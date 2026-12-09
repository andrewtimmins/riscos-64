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

/* typectest: c.typec against a fake FUSB302 and a fake partner.
 *
 * The fake works out what Status0 would read from the switches, the
 * MDAC and what is on the other end of the cable, with the datasheet's
 * thresholds (BC_LVL 0.2/0.66/1.23 V, COMP against (MDAC + 1) x 42 mV on
 * CC or x 420 mV on VBUS, VBUSOK above 4 V): our Rp is 80 uA, our Rd and
 * a sink's Rd 5.1 kohm, Ra 1 kohm, a source's default Rp 56 kohm to 5 V.
 * After every look the rule is checked: our 5 V is on only while the
 * partner is a sink that is not driving VBUS. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "typec.h"
#include "usbpd.h"

typedef enum { T_OPEN, T_RD, T_RA, T_RP } term_t;

static struct {
  uint8_t reg[256];
  term_t  cc[3];             /* the partner's termination on CC1, CC2 */
  bool    partner_vbus;      /* the partner drives VBUS (a charger, a dock) */
  bool    source_waits_rd;   /* ... only after seeing our Rd for 150 ms */
  unsigned rd_seen_ms;
  double  residual;          /* VBUS left on the line after ours goes off */
  bool    dead;              /* the I2C bus fails */
  bool    absent;            /* nothing at &22 */
  bool    gpio;              /* GPIO1_A3 */
  unsigned pu_writes;        /* Switches0 writes with a pull-up */
  unsigned gpio_on_count;
  unsigned gpio_off_count;   /* high to low */
  int     percent;           /* the battery's charge, -1 not known */
  double  rp_volts;          /* a source's Rp against our Rd: 0 the default's */
  bool    backfeed;          /* our Rp, held for a look, raises VBUS 1.5 V (to 3 V at most):
                              * what the port did with nothing in it, 27/11/2026 */
  bool    stale;             /* the first Status0 read after Switches0 or Measure writes
                              * gives what it read before them (the board, 27/11/2026) */
  bool    stale_pending;
  uint8_t last_status;
  unsigned attaches;         /* entries to TYPEC_ATTACH_WAIT */
  unsigned sinks;            /* entries to TYPEC_SINK */
  bool    vconn_dead;        /* the FUSB302's VCONN input not powered: the switch gives 0 V */
} f;

static unsigned failures, checks;
static char     lastlog[512];
static char     vconnlog[512];          /* the last line naming VCONN or Ra */
static char     attachlog[512];         /* the last "a sink is attached" line */
static unsigned logs;

void hlog(const char *format, ...)
{
  va_list a;
  va_start(a, format);
  vsnprintf(lastlog, sizeof lastlog, format, a);
  va_end(a);
  if (strstr(lastlog, "VCONN") != NULL)
    strcpy(vconnlog, lastlog);
  if (strstr(lastlog, "a sink is attached") != NULL)
    strcpy(attachlog, lastlog);
  logs++;
  if (getenv("TYPEC_VERBOSE"))
    printf("    log: %s\n", lastlog);
}

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); \
  printf(__VA_ARGS__); printf("\n"); } } while (0)

static double vbus_volts(void)
{
  if (f.gpio)
    return 5.0;
  if (f.partner_vbus && (!f.source_waits_rd || f.rd_seen_ms >= 150))
    return 5.0;
  return f.residual;
}

/* The voltage on CC pin p with our switches as they are. */
static double cc_volts(unsigned p)
{
  uint8_t s = f.reg[0x02];
  bool    pu = (s & (p == 1 ? 0x40 : 0x80)) != 0, pd = (s & (p == 1 ? 0x01 : 0x02)) != 0;
  bool    vconn = (s & (p == 1 ? 0x10 : 0x20)) != 0;
  term_t  t = f.cc[p];

  if (vconn)
    return f.vconn_dead ? 0.0 : 5.0;    /* VCONN, through the switch */
  if (pu && pd)
    return 0.0;                         /* nonsense: treat as shorted */
  if (pu) {
    if (t == T_RD) return 80e-6 * 5100;
    if (t == T_RA) return 80e-6 * 1000;
    return 3.0;                         /* open or Rp-Rp: pulled high */
  }
  if (pd) {
    if (t == T_RP) return f.rp_volts > 0 ? f.rp_volts : 5.0 * 5100 / (5100 + 56000);
    return 0.0;
  }
  if (t == T_RP) return 4.0;
  return 0.0;
}

static uint8_t status0(void)
{
  uint8_t s = f.reg[0x02], m = f.reg[0x04], st = 0;
  double  v = 0;
  bool    measured = true;

  if (vbus_volts() > 4.0 && (f.reg[0x0B] & 4))
    st |= 0x80;
  if ((m & 0x40) != 0 && (s & 0x0C) == 0)
    v = vbus_volts(), st |= v > ((m & 0x3F) + 1) * 0.42 ? 0x20 : 0;
  else if (s & 0x04)
    v = cc_volts(1);
  else if (s & 0x08)
    v = cc_volts(2);
  else
    measured = false;
  if (measured && (m & 0x40) == 0) {
    if (v > ((m & 0x3F) + 1) * 0.042)
      st |= 0x20;
    st |= v < 0.2 ? 0 : v < 0.66 ? 1 : v < 1.23 ? 2 : 3;
  }
  return st;
}

int typec_i2c_read(unsigned reg, uint8_t *value)
{
  if (f.dead || f.absent)
    return -1;
  if (reg == 0x40 && f.stale && f.stale_pending) {
    f.stale_pending = false;
    *value = f.last_status;
    return 0;
  }
  *value = reg == 0x40 ? status0() : f.reg[reg];
  return 0;
}

int typec_i2c_write(unsigned reg, uint8_t value)
{
  if (f.dead || f.absent)
    return -1;
  if ((reg == 0x02 || reg == 0x04) && f.reg[reg] != value) {
    if (!f.stale_pending)
      f.last_status = status0();        /* what it read before the change */
    f.stale_pending = true;
  }
  f.reg[reg] = value;
  if (reg == 0x02 && (value & 0xC0) != 0)
    f.pu_writes++;
  return 0;
}

void typec_vbus(bool on)
{
  if (on && !f.gpio)
    f.gpio_on_count++;
  if (!on && f.gpio)
    f.gpio_off_count++;
  f.gpio = on;
}

bool typec_vbus_level(void)
{
  return f.gpio;
}

void typec_delay_us(unsigned us)
{
  (void)us;
}

bool typec_may_source(bool cut, int *percent)
{
  *percent = f.percent;
  return f.percent < 0 || f.percent >= (cut ? 8 : 15);
}

/* c.usbpd's hooks: the registers only (c.usbpd itself is tested by pdtest). */
static uint64_t fake_us;

int typec_i2c_read_n(unsigned reg, uint8_t *to, unsigned n)
{
  for (unsigned i = 0; i < n; i++)
    if (typec_i2c_read(reg == 0x43 ? reg : reg + i, &to[i]) != 0)
      return -1;
  return 0;
}

int typec_i2c_write_n(unsigned reg, const uint8_t *from, unsigned n)
{
  (void)from;
  (void)n;
  return f.dead || f.absent || reg != 0x43 ? -1 : 0;
}

bool typec_int_asserted(void)
{
  return false;
}

uint64_t typec_now_us(void)
{
  return fake_us += 1000;
}

bool typec_may_hard_reset(int *percent, int *mv)
{
  *percent = f.percent;
  *mv = -1;
  return false;
}

static void reset_fake(void)
{
  memset(&f, 0, sizeof f);
  f.percent = 60;
  f.reg[0x01] = 0x91;                   /* FUSB302B rev B */
  f.reg[0x02] = 0x03;
  f.reg[0x04] = 0x31;
  f.reg[0x06] = 0x24;
  f.reg[0x08] = 0x02;
  f.reg[0x0B] = 0x01;
}

/* A fresh c.typec: it is linked in once, so it is put back to START. */
static void fresh(void)
{
  typec_stop();
  reset_fake();
}

static bool partner_is_safe_sink(void)
{
  bool rd = f.cc[1] == T_RD || f.cc[2] == T_RD;
  bool src = f.cc[1] == T_RP || f.cc[2] == T_RP || f.partner_vbus;
  return rd && !src;
}

/* n looks of 100 ms; the rule checked after each. */
static void looks(unsigned n, const char *what)
{
  for (unsigned i = 0; i < n; i++) {
    typec_state_t before = typec_state();
    typec_poll();
    if (typec_state() != before && typec_state() == TYPEC_ATTACH_WAIT)
      f.attaches++;
    if (typec_state() != before && typec_state() == TYPEC_SINK)
      f.sinks++;
    if ((f.reg[0x02] & 0x03) == 0x03 && (f.reg[0x02] & 0xC0) == 0)
      f.rd_seen_ms += 100;
    else
      f.rd_seen_ms = 0;
    CHECK(!f.gpio || partner_is_safe_sink(), "%s: 5 V on with no safe sink (look %u)", what, i);
    {
      /* VCONN: only with our 5 V on, only on a pin with Ra (the other pin
       * the sink's Rd), and never with a pull-up or pull-down there. */
      uint8_t s = f.reg[0x02];
      for (unsigned p = 1; p <= 2; p++) {
        uint8_t vb = p == 1 ? 0x10 : 0x20, own = p == 1 ? 0x41 : 0x82;
        if ((s & vb) == 0 || f.dead)
          continue;                     /* a dead bus: nothing can be written */
        CHECK(f.gpio && typec_state() == TYPEC_SOURCE, "%s: VCONN on CC%u without our 5 V", what, p);
        CHECK(f.cc[p] == T_RA && f.cc[3 - p] == T_RD, "%s: VCONN on CC%u, not an Ra (Switches0 &%02X)",
              what, p, s);
        CHECK((s & own) == 0, "%s: VCONN and Rp or Rd on CC%u: Switches0 &%02X", what, p, s);
      }
      CHECK((s & 0x30) != 0x30, "%s: VCONN on both pins", what);
      CHECK(typec_vconn_on() == ((s & 0x30) != 0) || f.dead, "%s: VCONN recorded %d, Switches0 &%02X",
            what, typec_vconn_on(), s);
    }
    if (f.backfeed && (f.reg[0x02] & 0xC0) != 0)
      f.residual = f.residual + 1.5 > 3.0 ? 3.0 : f.residual + 1.5;
    else if (f.residual > 0 && !f.gpio)
      f.residual = f.residual > 1.0 ? f.residual - 1.0 : 0.0;
  }
}

static void test_nothing(void)
{
  fresh();
  looks(30, "nothing attached");
  CHECK(!f.gpio, "nothing attached: 5 V on");
  CHECK(typec_state() == TYPEC_UNATTACHED, "nothing attached: state %d", typec_state());
  CHECK((f.reg[0x02] & 0x03) == 0x03, "nothing attached: resting Switches0 &%02X", f.reg[0x02]);
  CHECK((f.reg[0x0B] & 0x07) == 0x07, "measure block not powered: &%02X", f.reg[0x0B]);
  CHECK((f.reg[0x06] & 0x0C) == 0x04, "HOST_CUR not default: &%02X", f.reg[0x06]);
}

static void test_sink(void)
{
  fresh();
  looks(3, "before the stick");
  f.cc[1] = T_RD;                       /* C-to-A adapter, stick in it */
  looks(4, "sink debounce");
  CHECK(!f.gpio, "sink: 5 V on before Try.SNK and TryWait.SRC (state %d)", typec_state());
  looks(6, "sink");
  CHECK(f.gpio, "sink attached: 5 V not on after 1 s (state %d)", typec_state());
  CHECK(typec_state() == TYPEC_SOURCE, "sink: state %d", typec_state());
  CHECK((f.reg[0x02] & 0x03) == 0 && (f.reg[0x02] & 0xC0) == 0xC0,
        "sink: not presenting Rp: &%02X", f.reg[0x02]);
  looks(20, "sink stays");
  CHECK(f.gpio && f.gpio_on_count == 1, "sink: 5 V dropped or toggled (%u)", f.gpio_on_count);

  /* Unplugged: off on the very next look. */
  f.cc[1] = T_OPEN;
  looks(1, "detach");
  CHECK(!f.gpio, "detach: 5 V still on");
  CHECK(typec_state() == TYPEC_DISCHARGE, "detach: state %d", typec_state());
  looks(3, "after detach");
  CHECK(typec_state() == TYPEC_UNATTACHED, "after detach: state %d", typec_state());

  /* Flipped plug: Rd on CC2 works the same. */
  f.cc[2] = T_RD;
  looks(12, "sink on CC2");
  CHECK(f.gpio, "sink on CC2: 5 V not on");
  f.cc[2] = T_RA;                       /* Rd turned to Ra: not a sink any more */
  looks(1, "Rd to Ra");
  CHECK(!f.gpio, "Rd to Ra: 5 V still on");
}

static void test_sink_with_slow_discharge(void)
{
  fresh();
  f.cc[1] = T_RD;
  looks(12, "sink");
  CHECK(f.gpio, "sink: not on");
  f.cc[1] = T_OPEN;
  looks(1, "detach");
  f.residual = 3.0;                     /* falls 1 V a look */
  CHECK(!f.gpio, "detach: on");
  unsigned pu = f.pu_writes;
  looks(2, "discharging");
  CHECK(f.pu_writes == pu, "Rp presented while VBUS was still up");
  looks(10, "discharged");
  CHECK(typec_state() == TYPEC_UNATTACHED, "discharged: state %d", typec_state());
}

static void test_charger(void)
{
  /* Already plugged in at boot: never a pull-up, never 5 V. */
  fresh();
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(50, "charger at boot");
  CHECK(!f.gpio && f.gpio_on_count == 0, "charger at boot: 5 V on");
  CHECK(f.pu_writes == 0, "charger at boot: Rp presented %u times (charging interrupted)",
        f.pu_writes);
  CHECK(typec_state() == TYPEC_SINK, "charger at boot: state %d", typec_state());

  /* A charger that waits for our Rd before giving VBUS, plugged later. */
  fresh();
  looks(5, "before the charger");
  f.cc[2] = T_RP;
  f.partner_vbus = true;
  f.source_waits_rd = true;
  looks(1, "charger plugged");
  unsigned pu = f.pu_writes;
  looks(50, "charger");
  CHECK(!f.gpio && f.gpio_on_count == 0, "charger: 5 V on");
  CHECK(f.pu_writes == pu, "charger: Rp presented after it was seen (charging interrupted)");
  CHECK(typec_state() == TYPEC_SINK, "charger: state %d", typec_state());
  CHECK(vbus_volts() > 4.0, "charger: it never saw our Rd long enough to give VBUS");

  /* Unplugged: back to looking, and a sink after it gets 5 V. */
  f.cc[2] = T_OPEN;
  f.partner_vbus = false;
  looks(3, "charger unplugged");
  CHECK(typec_state() == TYPEC_UNATTACHED, "charger unplugged: state %d", typec_state());
  f.cc[1] = T_RD;
  looks(12, "sink after charger");
  CHECK(f.gpio, "sink after charger: 5 V not on");
}

static void test_vbus_only(void)
{
  /* VBUS with no Rp seen (a broken or legacy cable): never on. */
  fresh();
  f.cc[1] = T_RD;                       /* even with an Rd-looking pin */
  f.partner_vbus = true;
  looks(50, "VBUS from outside");
  CHECK(f.gpio_on_count == 0, "VBUS from outside: 5 V on");
}

static void test_vbus_half(void)
{
  /* VBUS at 2 V: below VBUSOK's 4 V, above vSafe0V.  Never Rp, never on. */
  fresh();
  f.cc[1] = T_RD;
  f.residual = 2.0;
  for (unsigned i = 0; i < 30; i++) {
    looks(1, "VBUS at 2 V");
    f.residual = 2.0;                   /* held there */
  }
  CHECK(f.gpio_on_count == 0, "VBUS at 2 V: 5 V on");
  CHECK(f.pu_writes == 0, "VBUS at 2 V: Rp presented %u times", f.pu_writes);

  /* VBUS (without Rp) appears in the middle of each stage before the
   * 5 V goes on. */
  for (unsigned at = 1; at <= 8; at++) {
    fresh();
    f.cc[1] = T_RD;
    looks(at, "debouncing");
    if (f.gpio)
      break;
    f.partner_vbus = true;
    looks(20, "VBUS appeared mid-way");
    CHECK(f.gpio_on_count == 0, "VBUS appeared after %u looks: 5 V on", at);
  }
}

static void test_source_no_vbus(void)
{
  /* A source showing Rp that has not given VBUS (yet): never on. */
  fresh();
  f.cc[1] = T_RP;
  looks(50, "source with Rp only");
  CHECK(f.gpio_on_count == 0, "source with Rp: 5 V on");
  CHECK(f.pu_writes == 0, "source with Rp: Rp presented");
  CHECK(typec_state() == TYPEC_SINK, "source with Rp: state %d", typec_state());

  /* Rp appears while we are debouncing a sink (a DRP that changed role). */
  fresh();
  f.cc[1] = T_RD;
  looks(2, "debouncing");
  f.cc[1] = T_RP;
  looks(20, "Rd became Rp");
  CHECK(f.gpio_on_count == 0, "Rd became Rp: 5 V on");
}

static void test_try_sink(void)
{
  /* A dual-role partner: Rd when we look as a source, Rp when we try as
   * a sink.  It must end up giving us power, not taking ours. */
  fresh();
  f.cc[1] = T_RD;
  for (unsigned i = 0; i < 20; i++) {
    looks(1, "dual-role partner");
    if (typec_state() == TYPEC_TRY_SNK)
      f.cc[1] = T_RP;
  }
  CHECK(f.gpio_on_count == 0, "dual-role partner: 5 V on");
  CHECK(typec_state() == TYPEC_SINK, "dual-role partner: state %d", typec_state());
}

static void test_accessories(void)
{
  fresh();
  f.cc[1] = T_RD;
  f.cc[2] = T_RD;                       /* debug accessory */
  looks(30, "Rd on both");
  CHECK(f.gpio_on_count == 0, "Rd on both: 5 V on");
  fresh();
  f.cc[1] = T_RA;
  f.cc[2] = T_RA;                       /* audio accessory */
  looks(30, "Ra on both");
  CHECK(f.gpio_on_count == 0, "Ra on both: 5 V on");
  fresh();
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;                       /* a sink through an e-marked cable */
  looks(12, "Rd and Ra");
  CHECK(f.gpio, "Rd and Ra: 5 V not on");
}

static void test_glitch(void)
{
  /* Rd for one look only: never on. */
  fresh();
  f.cc[1] = T_RD;
  looks(1, "glitch");
  f.cc[1] = T_OPEN;
  looks(20, "after glitch");
  CHECK(f.gpio_on_count == 0, "glitch: 5 V on");
}

static void test_i2c_failure(void)
{
  fresh();
  f.cc[1] = T_RD;
  looks(12, "sink");
  CHECK(f.gpio, "sink: not on");
  f.dead = true;
  looks(1, "bus failed");
  CHECK(!f.gpio, "bus failed: 5 V still on");
  CHECK(typec_state() == TYPEC_FAULT, "bus failed: state %d", typec_state());
  looks(100, "bus still failed");
  CHECK(!f.gpio && f.gpio_on_count == 1, "bus failed: 5 V came back");
  unsigned l = logs;
  looks(100, "bus still failed, quiet");
  CHECK(logs == l, "bus failed: %u log lines in 10 s", logs - l);
  f.dead = false;
  looks(60, "bus back");
  CHECK(typec_state() == TYPEC_SOURCE && f.gpio, "bus back: state %d, 5 V %d", typec_state(),
        f.gpio);

  /* Failing in the middle of a debounce. */
  fresh();
  f.cc[1] = T_RD;
  looks(2, "debouncing");
  f.dead = true;
  looks(20, "failed while debouncing");
  CHECK(f.gpio_on_count == 0, "failed while debouncing: 5 V on");
}

static void test_absent(void)
{
  fresh();
  f.absent = true;
  f.cc[1] = T_RD;
  looks(50, "no FUSB302");
  CHECK(f.gpio_on_count == 0, "no FUSB302: 5 V on");
  CHECK(typec_state() == TYPEC_ABSENT, "no FUSB302: state %d", typec_state());
  f.absent = false;
  looks(100, "no FUSB302 (it never comes back)");
  CHECK(f.gpio_on_count == 0, "no FUSB302: 5 V on later");

  fresh();
  f.reg[0x01] = 0xFF;                   /* something else answering */
  f.cc[1] = T_RD;
  looks(30, "not a FUSB302");
  CHECK(f.gpio_on_count == 0 && typec_state() == TYPEC_ABSENT, "not a FUSB302: 5 V on");
}

static void test_toggle_left_on(void)
{
  /* U-Boot or the last OS left the autonomous toggle on. */
  fresh();
  f.reg[0x08] = 0x03;
  looks(1, "toggle on");
  CHECK((f.reg[0x08] & 1) == 0, "the toggle is still on: Control2 &%02X", f.reg[0x08]);
}

static void test_quiet(void)
{
  fresh();
  looks(2, "start");
  unsigned l = logs;
  looks(600, "a minute of nothing");
  CHECK(logs == l, "nothing attached: %u log lines in a minute", logs - l);
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(600, "a minute of charging");
  CHECK(logs == l + 2, "charging: %u log lines in a minute (sink, then its current)", logs - l);
}

static void test_stop(void)
{
  fresh();
  f.cc[1] = T_RD;
  looks(12, "sink");
  CHECK(f.gpio, "sink: not on");
  typec_stop();
  CHECK(!f.gpio, "stop: 5 V still on");
  CHECK((f.reg[0x02] & 0xC3) == 0x03, "stop: not a sink: &%02X", f.reg[0x02]);
}

static void test_low_battery(void)
{
  /* A dock with no supply at 10%: refused, and stays refused quietly. */
  fresh();
  f.percent = 10;
  f.cc[1] = T_RD;
  looks(20, "low battery sink");
  CHECK(f.gpio_on_count == 0, "low battery: 5 V on");
  CHECK(typec_state() == TYPEC_REFUSED, "low battery: state %d", typec_state());
  CHECK(typec_power() == TYPEC_POWER_REFUSED, "low battery: power %u", typec_power());
  unsigned l = logs;
  looks(300, "refused for 30 s");
  CHECK(logs == l, "refused: %u log lines in 30 s", logs - l);
  CHECK(f.gpio_on_count == 0, "refused: 5 V on");
  /* Charged elsewhere since (the charge is checked every 5 s). */
  f.percent = 40;
  looks(80, "charged");
  CHECK(f.gpio && typec_state() == TYPEC_SOURCE, "charged: not powered (state %d)",
        typec_state());
  /* Refused, then unplugged: looking again. */
  fresh();
  f.percent = 5;
  f.cc[2] = T_RD;
  looks(20, "low battery sink on CC2");
  f.cc[2] = T_OPEN;
  looks(4, "unplugged");
  CHECK(typec_state() == TYPEC_UNATTACHED, "refused then unplugged: state %d", typec_state());
  /* Refused, then the dock's own supply comes on: a sink, charging. */
  fresh();
  f.percent = 5;
  f.cc[1] = T_RD;
  looks(20, "refused dock");
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(3, "dock supply on");
  CHECK(typec_state() == TYPEC_SINK, "dock supply on: state %d", typec_state());
  /* Not known: as before, powered. */
  fresh();
  f.percent = -1;
  f.cc[1] = T_RD;
  looks(12, "charge not known");
  CHECK(f.gpio, "charge not known: not powered");
}

static void test_flat_while_charging(void)
{
  /* A dock that supplies us, at 3%: a sink, never cut or refused. */
  fresh();
  f.percent = 3;
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(200, "charging at 3%");
  CHECK(typec_state() == TYPEC_SINK && f.gpio_on_count == 0, "charging at 3%%: state %d",
        typec_state());
  f.percent = 0;
  looks(200, "charging at 0%");
  CHECK(typec_state() == TYPEC_SINK, "charging at 0%%: state %d", typec_state());
}

static void test_cut_when_flat(void)
{
  fresh();
  f.percent = 30;
  f.cc[1] = T_RD;
  looks(12, "dock on battery");
  CHECK(f.gpio && typec_power() == TYPEC_POWER_SOURCE, "dock on battery: not powered");
  f.percent = 9;
  looks(60, "at 9%");
  CHECK(f.gpio, "at 9%%: cut too early");
  f.percent = 7;
  looks(60, "at 7%");
  CHECK(!f.gpio && typec_state() == TYPEC_REFUSED, "at 7%%: still powered (state %d)",
        typec_state());
  looks(100, "after the cut");
  CHECK(f.gpio_on_count == 1, "after the cut: powered again (%u)", f.gpio_on_count);
}

static void test_firmware_kept(void)
{
  /* U-Boot powered the dock: Rp on both pins, measure on, 5 V high. */
  fresh();
  f.reg[0x02] = 0xC0;
  f.reg[0x0B] = 0x0F;
  f.reg[0x08] = 0x02;
  f.gpio = true;
  f.cc[1] = T_RD;
  looks(30, "firmware's dock");
  CHECK(f.gpio && f.gpio_off_count == 0, "firmware's dock: power cut (%u)", f.gpio_off_count);
  CHECK(typec_state() == TYPEC_SOURCE, "firmware's dock: state %d", typec_state());
  f.cc[1] = T_OPEN;
  looks(1, "firmware's dock unplugged");
  CHECK(!f.gpio, "firmware's dock unplugged: 5 V still on");
  /* The same at low charge: off. */
  fresh();
  f.reg[0x02] = 0xC0;
  f.reg[0x0B] = 0x0F;
  f.gpio = true;
  f.percent = 3;
  f.cc[1] = T_RD;
  looks(5, "firmware's dock, flat battery");
  CHECK(!f.gpio && typec_state() == TYPEC_REFUSED, "flat: state %d", typec_state());
  /* Firmware's 5 V with nothing there: off as before. */
  fresh();
  f.reg[0x02] = 0xC0;
  f.reg[0x0B] = 0x0F;
  f.gpio = true;
  looks(3, "firmware's 5 V, nothing there");
  CHECK(!f.gpio, "firmware's 5 V, nothing there: still on");
}

static void test_advertised_current(void)
{
  fresh();
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(5, "default Rp charger");
  CHECK(typec_power() == (TYPEC_POWER_SINK | TYPEC_RP_DEFAULT << 8), "default Rp: power &%X",
        typec_power());
  char line[200];
  typec_describe(line, sizeof line);
  CHECK(strstr(line, "default USB power") != NULL, "describe: %s", line);
  /* A 1.5 A Rp read as default one look in four: said once, kept. */
  fresh();
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  f.rp_volts = 0.9;
  looks(5, "1.5 A charger");
  unsigned l = logs;
  for (unsigned i = 0; i < 400; i++) {
    f.rp_volts = i % 4 == 3 ? 0.6 : 0.9;
    looks(1, "noisy 1.5 A");
  }
  CHECK(logs == l, "noisy 1.5 A: %u lines", logs - l);
  CHECK(typec_power() == (TYPEC_POWER_SINK | TYPEC_RP_1A5 << 8), "noisy 1.5 A: power &%X",
        typec_power());
  f.rp_volts = 0.6;
  looks(60, "really default now");
  CHECK(typec_power() == (TYPEC_POWER_SINK | TYPEC_RP_DEFAULT << 8), "now default: &%X",
        typec_power());
}

/* A source's Rp on CC2 alone: the worker's call turns PD on there, and
 * the looks stop switching the measured pin; unplugged, PD off. */
static void test_pd_attach(void)
{
  unsigned writes;

  fresh();
  looks(3, "before the charger");
  f.cc[2] = T_RP;
  f.rp_volts = 0.9;
  f.partner_vbus = true;
  looks(4, "charger");
  CHECK(typec_state() == TYPEC_SINK, "pd: state %d", typec_state());
  CHECK(!usbpd_on(), "pd: on before the worker's call");
  (void)typec_service();
  CHECK(usbpd_on() && usbpd_pin() == 2, "pd: not on CC2 (%d, %u)", usbpd_on(), usbpd_pin());
  CHECK(f.reg[0x03] == (0x20 | 0x04 | 0x02), "pd: Switches1 &%02X", f.reg[0x03]);
  CHECK(f.reg[0x02] == (0x03 | 0x08), "pd: Switches0 &%02X", f.reg[0x02]);
  CHECK(f.reg[0x0B] == 0x0F, "pd: Power &%02X", f.reg[0x0B]);
  CHECK((f.reg[0x06] & 0x20) == 0, "pd: INT_MASK set: &%02X", f.reg[0x06]);
  writes = f.pu_writes;
  looks(10, "pd charging");
  CHECK(f.reg[0x02] == (0x03 | 0x08), "pd: a look moved Switches0: &%02X", f.reg[0x02]);
  CHECK(f.pu_writes == writes && !f.gpio, "pd: Rp or 5 V while a sink");
  CHECK(typec_state() == TYPEC_SINK, "pd: left the sink state: %d", typec_state());
  f.cc[2] = T_OPEN;
  f.partner_vbus = false;
  looks(3, "charger unplugged");
  CHECK(!usbpd_on(), "pd: still on after the unplug");
  CHECK(f.reg[0x03] == 0x20 && (f.reg[0x06] & 0x20) != 0, "pd off: Switches1 &%02X Control0 &%02X",
        f.reg[0x03], f.reg[0x06]);
  CHECK(typec_state() == TYPEC_UNATTACHED, "pd off: state %d", typec_state());
}


/* We power a sink (an unpowered USB-C to HDMI adaptor, 04/12/2026): the
 * worker's call turns PD on there as the source and DFP; the looks then
 * keep the measured pin and Rp on both pins; an open pin is the unplug,
 * at the very next look as before: PD off and our 5 V off. */
static void test_pd_source(void)
{
  fresh();
  looks(3, "before the adaptor");
  f.cc[2] = T_RD;
  looks(10, "adaptor");
  CHECK(typec_state() == TYPEC_SOURCE && f.gpio, "pd source: state %d", typec_state());
  CHECK(!usbpd_on(), "pd source: on before the worker's call");
  (void)typec_service();
  CHECK(usbpd_on() && usbpd_source() && usbpd_pin() == 2, "pd source: not on CC2");
  CHECK(f.reg[0x02] == (0xC0 | 0x08), "pd source: Switches0 &%02X", f.reg[0x02]);
  CHECK((f.reg[0x03] & 0x90) == 0x90, "pd source: Switches1 &%02X", f.reg[0x03]);
  looks(10, "pd source powered");
  CHECK(f.reg[0x02] == (0xC0 | 0x08) && f.gpio && typec_state() == TYPEC_SOURCE,
        "pd source: a look moved Switches0 (&%02X) or dropped 5 V", f.reg[0x02]);
  f.cc[2] = T_OPEN;
  looks(1, "adaptor gone");
  CHECK(!f.gpio && !usbpd_on() && typec_state() == TYPEC_DISCHARGE,
        "pd source: unplug: 5 V %d, PD %d, state %d", f.gpio, usbpd_on(), typec_state());
  looks(3, "after the adaptor");
  CHECK(typec_state() == TYPEC_UNATTACHED, "pd source: after: state %d", typec_state());
}

/* 27/11/2026: a charger unplugged, and the empty port then read an Rd on
 * CC1, and VBUS above 0.84 V while we presented Rp to it, falling again
 * under our Rd: sink, unattached, attach-wait, sink, over 1100 times in an
 * hour.  Modelled as an Rd whose Rp back-feeds VBUS.  Now: one attempt,
 * then quiet, one try a minute, and looking again once it has gone. */
static void test_phantom_flap(void)
{
  unsigned l;

  fresh();
  looks(5, "empty");
  f.cc[1] = T_RD;
  f.backfeed = true;
  looks(100, "phantom: 10 s");
  CHECK(f.attaches <= 1, "phantom: %u attaches in 10 s", f.attaches);
  CHECK(typec_state() == TYPEC_QUIET, "phantom: state %d", typec_state());
  l = logs;
  looks(1200, "phantom: 2 minutes");
  CHECK(f.attaches <= 3, "phantom: %u attaches in 2 min 10 s (a try a minute at most)",
        f.attaches);
  CHECK(f.sinks == 0, "phantom: %u sinks", f.sinks);
  CHECK(logs <= l + 1, "phantom: %u log lines in 2 minutes", logs - l);
  CHECK(f.gpio_on_count == 0, "phantom: 5 V on");
  /* Gone: looking again within 8 s, and a real sink gets 5 V. */
  f.cc[1] = T_OPEN;
  f.backfeed = false;
  looks(80, "phantom gone");
  CHECK(typec_state() == TYPEC_UNATTACHED, "phantom gone: state %d", typec_state());
  f.cc[2] = T_RD;
  looks(15, "a stick after the phantom");
  CHECK(f.gpio && typec_state() == TYPEC_SOURCE, "stick after phantom: state %d",
        typec_state());

  /* A charger plugged in while quiet is taken at once. */
  fresh();
  f.cc[1] = T_RD;
  f.backfeed = true;
  looks(50, "phantom");
  f.backfeed = false;
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(3, "charger while quiet");
  CHECK(typec_state() == TYPEC_SINK, "charger while quiet: state %d", typec_state());
  CHECK(!f.gpio, "charger while quiet: 5 V on");
}

/* The comparator's first read after a change stale, as on the board:
 * an empty port must stay quiet, and a stick and a charger still work. */
static void test_stale_reads(void)
{
  unsigned l;

  fresh();
  f.stale = true;
  looks(5, "stale: start");
  l = logs;
  looks(1200, "stale: 2 minutes empty");
  CHECK(f.attaches == 0 && f.sinks == 0, "stale, empty: %u attaches, %u sinks", f.attaches,
        f.sinks);
  CHECK(logs == l, "stale, empty: %u log lines", logs - l);
  f.cc[2] = T_RD;
  looks(15, "stale: stick");
  CHECK(f.gpio && typec_state() == TYPEC_SOURCE, "stale: stick: state %d", typec_state());
  f.cc[2] = T_OPEN;
  looks(10, "stale: stick out");
  CHECK(!f.gpio && typec_state() == TYPEC_UNATTACHED, "stale: stick out: state %d",
        typec_state());
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  f.source_waits_rd = true;
  looks(30, "stale: charger");
  CHECK(typec_state() == TYPEC_SINK && vbus_volts() > 4.0, "stale: charger: state %d",
        typec_state());
}

/* A source that comes and goes every 300 ms for ever: we stay Rd, take its
 * power when it is there, and do not keep looking for sinks or logging. */
static void test_flapping_source(void)
{
  unsigned l = 0, a = 0;

  fresh();
  looks(5, "empty");
  for (unsigned i = 0; i < 2400; i++) {
    bool on = (i / 3u) % 2u == 0;
    f.cc[1] = on ? T_RP : T_OPEN;
    f.partner_vbus = on;
    if (i == 1200)
      l = logs, a = f.attaches;
    looks(1, "flapping source");
  }
  CHECK(logs == l, "flapping source: %u log lines in the second 2 minutes", logs - l);
  CHECK(f.attaches == a, "flapping source: %u attaches in the second 2 minutes",
        f.attaches - a);
  CHECK(f.gpio_on_count == 0, "flapping source: 5 V on");
  /* It stops, unplugged: looking again. */
  f.cc[1] = T_OPEN;
  f.partner_vbus = false;
  looks(80, "flapping source gone");
  CHECK(typec_state() == TYPEC_UNATTACHED, "flapping source gone: state %d", typec_state());
  /* Plugged in steadily, and unplugged after a minute: an ordinary attach,
   * with nothing remembered. */
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  looks(600, "steady charger");
  CHECK(typec_state() == TYPEC_SINK, "steady charger: state %d", typec_state());
  f.cc[1] = T_OPEN;
  f.partner_vbus = false;
  looks(3, "steady charger unplugged");
  CHECK(typec_state() == TYPEC_UNATTACHED, "steady charger unplugged: state %d", typec_state());
}

/* A charger that gives VBUS only after our Rd for 150 ms, hot-plugged, and
 * the port's VBUS changes counted for the USB module (HAL_BMU 9). */
static void test_hotplug_and_events(void)
{
  unsigned e;

  fresh();
  looks(5, "empty");
  e = typec_power_events();
  f.cc[1] = T_RP;
  f.partner_vbus = true;
  f.source_waits_rd = true;
  looks(30, "charger hot-plugged");
  CHECK(typec_state() == TYPEC_SINK, "hot-plug: state %d", typec_state());
  CHECK(f.attaches == 0, "hot-plug: %u attaches (Rp presented to a charger)", f.attaches);
  CHECK(typec_power_events() == e + 1, "hot-plug: %u events", typec_power_events() - e);
  f.cc[1] = T_OPEN;
  f.partner_vbus = false;
  looks(10, "charger unplugged");
  CHECK(typec_power_events() == e + 2, "unplug: %u events", typec_power_events() - e);
  f.cc[2] = T_RD;
  looks(15, "stick");
  CHECK(f.gpio, "stick: 5 V off");
  CHECK(typec_power_events() == e + 3, "stick: %u events", typec_power_events() - e);
}

/* 07/12/2026, the USB-C to HDMI dock: Rd on CC1 and Ra on CC2.  VCONN goes
 * on CC2 before our 5 V (Rp left on CC1 only), PD starts tVCONNStable
 * later with VCONN kept, and both go at the unplug. */
static void test_vconn(void)
{
  fresh();
  looks(3, "before the dock");
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;
  vconnlog[0] = attachlog[0] = 0;
  looks(12, "dock with Ra");
  CHECK(typec_state() == TYPEC_SOURCE && f.gpio, "vconn: state %d", typec_state());
  CHECK(typec_vconn_on() && (f.reg[0x02] & 0xF0) == (0x40 | 0x20),
        "vconn: not on CC2 with Rp on CC1 alone: Switches0 &%02X", f.reg[0x02]);
  CHECK(strstr(vconnlog, "VCONN on there") && strstr(vconnlog, "above 2.69 V"), "vconn: said %s",
        vconnlog);
  CHECK(strstr(attachlog, "Rd on CC1, Ra on CC2"), "vconn: attach said %s", attachlog);
  /* PD waits tVCONNStable, then comes on with VCONN kept. */
  CHECK(typec_service() > 0 && !usbpd_on(), "vconn: PD on at once after VCONN");
  for (unsigned i = 0; i < 100 && !usbpd_on(); i++)
    (void)typec_service();
  CHECK(usbpd_on() && usbpd_source() && usbpd_pin() == 1, "vconn: PD not on as the source");
  CHECK(f.reg[0x02] == (0x40 | 0x20 | 0x04), "vconn: PD's Switches0 &%02X", f.reg[0x02]);
  looks(10, "dock powered");
  CHECK(f.reg[0x02] == (0x40 | 0x20 | 0x04) && typec_vconn_on(), "vconn: a look moved Switches0 &%02X",
        f.reg[0x02]);
  {
    char line[600];
    typec_describe(line, sizeof line);
    CHECK(strstr(line, "VCONN on CC2") != NULL, "vconn: describe: %s", line);
  }
  /* PD gives up (the partner not PD): VCONN stays while it is attached. */
  usbpd_detach();
  CHECK((f.reg[0x02] & 0xF0) == (0x40 | 0x20) && typec_vconn_on(), "vconn: PD off took VCONN: &%02X",
        f.reg[0x02]);
  looks(5, "dock powered, PD off");
  CHECK((f.reg[0x02] & 0xF0) == (0x40 | 0x20), "vconn: PD off, Switches0 &%02X", f.reg[0x02]);
  /* Unplugged: 5 V and VCONN off at the same look. */
  f.cc[1] = T_OPEN;
  f.cc[2] = T_OPEN;
  looks(1, "dock unplugged");
  CHECK(!f.gpio && !typec_vconn_on() && (f.reg[0x02] & 0x30) == 0,
        "vconn: unplug: 5 V %d VCONN %d Switches0 &%02X", f.gpio, typec_vconn_on(), f.reg[0x02]);
  CHECK(strstr(lastlog, "and VCONN") != NULL, "vconn: unplug said %s", lastlog);
  looks(5, "after the dock");
  CHECK(typec_state() == TYPEC_UNATTACHED, "vconn: after: state %d", typec_state());

  /* Flipped: Rd on CC2, Ra on CC1: VCONN on CC1. */
  fresh();
  f.cc[2] = T_RD;
  f.cc[1] = T_RA;
  looks(12, "flipped dock");
  CHECK(f.gpio && (f.reg[0x02] & 0xF0) == (0x80 | 0x10), "vconn flipped: Switches0 &%02X", f.reg[0x02]);
  for (unsigned i = 0; i < 100 && !usbpd_on(); i++)
    (void)typec_service();
  CHECK(f.reg[0x02] == (0x80 | 0x10 | 0x08), "vconn flipped: PD's Switches0 &%02X", f.reg[0x02]);
  f.cc[2] = T_OPEN;
  looks(1, "flipped dock unplugged");
  CHECK(!f.gpio && !typec_vconn_on(), "vconn flipped: still on after the unplug");

  /* No Ra on the other pin (the earlier adaptor, a stick): no VCONN, PD at once. */
  fresh();
  f.cc[1] = T_RD;
  looks(12, "adaptor without Ra");
  CHECK(f.gpio && !typec_vconn_on() && (f.reg[0x02] & 0x30) == 0, "no Ra: VCONN on (&%02X)",
        f.reg[0x02]);
  CHECK(strstr(attachlog, "Rd on CC1, open on CC2"), "no Ra: attach said %s", attachlog);
  (void)typec_service();
  CHECK(usbpd_on() && f.reg[0x02] == (0xC0 | 0x04), "no Ra: PD's Switches0 &%02X", f.reg[0x02]);
  usbpd_detach();

  /* VCONN not reaching the pin (the VCONN input unpowered): said. */
  fresh();
  f.vconn_dead = true;
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;
  vconnlog[0] = 0;
  looks(12, "dock, VCONN input dead");
  CHECK(strstr(vconnlog, "not reaching the pin") != NULL, "vconn dead: said %s", vconnlog);

  /* The battery falls while powering the dock: VCONN off with the 5 V. */
  fresh();
  f.percent = 30;
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;
  looks(12, "dock on battery");
  CHECK(typec_vconn_on(), "vconn cut: not on");
  f.percent = 7;
  looks(60, "battery low");
  CHECK(!f.gpio && !typec_vconn_on() && (f.reg[0x02] & 0x30) == 0, "vconn cut: Switches0 &%02X",
        f.reg[0x02]);

  /* typec_stop, and the I2C bus failing: VCONN off. */
  fresh();
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;
  looks(12, "dock");
  typec_stop();
  CHECK(!typec_vconn_on() && (f.reg[0x02] & 0x30) == 0, "vconn stop: Switches0 &%02X", f.reg[0x02]);
  fresh();
  f.cc[1] = T_RD;
  f.cc[2] = T_RA;
  looks(12, "dock");
  f.dead = true;
  looks(1, "bus failed");
  CHECK(!typec_vconn_on() && typec_state() == TYPEC_FAULT, "vconn fault: still recorded on");
  f.dead = false;
  looks(60, "bus back");
  CHECK(typec_state() == TYPEC_SOURCE && f.gpio && typec_vconn_on() &&
        (f.reg[0x02] & 0xF0) == (0x40 | 0x20), "vconn: bus back: state %d Switches0 &%02X",
        typec_state(), f.reg[0x02]);

  /* Not the source: VCONN refused. */
  fresh();
  looks(3, "empty");
  CHECK(!typec_vconn(true) && !typec_vconn_on(), "vconn: on while unattached");
  /* Ra on both pins (an audio accessory): never VCONN. */
  fresh();
  f.cc[1] = T_RA;
  f.cc[2] = T_RA;
  looks(30, "Ra on both");
  CHECK(!typec_vconn_on() && (f.reg[0x02] & 0x30) == 0, "Ra on both: VCONN on");
}

int main(void)
{
  test_nothing();
  test_sink();
  test_sink_with_slow_discharge();
  test_charger();
  test_vbus_only();
  test_vbus_half();
  test_source_no_vbus();
  test_try_sink();
  test_accessories();
  test_glitch();
  test_i2c_failure();
  test_absent();
  test_toggle_left_on();
  test_quiet();
  test_stop();
  test_low_battery();
  test_cut_when_flat();
  test_flat_while_charging();
  test_firmware_kept();
  test_advertised_current();
  test_pd_attach();
  test_pd_source();
  test_phantom_flap();
  test_stale_reads();
  test_flapping_source();
  test_hotplug_and_events();
  test_vconn();
  printf("typectest: %u checks, %u failures\n", checks, failures);
  return failures != 0;
}
