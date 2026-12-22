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

/* app.c: !Bluetooth, the Bluetooth icon on the icon bar (Doc.Interface.
 * Bluetooth, "The desktop"), rebuilt on 22/12/2026 to follow !WiFi's
 * redesign closely (Andy: "it looks a lot lot better"; Networking.WiFi
 * c.app, c.panel):
 *
 *   - one icon, made as it was (c.front until 22/12: window -6 at its
 *     priority, Classic's 34 pixel box with "Bluetooth" under it, a status
 *     item in the Modern panel, Wimp_Extend 67, so no name there; the sizes
 *     a6950fa8b settled), its sprite off, on or connected;
 *   - Select opens the panel (h.panel, c.panel), a titled window above the
 *     icon bar under the icon, made as !WiFi's and !PhoneLink's are
 *     (Configure's c.plugin runs the program, c.uikit and c.uipage make the
 *     icons), and starts a scan, as Select did; Menu: Turn Bluetooth off
 *     (or on), Bluetooth settings..., Info, Quit; Adjust nothing;
 *   - Bluetooth settings... (and Configure's Bluetooth entry, which sends
 *     Message_OpenConfigWindow to this task by name, c.openapp) opens the
 *     devices window that was Select's, c.front run as its own task
 *     ("Devices -devices"): every function it had stays there;
 *   - a pairing says how it is going in the device's row, from
 *     Bluetooth_Pending: connecting, the six digits to compare (No, Yes)
 *     or to type, then Paired or why not; a pairing the device asks for
 *     opens the panel, as the pairing dialogue opened;
 *   - a paired device's row has Connect (Bluetooth_Connect) or, connected,
 *     Disconnect (Bluetooth_Disconnect), and says how that is going from
 *     Bluetooth_Connect 1 (22/12/2026): Connecting..., Connected, or
 *     Could not connect: why; Disconnecting..., Disconnected;
 *   - a file dropped on a device is sent to it (Bluetooth_OBEX 2), and a
 *     device coming into use is announced (Notify_Send), as before.
 *
 * It sleeps on Bluetooth_Watch's word (plugin_on_pollword).
 *
 * Bluetooth$Pretend (a test's, never set by anything else): "off",
 * "starting", "failed", "empty", "scanning" or "devices" shows that, with
 * made-up devices for "devices", and nothing done to the radio: Pair and
 * Forget do nothing; Bluetooth$PretendOpen <n> opens device n at once;
 * Bluetooth$PretendStep "connecting", "compare", "type", "paired" or
 * "failed" shows that step of a pairing of the opened device (or of the
 * first device nearby, in a card of its own, if none is opened);
 * Bluetooth$PretendLink "connecting", "connected", "failed",
 * "disconnecting", "disconnected" or "dfailed" shows that step of a
 * connection or disconnection of the opened device; Connect and
 * Disconnect do nothing. */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kernel.h"
#include "stdio.h"
#include "swis.h"

#include "panel.h"
#include "plugin.h"
#include "uipage.h"

#define Bluetooth_State    0x81DC0
#define Bluetooth_Scan     0x81DC1
#define Bluetooth_Devices  0x81DC2
#define Bluetooth_Pair     0x81DC3
#define Bluetooth_Forget   0x81DC4
#define Bluetooth_Confirm  0x81DC5
#define Bluetooth_Pending  0x81DC6
#define Bluetooth_Power    0x81DC8
#define Bluetooth_Watch    0x81DC9
#define Bluetooth_Roles    0x81DCD
#define Bluetooth_Audio    0x81DCE
#define Bluetooth_Connect  0x81DD3
#define Bluetooth_Disconnect 0x81DD4
#define Bluetooth_OBEX     0x81DD0
#define Notify_Send        0x82800

#define WIMP_PRIORITY_RESOURCEFS 0x50000000
#define PRIORITY        (WIMP_PRIORITY_RESOURCEFS - 2)
#define ICON_FLAGS      0x1700310Bu       /* s.ResFiler ic_flags */
#define Message_OpenConfigWindow 0x50D83
#define DEVICES_TASK    "Bluetooth devices"
#define DEVICES_COMMAND "Run <Bluetooth$Dir>.Devices -devices"
#define ID_BAR 1
#define ENTRY 64
#define RAW 24

/* An entry of Bluetooth_Devices or Bluetooth_Scan (Doc.Interface.Bluetooth). */
typedef struct {
  uint8_t addr[6], cod[3], flags, state, kept, battery;
  int8_t  rssi;
  bool    paired_list;                     /* from Devices, not the scan */
  char    name[48];
} raw_t;

/* Entry byte 11: the link as it is. */
enum { ROW_IDLE, ROW_CONNECTING, ROW_PAIRING, ROW_SETTING_UP, ROW_READY, ROW_FAILED, ROW_LOST };

static bp_model_t m;
static long       panel = -1, info_win = -1;
static int32_t    task, bar_icon = -1;
static char       bar_text[16] = "Bluetooth";
static char       bar_valid[16] = "Sbt_off";
static volatile uint32_t *watched;

static raw_t    raw[RAW];
static int      nraw;
static uint8_t  open_addr[6];
static bool     have_open;
/* A pairing started here: its device, and when it ended. */
static bool     ours;
static uint8_t  ours_addr[6];
static time_t   ended_at;
/* A connection or disconnection asked for here: its device, when it ended. */
static bool     link_ours;
static uint8_t  link_addr[6];
static time_t   link_ended;
static char     pretend[16];

static const char *text_of(const char *token) { return plugin_message(token); }

static int text_width(const char *t)
{
  long w = 0;

  if (_swix(Wimp_TextOp, _INR(0, 2) | _OUT(0), 1L, t, 0L, &w) != NULL)
    return 16 * (int)strlen(t);
  return (int)w;
}

static void report(_kernel_oserror *e)
{
  if (e != NULL)
    (void)plugin_report(e->errmess, false);
}

static bool read_var(const char *name, char *out, size_t size)
{
  long n = 0;

  out[0] = 0;
  if (_swix(OS_ReadVarVal, _INR(0, 4) | _OUT(2), name, out, (long)size - 1, 0L, 3L, &n) != NULL || n <= 0)
    return false;
  out[n] = 0;
  while (n > 0 && out[n - 1] == ' ')
    out[--n] = 0;                           /* a *Set from a script may leave a space */
  return n > 0;
}

static bool pretending(void) { return pretend[0] != 0; }

/* The dot between the parts of a detail line, spaced: from the Messages
 * (Dot), which MessageTrans gives in the desktop's alphabet; a literal
 * here is UTF-8 and showed as two characters in Latin-1. */
static const char *dot(void)
{
  static char d[16];

  if (d[0] == 0)
    snprintf(d, sizeof d, " %s ", text_of("Dot"));
  return d;
}

/* --- what a device is ------------------------------------------------------------ */

typedef enum { K_PHONE, K_AUDIO, K_KBD, K_MOUSE, K_COMP, K_GAME, K_DEV } kind_t;

/* By its class of device (Assigned Numbers, Baseband: major 1 computer, 2
 * phone, 4 audio, 5 peripheral, whose minor bits 6 and 7 are keyboard and
 * pointer and low four 1 joystick, 2 gamepad), and the reports seen. */
static kind_t kind_of(const raw_t *r)
{
  unsigned major = r->cod[1] & 0x1Fu, minor = (r->cod[0] >> 2) & 0x0Fu;

  if (major == 5) {
    if (r->cod[0] & 0x40u) return K_KBD;
    if (r->cod[0] & 0x80u) return K_MOUSE;
    if (minor == 1 || minor == 2) return K_GAME;
  }
  if (r->flags & 0x10u) return K_KBD;
  if (r->flags & 0x20u) return K_MOUSE;
  if (major == 2) return K_PHONE;
  if (major == 1) return K_COMP;
  if (major == 4) return K_AUDIO;
  return K_DEV;
}

static const char *const kind_sprite[] = { "phone", "audio", "kbd", "mouse", "comp", "game", "dev" };
static const char *const kind_word[] = { "KPhone", "KAudio", "KKbd", "KMouse", "KComp", "KGame", "KDev" };

static void addr_text(const uint8_t a[6], char *out, size_t n)
{
  snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
}

/* --- reading the module ---------------------------------------------------------- */

static void read_raw(void)
{
  static uint8_t buf[RAW * ENTRY];
  long           paired = 0, found = 0, busy = 0;

  nraw = 0;
  if (_swix(Bluetooth_Devices, _INR(1, 2) | _OUT(0), buf, (long)sizeof buf, &paired) == NULL)
    for (long i = 0; i < paired && nraw < RAW; i++) {
      raw_t *r = &raw[nraw++];
      memset(r, 0, sizeof *r);
      memcpy(r->addr, buf + i * ENTRY, 6);
      memcpy(r->cod, buf + i * ENTRY + 6, 3);
      r->flags = buf[i * ENTRY + 9];
      r->state = buf[i * ENTRY + 11];
      r->kept = buf[i * ENTRY + 12];
      r->battery = buf[i * ENTRY + 13];
      r->paired_list = true;
      snprintf(r->name, sizeof r->name, "%s", (char *)buf + i * ENTRY + 16);
    }
  if (_swix(Bluetooth_Scan, _INR(0, 2) | _OUT(0) | _OUT(3), 1L, buf, (long)sizeof buf, &found, &busy) == NULL)
    for (long i = 0; i < found && nraw < RAW; i++) {
      bool   dup = false;
      raw_t *r;
      for (int k = 0; k < nraw; k++)
        dup = dup || memcmp(raw[k].addr, buf + i * ENTRY, 6) == 0;
      if (dup)
        continue;
      r = &raw[nraw++];
      memset(r, 0, sizeof *r);
      memcpy(r->addr, buf + i * ENTRY, 6);
      memcpy(r->cod, buf + i * ENTRY + 6, 3);
      r->flags = buf[i * ENTRY + 9];
      r->rssi = (int8_t)buf[i * ENTRY + 10];
      r->state = buf[i * ENTRY + 11];
      snprintf(r->name, sizeof r->name, "%s", (char *)buf + i * ENTRY + 16);
    }
  m.scanning = busy != 0;
}

/* Made-up devices for Bluetooth$Pretend "devices" (tests). */
static void pretend_raw(void)
{
  static const struct {
    const char *name;
    uint8_t     cod1, cod0, flags, state, battery;
    bool        paired;
  } fake[] = {
    { "Phone",           2, 0x0C, 0x07, ROW_READY, 0, true },
    { "Headphones",      4, 0x18, 0x07, ROW_READY, 0x80 | 80, true },
    { "Keyboard",        5, 0x40, 0x05, ROW_IDLE, 0, true },
    { "Mouse",           5, 0x80, 0x05, ROW_LOST, 0, true },
    { "Game controller", 5, 0x08, 0x04, ROW_IDLE, 0, false },
    { "Speaker",         4, 0x14, 0x04, ROW_IDLE, 0, false },
    { "Laptop",          1, 0x0C, 0x04, ROW_IDLE, 0, false },
  };

  nraw = 0;
  for (size_t i = 0; i < sizeof fake / sizeof fake[0]; i++) {
    raw_t *r = &raw[nraw++];
    memset(r, 0, sizeof *r);
    r->addr[0] = (uint8_t)(0x10 + i);
    r->addr[5] = 0xAA;
    r->cod[0] = fake[i].cod0;
    r->cod[1] = fake[i].cod1;
    r->flags = fake[i].flags;
    r->state = fake[i].state;
    r->battery = fake[i].battery;
    r->paired_list = fake[i].paired;
    snprintf(r->name, sizeof r->name, "%s", fake[i].name);
  }
}

/* What a connected device is used for, in words: input, audio (with the
 * codec if it is the sink being streamed to), calls, MIDI, serial. */
static void uses_of(const raw_t *r, kind_t k, char *out, size_t size)
{
  long    offers = 0;
  uint8_t sink[6];
  long    codec = 0;
  static const char *const codecs[] = { "", "SBC", "SBC XQ", "LDAC", "aptX", "aptX HD" };

  out[0] = 0;
  if (pretending()) {
    if (k == K_AUDIO)
      snprintf(out, size, "%s%sLDAC", text_of("UAudio"), dot());
    else
      snprintf(out, size, "%s", k == K_PHONE ? text_of("UCalls") : "");
    return;
  }
  if (_swix(Bluetooth_Roles, _IN(0) | _OUT(0), r->addr, &offers) != NULL)
    offers = 0;
  if (k == K_KBD || k == K_MOUSE || k == K_GAME || (r->flags & 0x30u) != 0)
    snprintf(out, size, "%s", text_of("UInput"));
  else if ((offers & 32) != 0 || k == K_AUDIO) {
    if (_swix(Bluetooth_Audio, _INR(0, 1) | _OUT(0), 3L, sink, &codec) == NULL && codec > 0 && codec <= 5 &&
        memcmp(sink, r->addr, 6) == 0)
      snprintf(out, size, "%s%s%s", text_of("UAudio"), dot(), codecs[codec]);
    else
      snprintf(out, size, "%s", text_of("UAudio"));
  } else if ((offers & 4) != 0)
    snprintf(out, size, "%s", text_of("UCalls"));
  else if ((offers & 128) != 0)
    snprintf(out, size, "%s", "MIDI");
  else if ((offers & 16) != 0)
    snprintf(out, size, "%s", text_of("USerial"));
}

static bool connected(const raw_t *r) { return r->paired_list && (r->flags & 2u) != 0; }

/* A device coming into use: a notification (Desktop.Notify), as c.front
 * gave; none at the start, so what is connected already is not announced. */
static void notify_connections(void)
{
  static uint8_t was[RAW][6];
  static int     nwas = -1;
  uint8_t        now[RAW][6];
  int            n = 0;

  if (pretending())
    return;
  for (int i = 0; i < nraw; i++) {
    bool before = false;
    char t[100], b[140];

    if (!connected(&raw[i]))
      continue;
    memcpy(now[n++], raw[i].addr, 6);
    for (int k = 0; k < nwas; k++)
      before = before || memcmp(was[k], raw[i].addr, 6) == 0;
    if (before || nwas < 0)
      continue;
    snprintf(t, sizeof t, text_of("NtConn"), raw[i].name[0] ? raw[i].name : text_of("KDev"));
    snprintf(b, sizeof b, text_of("NtConnB"), raw[i].name[0] ? raw[i].name : text_of("KDev"));
    (void)_swix(Notify_Send, _INR(0, 7), 1L, "Bluetooth", t, b, "bt_conn", -1L, 0L, 0L);
  }
  memcpy(was, now, sizeof now);
  nwas = n;
}

/* --- the model --------------------------------------------------------------------- */

static void add_dev(const raw_t *r, int where)
{
  bp_dev_t *d;
  kind_t    k = kind_of(r);
  char      st[48], use[48];

  if (m.ndevs >= BP_DEVICES)
    return;
  d = &m.devs[m.ndevs++];
  memset(d, 0, sizeof *d);
  memcpy(d->addr, r->addr, 6);
  if (r->name[0] != 0)
    snprintf(d->name, sizeof d->name, "%s", r->name);
  else
    addr_text(r->addr, d->name, sizeof d->name);
  d->where = where;
  d->lost = r->state == ROW_LOST;
  snprintf(d->sprite, sizeof d->sprite, "%s_%s", where == BP_CONNECTED ? "bb" : "bk", kind_sprite[k]);
  if (where == BP_CONNECTED) {
    char bat[24] = "";
    uses_of(r, k, use, sizeof use);
    if (r->battery & 0x80u)
      snprintf(bat, sizeof bat, text_of("Battery"), (unsigned)(r->battery & 0x7Fu));
    snprintf(d->detail, sizeof d->detail, "%s%s%s%s%s", text_of("Connected"), bat[0] ? dot() : "", bat,
             use[0] ? dot() : "", use);
    return;
  }
  st[0] = 0;
  switch (r->state) {
  case ROW_CONNECTING: snprintf(st, sizeof st, "%s", text_of("DConnecting")); break;
  case ROW_PAIRING:    snprintf(st, sizeof st, "%s", text_of("DPairing")); break;
  case ROW_SETTING_UP: snprintf(st, sizeof st, "%s", text_of("DSetting")); break;
  case ROW_FAILED:     snprintf(st, sizeof st, "%s", text_of("DFailed")); break;
  case ROW_LOST:       snprintf(st, sizeof st, "%s", text_of("DLost")); break;
  default:
    if (where == BP_MINE)
      snprintf(st, sizeof st, "%s", text_of((r->kept & 1u) ? "DPairedU" : "DPaired"));
    break;
  }
  snprintf(d->detail, sizeof d->detail, "%s%s%s", text_of(kind_word[k]), st[0] ? dot() : "", st);
}

static const bp_dev_t *dev_by_addr(const uint8_t a[6])
{
  for (int i = 0; i < m.ndevs; i++)
    if (memcmp(m.devs[i].addr, a, 6) == 0)
      return &m.devs[i];
  return NULL;
}

/* How a pairing is going: Bluetooth_Pending (or Bluetooth$PretendStep). */
static void read_pairing(void)
{
  long        kind = 0, number = 0, addr = 0, job = 0;
  const char *reason = NULL;
  char        ps[16];

  m.step = BS_NONE;
  m.why[0] = 0;
  if (pretending()) {
    const bp_dev_t *d = m.open >= 0 ? &m.devs[m.open] : NULL;

    if (!read_var("Bluetooth$PretendStep", ps, sizeof ps))
      return;
    for (int i = 0; d == NULL && i < m.ndevs; i++)
      if (m.devs[i].where == BP_NEARBY)
        d = &m.devs[i];
    if (d == NULL)
      return;
    memcpy(m.target, d->addr, 6);
    snprintf(m.target_name, sizeof m.target_name, "%s", d->name);
    snprintf(m.digits, sizeof m.digits, "%s", "482913");
    m.step = strncmp(ps, "connecting", 10) == 0 ? BS_CONNECTING : strncmp(ps, "compare", 7) == 0 ? BS_COMPARE :
             strncmp(ps, "type", 4) == 0 ? BS_TYPE : strncmp(ps, "paired", 6) == 0 ? BS_PAIRED : BS_FAILED;
    if (m.step == BS_CONNECTING)
      snprintf(m.why, sizeof m.why, "%s", "connecting");
    if (m.step == BS_FAILED)
      snprintf(m.why, sizeof m.why, "%s", "the device did not answer (page timeout)");
    return;
  }
  if (_swix(Bluetooth_Pending, _OUTR(0, 4), &kind, &number, &addr, &job, &reason) != NULL || job == 0)
    return;
  if (addr != 0)
    memcpy(m.target, (const void *)(uintptr_t)addr, 6);
  if (job != 1) {
    /* done or failed: said only for a pairing started here, until its row
     * is closed (Paired: for eight seconds) */
    if (!ours || memcmp(ours_addr, m.target, 6) != 0)
      return;
    if (ended_at == 0)
      ended_at = time(NULL);
  }
  {
    const bp_dev_t *d = dev_by_addr(m.target);
    if (d != NULL)
      snprintf(m.target_name, sizeof m.target_name, "%s", d->name);
    else
      addr_text(m.target, m.target_name, sizeof m.target_name);
  }
  snprintf(m.digits, sizeof m.digits, "%06u", (unsigned)number % 1000000u);
  if (reason != NULL)
    snprintf(m.why, sizeof m.why, "%s", reason);
  if (job == 1)
    m.step = kind == 1 ? BS_COMPARE : kind == 2 || kind == 3 ? BS_TYPE : BS_CONNECTING;
  else
    m.step = job == 2 ? BS_PAIRED : BS_FAILED;
}

/* How a connection or disconnection asked for here is going:
 * Bluetooth_Connect 1 (or Bluetooth$PretendLink). */
static void read_link(void)
{
  long        job = 0, addr = 0, kind = 0;
  const char *why = NULL;
  char        pl[16];

  m.link = BL_NONE;
  m.link_why[0] = 0;
  if (pretending()) {
    if (m.open < 0 || !read_var("Bluetooth$PretendLink", pl, sizeof pl))
      return;
    memcpy(m.link_target, m.devs[m.open].addr, 6);
    m.link = strcmp(pl, "connecting") == 0 ? BL_CONNECTING : strcmp(pl, "connected") == 0 ? BL_CONNECTED :
             strcmp(pl, "disconnecting") == 0 ? BL_DISCONNECTING : strcmp(pl, "disconnected") == 0 ? BL_DISCONNECTED :
             strcmp(pl, "dfailed") == 0 ? BL_DFAILED : BL_FAILED;
    if (m.link == BL_FAILED)
      snprintf(m.link_why, sizeof m.link_why, "%s", "it did not answer: is it switched on and in range?");
    if (m.link == BL_DFAILED)
      snprintf(m.link_why, sizeof m.link_why, "%s", "it did not answer");
    return;
  }
  if (!link_ours ||
      _swix(Bluetooth_Connect, _IN(0) | _OUTR(0, 3), 1L, &job, &addr, &why, &kind) != NULL || job == 0 ||
      addr == 0 || memcmp((const void *)(uintptr_t)addr, link_addr, 6) != 0)
    return;
  memcpy(m.link_target, link_addr, 6);
  if (job != 1 && link_ended == 0)
    link_ended = time(NULL);
  if (why != NULL && job == 3)
    snprintf(m.link_why, sizeof m.link_why, "%s", why);
  if (job == 1)
    m.link = kind ? BL_DISCONNECTING : BL_CONNECTING;
  else if (job == 2)
    m.link = kind ? BL_DISCONNECTED : BL_CONNECTED;
  else
    m.link = kind ? BL_DFAILED : BL_FAILED;
}

static void model(void)
{
  long state = 0, power = 0;

  read_var("Bluetooth$Pretend", pretend, sizeof pretend);
  m.modern = ui_cards();
  m.module = _swix(Bluetooth_State, _OUT(0), &state) == NULL;
  m.state = (int)state;
  m.on = m.module && _swix(Bluetooth_Power, _IN(0) | _OUT(0), -1L, &power) == NULL && power != 0;
  if (m.on && m.state == 0)
    m.state = 1;
  if (pretending()) {
    m.module = true;
    m.on = strcmp(pretend, "off") != 0;
    m.state = strcmp(pretend, "starting") == 0 ? 1 : strcmp(pretend, "failed") == 0 ? 3 : 2;
    m.scanning = strcmp(pretend, "scanning") == 0;
    nraw = 0;
    if (strcmp(pretend, "devices") == 0)
      pretend_raw();
  } else
    read_raw();
  notify_connections();
  m.ndevs = 0;
  for (int pass = 0; pass < 3; pass++)
    for (int i = 0; i < nraw; i++) {
      const raw_t *r = &raw[i];
      int          where = connected(r) ? BP_CONNECTED : r->paired_list ? BP_MINE : BP_NEARBY;
      if (where == pass)
        add_dev(r, where);
    }
  m.open = -1;
  if (have_open)
    for (int i = 0; i < m.ndevs; i++)
      if (memcmp(m.devs[i].addr, open_addr, 6) == 0)
        m.open = i;
  if (m.open < 0)
    have_open = false;
  read_pairing();
  read_link();
}

/* --- the icon bar --------------------------------------------------------------- */

static void put_on_bar(void)
{
  struct {
    int32_t  window;
    int32_t  x0, y0, x1, y1;
    uint32_t flags;
    uint32_t data[3];
  } ic;
  long wide = 34, tall = 34, out = -1;

  /* Classic's size, 34 pixels, as the drives' (c.binicon), not read from
   * the pool, where the Modern theme's layer answers with its own 44 pixel
   * symbol (Andy, 22/12/2026: "bluetooth doesn't look right"); the Modern
   * panel lays status items out itself, whatever the box. */
  snprintf(bar_text, sizeof bar_text, "%s", text_of("Bar"));
  ic.window = -6;
  ic.x0 = 0;
  ic.y0 = -16;
  ic.x1 = (int32_t)wide * 2;
  if ((int32_t)strlen(bar_text) * 16 > ic.x1)
    ic.x1 = (int32_t)strlen(bar_text) * 16;
  ic.y1 = 20 + (int32_t)tall * 2;
  ic.flags = ICON_FLAGS;
  ic.data[0] = (uint32_t)(uintptr_t)bar_text;
  ic.data[1] = (uint32_t)(uintptr_t)bar_valid;
  ic.data[2] = sizeof bar_text;
  if (_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), (long)PRIORITY, &ic, &out) != NULL)
    out = -1;
  bar_icon = (int32_t)out;
  /* A status item in the Modern panel, after Wi-Fi (Wimp_Extend 67,
   * Desktop.Wimp c.panel); Classic ignores it. */
  if (bar_icon >= 0)
    (void)_swix(Wimp_Extend, _INR(0, 2), 67L, out, 20L);
}

static void bar_update(void)
{
  char want[16];
  bool any = false;

  for (int i = 0; i < m.ndevs; i++)
    any = any || m.devs[i].where == BP_CONNECTED;
  snprintf(want, sizeof want, "%s", !m.module || !m.on || m.state != 2 ? "Sbt_off" : any ? "Sbt_conn" : "Sbt_on");
  if (bar_icon < 0) {
    snprintf(bar_valid, sizeof bar_valid, "%s", want);
    put_on_bar();
    return;
  }
  if (strcmp(want, bar_valid) != 0) {
    int32_t d[4] = { -2, bar_icon, 0, 0 };
    snprintf(bar_valid, sizeof bar_valid, "%s", want);
    (void)_swix(Wimp_SetIconState, _IN(1), d);
  }
}

/* --- the devices window (Bluetooth settings) ------------------------------------ */

static long find_task(const char *name)
{
  static uint8_t entries[48 * 64];
  long           index = 0, at = 0, left = 0;

  do {
    if (_swix(TaskManager_EnumerateTasks, _INR(0, 2) | _OUTR(0, 2), index, entries, (long)sizeof entries, &index,
              &at, &left) != NULL)
      return -1;
    for (size_t i = 0; i + 48 <= sizeof entries - (size_t)left; i += 48) {
      int32_t handle;
      memcpy(&handle, entries + i, sizeof handle);
      if (strncmp((const char *)(entries + i + 16), name, 31) == 0)
        return handle;
    }
  } while (index >= 0);
  return -1;
}

static void open_settings(void)
{
  long h = find_task(DEVICES_TASK);

  if (h >= 0) {
    uint32_t message[5] = { 20, 0, 0, 0, Message_OpenConfigWindow };
    (void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, message, h);
  } else
    report(_swix(Wimp_StartTask, _IN(0), DEVICES_COMMAND));
}

/* --- the panel ------------------------------------------------------------------------ */

static bool panel_open(void)
{
  int32_t b[9] = { (int32_t)panel };

  return panel >= 0 && _swix(Wimp_GetWindowState, _IN(1), b) == NULL && (b[8] & (1 << 16)) != 0;
}

static void refresh(void)
{
  model();
  bar_update();
  if (panel_open())
    up_show(false);
}

static void scan(void)
{
  if (pretending() || !m.on || m.state != 2)
    return;
  report(_swix(Bluetooth_Scan, _INR(0, 1), 0L, 10L));
}

/* Above the icon bar, under the icon (!WiFi's). */
static void open_panel(int32_t x)
{
  int32_t s[9];
  long    sw = 0, xe = 1, h;
  int32_t info[24];
  char    n[8];

  if (read_var("Bluetooth$PretendOpen", n, sizeof n)) {
    model();
    if (atoi(n) >= 0 && atoi(n) < m.ndevs) {
      memcpy(open_addr, m.devs[atoi(n)].addr, 6);
      have_open = true;
    }
  }
  model();
  up_show(true);
  s[0] = (int32_t)panel;
  if (_swix(Wimp_GetWindowState, _IN(1), s) != NULL)
    return;
  info[0] = (int32_t)panel;
  h = 800;
  if (_swix(Wimp_GetWindowInfo, _IN(1), (int32_t)((uintptr_t)info | 1)) == NULL)
    h = info[14] - info[12];
  if (!panel_open()) {
    (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 11L, &sw);
    (void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 4L, &xe);
    sw = (sw + 1) << xe;
    s[1] = x - BP_WIDTH / 2;
    if (s[1] + BP_WIDTH > sw - 16)
      s[1] = (int32_t)sw - 16 - BP_WIDTH;
    if (s[1] < 16)
      s[1] = 16;
    s[3] = s[1] + BP_WIDTH;
    s[2] = 160;
    s[4] = s[2] + (int32_t)h;
    s[5] = 0;
    s[6] = 0;
  }
  s[7] = -1;
  /* as an Open_Window_Request to this task, so that c.plugin opens it */
  (void)_swix(Wimp_SendMessage, _INR(0, 2), 2L, s, (long)panel);
}

static int32_t bar_x(void)
{
  int32_t st[10] = { -2, bar_icon };
  int32_t ptr[5];

  if (bar_icon >= 0 && _swix(Wimp_GetIconState, _IN(1), st) == NULL && st[4] > st[2]) {
    int32_t w[9] = { -2 };
    if (_swix(Wimp_GetWindowState, _IN(1), w) == NULL)
      return w[1] - w[5] + (st[2] + st[4]) / 2;
  }
  (void)_swix(Wimp_GetPointerInfo, _IN(1), ptr);
  return ptr[0];
}

static void close_row(void)
{
  have_open = false;
  m.open = -1;
  if (ours && ended_at != 0)
    ours = false;
  if (link_ours && link_ended != 0)
    link_ours = false;
}

static void open_row(int i)
{
  if (i == m.open) {
    close_row();
  } else {
    close_row();
    memcpy(open_addr, m.devs[i].addr, 6);
    have_open = true;
  }
  refresh();
}

static void pair(void)
{
  const bp_dev_t *d;

  if (m.open < 0)
    return;
  d = &m.devs[m.open];
  if (pretending())
    return;
  ours = true;
  ended_at = 0;
  memcpy(ours_addr, d->addr, 6);
  report(_swix(Bluetooth_Pair, _IN(0), d->addr));
}

/* Connect or Disconnect the opened paired device (Bluetooth_Connect,
 * Bluetooth_Disconnect: the module's worker does it; Bluetooth_Watch's
 * word says how it goes). */
static void link_device(bool on)
{
  const bp_dev_t *d;

  if (m.open < 0 || m.devs[m.open].where == BP_NEARBY)
    return;
  d = &m.devs[m.open];
  if (pretending())
    return;
  link_ours = true;
  link_ended = 0;
  memcpy(link_addr, d->addr, 6);
  report(on ? _swix(Bluetooth_Connect, _INR(0, 1), 0L, d->addr) : _swix(Bluetooth_Disconnect, _INR(0, 1), 0L, d->addr));
}

static void forget(void)
{
  if (m.open < 0 || m.devs[m.open].where == BP_NEARBY)
    return;
  if (!pretending())
    (void)_swix(Bluetooth_Forget, _IN(0), m.devs[m.open].addr);
  close_row();
}

/* --- the menu ------------------------------------------------------------------------- */

static void bar_menu(void)
{
  static const char *items[4];
  static char        a[40], b[40], c[16], d[16];

  snprintf(a, sizeof a, "%s", text_of(m.on ? "MOff" : "MOn"));
  snprintf(b, sizeof b, "%s", text_of("MSettings"));
  snprintf(c, sizeof c, "%s", text_of("MInfo"));
  snprintf(d, sizeof d, "%s", text_of("MQuit"));
  items[0] = a;
  items[1] = b;
  items[2] = c;
  items[3] = d;
  plugin_iconbar_menu_full(ID_BAR, text_of("MenuTitle"), items, 4, 2, info_win, 0, 1u << 1);
}

static void power(void)
{
  if (!pretending())
    report(_swix(Bluetooth_Power, _IN(0), m.on ? 0L : 1L));
  refresh();
}

static void chosen(long window, int id, int item)
{
  (void)window;
  if (id != ID_BAR)
    return;
  switch (item) {
  case 0: power(); break;
  case 1: open_settings(); break;
  case 3: {
    int32_t q[5] = { 20, 0, 0, 0, 0 };
    (void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, q, (long)task);
    break;
  }
  default: break;
  }
}

/* --- clicks, drops, messages ----------------------------------------------------------- */

static bool click(long window, long icon, long buttons)
{
  int index = 0, role;

  if (window == -2) {
    if (icon != bar_icon)
      return false;
    if (buttons & 4) {
      int32_t ptr[5];
      (void)_swix(Wimp_GetPointerInfo, _IN(1), ptr);
      open_panel(ptr[0]);                   /* Select: the panel, and a scan */
      scan();
    } else if (buttons & 2) {
      model();
      bar_menu();                           /* Menu: the menu; Adjust: nothing */
    }
    return false;
  }
  if (buttons & 2 || window != panel)
    return false;
  role = icon == PLUGIN_RETURN ? (m.open >= 0 && m.devs[m.open].where == BP_MINE && !m.devs[m.open].lost
                                     ? BR_CONNECT : BR_PAIR)
                                : up_find(window, icon, &index);
  switch (role) {
  case BR_ON:       power(); return false;
  case BR_ROW:
    /* click type 10: only the click (buttons * 256) opens or closes it */
    if ((buttons & 0x500) != 0 && index >= 0 && index < m.ndevs)
      open_row(index);
    return false;
  case BR_CANCEL:
    if (m.step == BS_CONNECTING || m.step == BS_COMPARE || m.step == BS_TYPE)
      (void)_swix(Bluetooth_Confirm, _IN(0), 3L);
    close_row();
    break;
  case BR_PAIR:     pair(); break;
  case BR_FORGET:   forget(); break;
  case BR_CONNECT:  link_device(true); break;
  case BR_DISCONNECT: link_device(false); break;
  case BR_YES:      (void)_swix(Bluetooth_Confirm, _IN(0), 1L); break;
  case BR_NO:       (void)_swix(Bluetooth_Confirm, _IN(0), 0L); break;
  case BR_SCAN:     scan(); break;
  case BR_SETTINGS: open_settings(); return false;
  default:          return false;
  }
  refresh();
  return false;
}

/* A file dropped on a device: sent by Object Push (Bluetooth_OBEX 2, the
 * module's worker sends it; c.plugin has acknowledged it, the file read,
 * not taken away), as c.front sent one dropped on its row. */
static void dropped(long window, long icon, const char *name)
{
  int  index = -1;
  long type = 0;

  if (window != panel || up_find(window, icon, &index) != BR_ROW || index < 0 || index >= m.ndevs)
    return;
  if (_swix(OS_File, _INR(0, 1) | _OUT(0), 17L, name, &type) == NULL && type != 1)
    return;                                 /* a directory or application: not sent */
  if (!pretending())
    report(_swix(Bluetooth_OBEX, _INR(0, 2), 2L, m.devs[index].addr, name));
}

static bool message(long reason, int32_t *block)
{
  (void)reason;
  if (block[4] == Message_OpenConfigWindow) {
    open_settings();                        /* Configure's Bluetooth entry: the devices window */
    return true;
  }
  return false;
}

static void changed(void)
{
  bp_step_t was = m.step;

  if (watched != NULL)
    (void)__atomic_exchange_n((uint32_t *)watched, 0u, __ATOMIC_ACQ_REL);
  refresh();
  /* something asked of the person (the digits): the panel shows it, as
   * the pairing dialogue was opened */
  if ((m.step == BS_COMPARE || m.step == BS_TYPE) && was != m.step && !panel_open())
    open_panel(bar_x());
}

static void idle(void)
{
  static time_t at;
  time_t        now = time(NULL);
  bool          busy = m.scanning || m.step != BS_NONE || m.link != BL_NONE || pretending();

  if (busy || now - at >= 10) {
    at = now;
    refresh();
  }
  if (m.step == BS_PAIRED && ended_at != 0 && now - ended_at > 8) {
    ours = false;
    close_row();
    refresh();
  }
  if ((m.link == BL_CONNECTED || m.link == BL_DISCONNECTED) && link_ended != 0 && now - link_ended > 8) {
    link_ours = false;
    refresh();
  }
}

static const char *help(long window, long icon)
{
  int index = 0;

  if (window == -2)
    return text_of("HPBar");
  if (window == panel)
    switch (up_find(window, icon, &index)) {
    case BR_ON:       return text_of("HPOn");
    case BR_ROW:      return text_of("HPRow");
    case BR_PAIR:     return text_of("HPPair");
    case BR_FORGET:   return text_of("HPForget");
    case BR_CONNECT:  return text_of("HPConnect");
    case BR_DISCONNECT: return text_of("HPDisconnect");
    case BR_YES:      return text_of("HPYes");
    case BR_NO:       return text_of("HPNo");
    case BR_CANCEL:   return text_of("HPCancel");
    case BR_SCAN:     return text_of("HPScan");
    case BR_SETTINGS: return text_of("HPSettings");
    default:          return text_of("HPPanel");
    }
  return NULL;
}

static int layout(void) { bp_msg = text_of; bp_width = text_width; return bp_layout(&m); }

static void fill(long window)
{
  static up_page_t page = { BP_WIDTH, BP_WIDTH, NULL, layout, NULL, true };
  long t = 0, word = 0;

  if (_swix(Wimp_ReadSysInfo, _IN(0) | _OUT(0), 5L, &t) == NULL)
    task = (int32_t)t;
  panel = window;
  info_win = plugin_window("ProgInfo");
  m.open = -1;
  model();
  up_start(&page, window);
  if (_swix(Bluetooth_Watch, _INR(0, 1) | _OUT(0), 0L, (long)task, &word) == NULL && word != 0) {
    watched = (volatile uint32_t *)(uintptr_t)word;
    plugin_on_pollword(watched, changed);
  }
  bar_update();
}

static bool quitting(bool forced)
{
  (void)forced;
  (void)_swix(Bluetooth_Watch, _INR(0, 1), 1L, (long)task);
  return true;
}

int main(int argc, char *argv[])
{
  static const plugin_t p = { "Bluetooth", "Panel", fill, click, dropped, chosen, NULL, NULL };

  plugin_start_hidden();
  plugin_close_hides();
  plugin_on_help(help);
  plugin_on_quit(quitting);
  plugin_on_idle(idle);
  plugin_on_message(message);
  plugin_idle_period(25);
  plugin_run(&p, "Bluetooth$Dir", argc, argv);
}
