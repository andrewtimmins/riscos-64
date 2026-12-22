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
/* netshots.c: the Network page's sections (c.netlayout) laid out on this
 * computer from a machine like Andy's of 21/11/2026 (ej0 wired by DHCP
 * from 192.168.0.254, wl0 joined to a 5 GHz network, the loopback), the
 * page's own Messages, and written as icon lists work/shots/<name>.txt
 * that test.netrender draws to PNG files to be looked at.  It also
 * checks what can be checked without eyes: every icon inside the window,
 * none overlapping another of the same row's kind, and every message
 * token found; the link speeds shown (2.5 Gb/s shown as 1000 Mb/s,
 * 27/11/2026) and what Cancel puts back (c.netmodel: it closed nothing
 * and left an unconfigured adapter as edited, 27/11/2026). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "inetstat.h"
#include "netpage.h"

/* The Modern style's cards (CARDS=1 in the environment), as c.uipage
 * makes them (c.netlayout asks since 970e7baa; as pageshots.c). */
bool ui_cards(void)
{
  const char *c = getenv("CARDS");

  return c != NULL && c[0] == '1';
}

static FILE *out;
static int   failed, checks, icons;
static char  messages[64 * 1024];
static char  texts[64 * 1024];               /* every icon's text in the last layout */
static size_t ntexts;
static char  sprites[16 * 1024];             /* every sprite icon's name in it */
static size_t nsprites;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

const char *ns_msg(const char *token)
{
  static char ring[16][256];
  static int  next;
  char        want[80];
  const char *p;

  snprintf(want, sizeof want, "\n%s:", token);
  p = strstr(messages, want);
  if (p == NULL) {
    printf("FAIL no message %s\n", token);
    failed++;
    return token;
  }
  p += strlen(want);
  next = (next + 1) % 16;
  snprintf(ring[next], sizeof ring[next], "%.*s", (int)strcspn(p, "\n"), p);
  return ring[next];
}

void ui_icon(ui_kind_t kind, int x0, int y0, int x1, int y1, const char *text, unsigned fg,
             unsigned bg, bool on, bool shaded, unsigned room, const char *extra, int role, int index)
{
  (void)room;
  (void)role;
  (void)index;
  icons++;
  checks++;
  if (x0 < 0 || x1 > NS_WIDTH || y1 > 0 || x1 <= x0 || y1 <= y0) {
    printf("FAIL icon outside the window or empty: %d %d %d %d [%s]\n", x0, y0, x1, y1, text);
    failed++;
  }
  if (text != NULL && ntexts + strlen(text) + 2 < sizeof texts)
    ntexts += (size_t)sprintf(texts + ntexts, "%s\n", text);
  if (kind == UI_SPRITE && extra != NULL && nsprites + strlen(extra) + 2 < sizeof sprites)
    nsprites += (size_t)sprintf(sprites + nsprites, "\n%s\n", extra);
  if (out == NULL)
    return;
  fprintf(out, "%d %d %d %d %d %u %u %d %d|%s|%s\n", (int)kind, x0, y0, x1, y1, fg, bg, on ? 1 : 0,
          shaded ? 1 : 0, text, extra != NULL ? extra : "");
}

void ui_target(int which)
{
  (void)which;                                 /* the toolbar is drawn over the window's top */
}

static void shot(const ns_model_t *m, const char *name)
{
  char path[256];
  int  h;

  snprintf(path, sizeof path, "work/shots/%s.txt", name);
  out = fopen(path, "w");
  if (out == NULL) {
    printf("FAIL cannot write %s\n", path);
    failed++;
    return;
  }
  icons = 0;
  ntexts = 0;
  texts[0] = 0;
  nsprites = 0;
  sprites[0] = 0;
  ns_toolbar(m);
  h = ns_layout(m);
  fprintf(out, "# %d\n", h);
  fclose(out);
  CHECK(h > 0 && h < 4000);
  CHECK(icons > 10 && icons < 500);                  /* plugin.c: DYNAMIC_ICONS 512 */
  printf("netshots: %s: %d icons, %d high\n", name, icons, h);
}

static uint32_t ip(unsigned a, unsigned b, unsigned c, unsigned d)
{
  return (uint32_t)a << 24 | (uint32_t)b << 16 | (uint32_t)c << 8 | d;
}

static void machine(ns_model_t *m)
{
  ns_adapter_t *e, *w, *l;

  memset(m, 0, sizeof *m);
  m->admin = true;
  m->now = 1795251720;                               /* 21/11/2026 09:02 */
  m->nifs = 3;
  e = &m->ifs[0];
  strcpy(e->unit, "ej0");
  strcpy(e->driver, "EtherUSB 0: Ethernet over USB");
  e->present = e->up = e->link_known = e->link = e->full_duplex = true;
  e->speed = 100;
  e->metric = 100;
  e->addr = ip(192, 168, 0, 76);
  e->mask = ip(255, 255, 255, 0);
  e->bcast = ip(192, 168, 0, 255);
  memcpy(e->mac, "\xb8\x27\xeb\x9a\x10\x44", 6);
  e->mtu = 1500;
  e->rx_bytes = 1600000000ull;
  e->rx_packets = 1204551;
  e->tx_bytes = 98000000ull;
  e->tx_packets = 804112;
  e->dhcp_known = true;
  e->dhcp_state = 3;
  e->dhcp_flags = 1 | 4 | 8 | 16 | 64;
  e->router = ip(192, 168, 0, 254);
  e->server = ip(192, 168, 0, 254);
  e->dns[0] = ip(192, 168, 0, 254);
  e->ndns = 1;
  e->lease = 86400;
  e->t1 = 43200;
  e->age = 8040;
  e->route = true;
  e->remote = true;
  e->configured = true;
  strcpy(e->cfg.unit, "ej0");
  strcpy(e->cfg.name, "Ethernet over USB");
  e->cfg.enabled = e->cfg.dhcp = true;

  w = &m->ifs[1];
  strcpy(w->unit, "wl0");
  strcpy(w->driver, "WiFi 0: Motherboard Wi-Fi");
  w->present = w->up = w->wireless = true;
  w->metric = 600;
  w->addr = ip(192, 168, 1, 62);
  w->mask = ip(255, 255, 255, 0);
  memcpy(w->mac, "\xb8\x27\xeb\x12\x34\x56", 6);
  w->mtu = 1500;
  w->dhcp_known = true;
  w->dhcp_state = 3;
  w->dhcp_flags = 2 | 4 | 8 | 16;
  w->router = ip(192, 168, 1, 1);
  w->dns[0] = ip(192, 168, 1, 1);
  w->ndns = 1;
  w->configured = true;
  strcpy(w->cfg.unit, "wl0");
  strcpy(w->cfg.name, "Wi-Fi");
  w->cfg.enabled = w->cfg.dhcp = true;

  l = &m->ifs[2];
  strcpy(l->unit, "lo0");
  l->present = l->up = l->loopback = true;
  l->addr = ip(127, 0, 0, 1);
  l->mask = ip(255, 0, 0, 0);
  l->mtu = 1536;

  m->selected = 0;
  m->wifi_module = m->wifi_on = true;
  m->wifi_state = 2;
  strcpy(m->wifi_ssid, "Timmins-5G");
  m->wifi_rssi = -48;
  m->wifi_channel = 36;
  m->wifi_rate = 720;
  m->nnets = 4;
  m->nets[0] = (ns_net_t){ "Timmins-5G", -48, 36, "WPA2", false, true, true, true, true };
  m->nets[1] = (ns_net_t){ "Timmins", -60, 6, "WPA2", false, true, false, false, true };
  m->nets[2] = (ns_net_t){ "BTWi-fi", -70, 11, "Open", true, false, false, false, true };
  m->nets[3] = (ns_net_t){ "Neighbour-2G", -82, 1, "WPA2", false, false, false, false, true };
  m->net_selected = -1;
  m->nknown = 2;
  m->known[0] = (ns_known_t){ "Timmins-5G", 1000, 1, "andy" };
  m->known[1] = (ns_known_t){ "Timmins", 0, 1, "root" };
  m->known_selected = -1;
  m->autojoin = true;

  m->nroutes = 6;
  m->routes[0] = (ns_route_t){ 0, 0, ip(192, 168, 0, 254), "ej0", 100, 3, NS_FROM_DHCP, false };
  m->routes[1] = (ns_route_t){ ip(192, 168, 0, 0), ip(255, 255, 255, 0), 0, "ej0", 100, 1, NS_FROM_NETWORK, false };
  m->routes[2] = (ns_route_t){ ip(192, 168, 1, 0), ip(255, 255, 255, 0), 0, "wl0", 600, 1, NS_FROM_NETWORK, false };
  m->routes[3] = (ns_route_t){ ip(10, 8, 0, 0), ip(255, 255, 0, 0), ip(192, 168, 0, 10), "ej0", 100, 3, NS_FROM_SAVED, false };
  m->routes[4] = (ns_route_t){ ip(172, 16, 5, 0), ip(255, 255, 255, 0), ip(192, 168, 0, 20), "ej0", 100, 3, NS_FROM_FILE, false };
  m->routes[5] = (ns_route_t){ ip(127, 0, 0, 0), ip(255, 0, 0, 0), 0, "lo0", 0, 1, NS_FROM_LOOPBACK, false };
  m->route_selected = 3;
  m->add_keep = true;

  strcpy(m->startup.hostname, "riscos64");
  strcpy(m->startup.domain, "home");
  strcpy(m->startup.search, "home lan");
  strcpy(m->startup.servers, "1.1.1.1 9.9.9.9");
  strcpy(m->delay, "5");
  strcpy(m->retries, "2");
  strcpy(m->servers_now, "192.168.0.254 (ej0, DHCP), 192.168.1.1 (wl0, DHCP)");
  m->server_selected = -1;
  nf_hosts_read("# Hosts\n127.0.0.1        localhost\n192.168.0.10     nas nas.home\n", &m->hosts);
  m->host_selected = -1;
  m->status_if = 0;
  strcpy(m->ping_to, "192.168.0.254");
  strcpy(m->lookup_name, "www.riscosopen.org");
  m->nresults = 2;
  strcpy(m->result[0], "192.168.0.254: 4 sent, 4 replies, 0.6 / 0.8 / 1.3 ms");
  strcpy(m->result[1], "www.riscosopen.org = 151.101.2.133 (192.168.0.254, 31 ms)");

  /* IPv6 (Doc.Plans.IPv6): on, privacy addresses on; ej0 with its
   * link-local, a ULA prefix from the host's router advertisement (as
   * tipv6 tests with), a temporary and an old deprecated temporary one;
   * wl0 link-local still in DAD. */
  m->ip6_known = m->ip6_on = m->ip6_temp = m->ip6_cfg_on = m->ip6_cfg_temp = true;
  m->naddr6 = 5;
  m->addr6[0] = (ns_addr6_t){ { 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0xba, 0x27, 0xeb, 0xff, 0xfe, 0x9a, 0x10, 0x44 },
                              "ej0", 64, ADDR6_SCOPE_LINK, 0, 0xFFFFFFFFu, 0xFFFFFFFFu };
  m->addr6[1] = (ns_addr6_t){ { 0xfd, 0x64, 0x12, 0x34, 0x56, 0x78, 0, 1, 0xba, 0x27, 0xeb, 0xff, 0xfe, 0x9a, 0x10, 0x44 },
                              "ej0", 64, ADDR6_SCOPE_GLOBAL, ADDR6_AUTOCONF, 2591940u, 604740u };
  m->addr6[2] = (ns_addr6_t){ { 0xfd, 0x64, 0x12, 0x34, 0x56, 0x78, 0, 1, 0x7f, 0x3a, 0x91, 0xc2, 0x4b, 0x1e, 0x22, 0xd0 },
                              "ej0", 64, ADDR6_SCOPE_GLOBAL, ADDR6_AUTOCONF | ADDR6_TEMPORARY, 172000u, 85600u };
  m->addr6[3] = (ns_addr6_t){ { 0xfd, 0x64, 0x12, 0x34, 0x56, 0x78, 0, 1, 0x1c, 0x05, 0xe2, 0x6b, 0x90, 0x3d, 0x71, 0xa8 },
                              "ej0", 64, ADDR6_SCOPE_GLOBAL, ADDR6_AUTOCONF | ADDR6_TEMPORARY | ADDR6_DEPRECATED, 86000u, 0u };
  m->addr6[4] = (ns_addr6_t){ { 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0xba, 0x27, 0xeb, 0xff, 0xfe, 0x12, 0x34, 0x56 },
                              "wl0", 64, ADDR6_SCOPE_LINK, ADDR6_TENTATIVE, 0xFFFFFFFFu, 0xFFFFFFFFu };
}

/* The last layout showed an icon whose text has want in it. */
static bool showed(const char *want)
{
  return strstr(texts, want) != NULL;
}

/* The last layout plotted the sprite called name. */
static bool sprite_shown(const char *name)
{
  char want[40];

  snprintf(want, sizeof want, "\n%s\n", name);
  return strstr(sprites, want) != NULL;
}

static void laid_out(const ns_model_t *m)
{
  icons = 0;
  ntexts = 0;
  texts[0] = 0;
  nsprites = 0;
  sprites[0] = 0;
  out = NULL;
  (void)ns_layout(m);
}

/* Every wired speed the drivers give (c.ether through INETCTL_LINKS, the
 * Pinebook's RTL8156 at 2.5 Gb/s, the Pi 3B+'s LAN7515 at 1000, the Pi
 * 3B's LAN9514 at 100), and Wi-Fi's rate (WiFi_Status, 100 kb/s). */
static void speeds(void)
{
  static const struct { unsigned mbps; bool full; const char *state, *hw; } wired[] = {
    { 2500,  false, "Connected, 2500 Mb/s",              "Speed 2500 Mb/s" },
    { 5000,  false, "Connected, 5000 Mb/s",              "Speed 5000 Mb/s" },
    { 10000, true,  "Connected, 10000 Mb/s full duplex", "Speed 10000 Mb/s" },
    { 1000,  true,  "Connected, 1000 Mb/s full duplex",  "Speed 1000 Mb/s" },
    { 100,   true,  "Connected, 100 Mb/s full duplex",   "Speed 100 Mb/s" },
    { 10,    false, "Connected, 10 Mb/s",                "Speed 10 Mb/s" },
  };
  ns_model_t m;
  char       t[160];

  for (size_t i = 0; i < sizeof wired / sizeof wired[0]; i++) {
    machine(&m);
    m.ifs[0].speed = wired[i].mbps;
    m.ifs[0].full_duplex = wired[i].full;
    ns_state_text(&m, &m.ifs[0], t, sizeof t);
    checks++;
    if (strcmp(t, wired[i].state) != 0) {
      printf("FAIL %u Mb/s: state \"%s\", not \"%s\"\n", wired[i].mbps, t, wired[i].state);
      failed++;
    }
    laid_out(&m);
    checks++;
    if (!showed(wired[i].hw) || !showed(wired[i].state)) {
      printf("FAIL %u Mb/s: the adapters section shows no \"%s\" or \"%s\"\n", wired[i].mbps,
             wired[i].hw, wired[i].state);
      failed++;
    }
  }
  machine(&m);
  m.ifs[0].speed = 0;
  ns_state_text(&m, &m.ifs[0], t, sizeof t);
  CHECK(strcmp(t, "Connected") == 0);
  /* Wi-Fi: 72.2 Mb/s, on the adapter's line and the Wi-Fi section's. */
  m.wifi_rate = 722;
  m.selected = 1;
  laid_out(&m);
  CHECK(showed("Speed 72.2 Mb/s"));
  m.section = NS_WIFI;
  laid_out(&m);
  CHECK(showed(", 72.2 Mb/s"));
  m.wifi_rate = 8667;                                /* 802.11ac 2x2 80 MHz */
  laid_out(&m);
  CHECK(showed(", 866.7 Mb/s"));
}

/* Bluetooth (18/12/2026, Andy: bt0 was shown as "Wi-Fi"): a phone's
 * tethering, bt0, is wireless (ranked after a wired adapter) but is not
 * Wi-Fi: its kind, its sprite, its state and its speed are its own, and
 * Wi-Fi's state (off, not joined) is not shown for it. */
static void bluetooth(void)
{
  ns_model_t    m;
  ns_adapter_t *b;
  char          t[160];

  machine(&m);
  b = &m.ifs[2];
  memset(b, 0, sizeof *b);
  strcpy(b->unit, "bt0");
  strcpy(b->driver, "Bluetooth: Bluetooth PAN (tethering)");
  b->present = b->up = b->wireless = b->bluetooth = true;
  b->link_known = b->link = true;
  b->addr = ip(172, 20, 10, 2);
  b->mask = ip(255, 255, 255, 240);
  memcpy(b->mac, "\xb8\x27\xeb\x77\x88\x99", 6);
  b->mtu = 1500;
  b->dhcp_known = true;
  b->dhcp_state = 3;
  b->configured = true;
  strcpy(b->cfg.unit, "bt0");
  b->cfg.enabled = b->cfg.dhcp = true;
  m.selected = 2;
  m.wifi_rate = 722;
  CHECK(strcmp(ns_kind(b), "Bluetooth") == 0);
  CHECK(strcmp(ns_kind(&m.ifs[1]), "Wi-Fi") == 0);
  ns_state_text(&m, b, t, sizeof t);
  CHECK(strcmp(t, "Connected") == 0);
  shot(&m, "adapters-bluetooth");
  CHECK(sprite_shown("ns_bt"));
  CHECK(sprite_shown("ns_wifi"));                    /* wl0 still Wi-Fi */
  laid_out(&m);
  CHECK(showed("Bluetooth"));
  CHECK(!showed("Speed 72.2 Mb/s"));                /* Wi-Fi's rate is not bt0's */
  /* Wi-Fi off: wl0 says so, bt0 does not. */
  m.wifi_on = false;
  m.wifi_state = 0;
  ns_state_text(&m, b, t, sizeof t);
  CHECK(strcmp(t, "Connected") == 0);
  ns_state_text(&m, &m.ifs[1], t, sizeof t);
  CHECK(strcmp(t, "Off") == 0);
  /* The phone gone. */
  b->link = false;
  b->addr = 0;
  ns_state_text(&m, b, t, sizeof t);
  CHECK(strcmp(t, "Not connected") == 0);
  shot(&m, "adapters-bluetooth-down");
  CHECK(sprite_shown("ns_btx") && !sprite_shown("ns_bt"));
}

/* Cancel (c.netmodel): everything edited put back as the files have it,
 * and the page closed by Select, left open by Adjust. */
static void cancel(void)
{
  ns_model_t   m;
  nf_startup_t saved;
  nf_hosts_t   hosts;
  ns_adapter_t *n;

  machine(&m);
  memset(&saved, 0, sizeof saved);
  saved = m.startup;
  saved.nifs = 2;
  saved.ifs[0] = m.ifs[0].cfg;
  saved.ifs[1] = m.ifs[1].cfg;
  hosts = m.hosts;

  /* A USB adaptor plugged in that no Startup line names. */
  n = ns_adapter(&m, "ej1", true);
  CHECK(n != NULL && m.nifs == 4);
  n->present = true;
  ns_default_cfg(n);
  CHECK(n->cfg.enabled && n->cfg.dhcp && strcmp(n->cfg.unit, "ej1") == 0);
  CHECK(ns_adapter(&m, "ej1", true) == n && m.nifs == 4);
  CHECK(ns_adapter(&m, "ej9", false) == NULL);

  /* The edits: every kind the page makes. */
  m.ifs[0].cfg.enabled = false;
  m.ifs[1].cfg.dhcp = false;
  strcpy(m.ifs[1].cfg.address, "192.168.1.99");
  m.ifs[1].these = true;
  strcpy(m.ifs[1].cfg.servers, "8.8.8.8");
  n->cfg.dhcp = false;
  strcpy(n->cfg.address, "10.0.0.2");
  strcpy(m.startup.hostname, "edited");
  m.startup.servers_fixed = true;
  m.startup.route_mode = NF_ROUTE_FIXED;
  m.routes[3].deleting = true;
  m.routes[m.nroutes++] = (ns_route_t){ ip(10, 9, 0, 0), ip(255, 255, 0, 0), ip(192, 168, 0, 1), "ej0", 0, 3,
                                       NS_FROM_WAITING, false };
  m.hosts.n = 0;
  strcpy(m.host_addr, "192.168.0.99");
  strcpy(m.add_dst, "10.1.0.0");
  m.changed = true;

  ns_revert(&m, &saved, &hosts);
  CHECK(!m.changed);
  CHECK(m.ifs[0].cfg.enabled && m.ifs[0].configured);
  CHECK(m.ifs[1].cfg.dhcp && m.ifs[1].cfg.address[0] == 0 && !m.ifs[1].these && m.ifs[1].configured);
  CHECK(memcmp(&m.ifs[0].cfg, &saved.ifs[0], sizeof saved.ifs[0]) == 0);
  CHECK(memcmp(&m.ifs[1].cfg, &saved.ifs[1], sizeof saved.ifs[1]) == 0);
  CHECK(!n->configured && n->cfg.dhcp && n->cfg.enabled && n->cfg.address[0] == 0);
  CHECK(!m.ifs[2].configured && !m.ifs[2].cfg.dhcp);           /* the loopback */
  CHECK(strcmp(m.startup.hostname, "riscos64") == 0 && !m.startup.servers_fixed);
  CHECK(m.startup.route_mode == saved.route_mode);
  CHECK(m.nroutes == 6 && !m.routes[3].deleting);
  CHECK(m.hosts.n == hosts.n && m.host_addr[0] == 0 && m.add_dst[0] == 0);

  /* Select (4) closes; Adjust (1) leaves it open. */
  CHECK(ns_cancel_closes(4));
  CHECK(!ns_cancel_closes(1));
}

int main(void)
{
  ns_model_t m;
  FILE      *f = fopen("../NetSetup/Messages", "rb");
  size_t     n;

  messages[0] = '\n';
  n = f != NULL ? fread(messages + 1, 1, sizeof messages - 2, f) : 0;
  messages[n + 1] = 0;
  if (f != NULL)
    fclose(f);
  CHECK(n > 0);

  bluetooth();
  machine(&m);
  shot(&m, "adapters-ethernet");
  m.selected = 1;
  shot(&m, "adapters-wifi");
  m.section = NS_WIFI;
  m.known_selected = 0;
  m.net_selected = 1;
  shot(&m, "wifi");
  m.section = NS_ADAPTERS;
  m.ifs[1].cfg.dhcp = false;
  strcpy(m.ifs[1].cfg.address, "192.168.1.62");
  strcpy(m.ifs[1].cfg.netmask, "255.255.255.0");
  strcpy(m.ifs[1].cfg.gateway, "192.168.1.1");
  strcpy(m.ifs[1].cfg.servers, "192.168.1.1");
  m.ifs[1].these = true;
  m.ifs[1].cfg.priority = 1;
  m.changed = true;
  shot(&m, "adapters-wifi-manual");
  m.selected = 2;
  shot(&m, "adapters-loopback");
  machine(&m);
  m.admin = false;
  m.selected = 1;
  m.wifi_state = 0;
  m.wifi_on = false;
  m.nnets = 0;
  m.ifs[1].addr = 0;
  shot(&m, "adapters-notadmin-wifioff");
  m.section = NS_WIFI;
  shot(&m, "wifi-notadmin-off");
  /* IPv6 (Doc.Plans.IPv6): the addresses with their kinds; off; and an
   * Internet module with no IPv6 at all. */
  machine(&m);
  shot(&m, "adapters-ipv6");
  CHECK(showed("fe80::ba27:ebff:fe9a:1044/64"));
  CHECK(showed("fd64:1234:5678:1:7f3a:91c2:4b1e:22d0/64"));
  CHECK(showed("temporary, deprecated"));
  CHECK(showed("Privacy addresses"));
  CHECK(!showed("fe80::ba27:ebff:fe12:3456"));     /* wl0's, not ej0's */
  m.selected = 1;
  shot(&m, "adapters-ipv6-wifi");
  CHECK(showed("link-local, tentative"));
  m.selected = 0;
  m.ip6_on = m.ip6_cfg_on = false;
  shot(&m, "adapters-ipv6-off");
  CHECK(showed("IPv6 is off."));
  m.ip6_known = false;
  shot(&m, "adapters-ipv6-none");
  CHECK(showed("IPv6 is not available"));
  machine(&m);
  m.ip6_cfg_on = false;
  m.changed = true;
  {
    static nf_startup_t st;
    static nf_hosts_t   ho;

    st = m.startup;
    ho = m.hosts;
    ns_revert(&m, &st, &ho);
  }
  CHECK(m.ip6_cfg_on && !m.changed);                /* Cancel: the switches as they are now */
  machine(&m);
  m.section = NS_ROUTES;
  shot(&m, "routes");
  m.section = NS_NAMES;
  m.startup.servers_fixed = true;
  m.server_selected = 0;
  shot(&m, "names");
  m.section = NS_PROXY;
  m.proxy.mode = NF_PROXY_MANUAL;
  strcpy(m.proxy.http, "proxy.example.com:3128");
  m.proxy.same = true;
  strcpy(m.proxy.none, "<local>, .lan, 192.168.0.0/16");
  shot(&m, "proxy");
  m.proxy.mode = NF_PROXY_OFF;
  shot(&m, "proxy-off");
  m.section = NS_STATUS;
  m.wol.nhosts = 1;
  strcpy(m.wol.hosts[0], "b8:27:eb:12:34:56");
  strcpy(m.wake_mac, "b8:27:eb:12:34:56");
  shot(&m, "status");
  /* VPN, Hotspot and Mobile (Doc.Plans.VPN 2.4, Hotspot 2.4, MobileBroadband 5). */
  m.section = NS_VPN;
  m.vpn_module = true;
  m.nvpns = 2;
  snprintf(m.vpns[0].name, sizeof m.vpns[0].name, "office");
  snprintf(m.vpns[0].server, sizeof m.vpns[0].server, "vpn.example.com:51820");
  m.vpns[0].state = 3;
  m.vpns[0].unit = 0;
  m.vpns[0].addr = 0x0A420002u;
  m.vpns[0].handshake_age = 42;
  m.vpns[0].rx = 123456;
  m.vpns[0].tx = 65432;
  snprintf(m.vpns[1].name, sizeof m.vpns[1].name, "home");
  snprintf(m.vpns[1].server, sizeof m.vpns[1].server, "203.0.113.7:51820");
  m.vpns[1].unit = -1;
  m.vpn_selected = 0;
  shot(&m, "vpn");
  m.section = NS_HOTSPOT;
  m.hs_module = true;
  m.hs_state = 2;
  m.hs_clients = 1;
  snprintf(m.hs_name, sizeof m.hs_name, "RiscOS-64");
  snprintf(m.hs_channel, sizeof m.hs_channel, "6");
  snprintf(m.hs_uplink, sizeof m.hs_uplink, "ej0");
  shot(&m, "hotspot");
  m.section = NS_MOBILE;
  m.mb_module = true;
  shot(&m, "mobile-none");
  m.mb_present = 1;
  snprintf(m.mb_kind, sizeof m.mb_kind, "MBIM");
  snprintf(m.mb_product, sizeof m.mb_product, "USB modem");
  snprintf(m.mb_ifname, sizeof m.mb_ifname, "ww1");
  snprintf(m.mb_operator, sizeof m.mb_operator, "Operator");
  m.mb_signal = -77;
  m.mb_reg = 3;
  m.mb_state = 2;
  m.mb_addr = 0x0A0B0C0Du;
  snprintf(m.mb_apn, sizeof m.mb_apn, "internet");
  shot(&m, "mobile");
  m.section = NS_ADAPTERS;
  m.selected = 0;
  m.wol.on = true;
  shot(&m, "adapters-wol");
  speeds();
  cancel();
  printf("netshots: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
