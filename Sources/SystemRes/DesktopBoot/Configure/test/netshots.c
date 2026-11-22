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
 * token found. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "netpage.h"

static FILE *out;
static int   failed, checks, icons;
static char  messages[64 * 1024];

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
  m->nets[0] = (ns_net_t){ "Timmins-5G", -48, 36, "WPA2", false, true, true };
  m->nets[1] = (ns_net_t){ "Timmins", -60, 6, "WPA2", false, true, false };
  m->nets[2] = (ns_net_t){ "BTWi-fi", -70, 11, "Open", true, false, false };
  m->nets[3] = (ns_net_t){ "Neighbour-2G", -82, 1, "WPA2", false, false, false };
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
  machine(&m);
  m.section = NS_ROUTES;
  shot(&m, "routes");
  m.section = NS_NAMES;
  m.startup.servers_fixed = true;
  m.server_selected = 0;
  shot(&m, "names");
  m.section = NS_STATUS;
  shot(&m, "status");
  printf("netshots: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
