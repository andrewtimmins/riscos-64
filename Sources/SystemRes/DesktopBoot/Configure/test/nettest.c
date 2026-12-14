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
/* nettest.c: the Network page's files (c.netfiles) against 5.30's own:
 *
 *   - the Startup file in RO800Hook.Internet, which is in the shape 5.30's
 *     !InetSetup writes (two DHCP interfaces), and files made line for line
 *     by InetSetup c.Save's own printf formats (a manual interface, a
 *     default gateway, name servers, an AUN section, CMOS's address);
 *   - what the page writes, read back by a port of the rules 5.30's c.Load
 *     reads with (GetHostName, GetInterface, GetResolver, GetRouting), so
 *     that 5.30's !InetSetup still finds what it knows;
 *   - 5.30's blank Routes file and its Hosts file (!Internet.files.Hosts),
 *     which must come back byte for byte. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "machname.h"
#include "netfiles.h"

static int failed, checks;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)
#define SAME(g, w) do { checks++; if (strcmp((g), (w)) != 0) { printf("FAIL line %d:\n got: [%s]\nwant: [%s]\n", __LINE__, (g), (w)); failed++; } } while (0)

static char *slurp(const char *path)
{
  FILE  *f = fopen(path, "rb");
  long   n;
  char  *b;

  if (f == NULL) {
    printf("FAIL cannot read %s\n", path);
    failed++;
    return calloc(1, 1);
  }
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  b = malloc((size_t)n + 1);
  if (fread(b, 1, (size_t)n, f) != (size_t)n)
    n = 0;
  b[n] = 0;
  fclose(f);
  return b;
}

/* --- 5.30's c.Load, the parts that matter, as it reads ----------------- */

typedef struct {
  char hostname[64], domain[64];
  char res[3][32];
  char gateway[32];
  struct { char name[64], unit[16], type[8], addr[32], mask[32]; } ifs[4];
  int  nifs;
} load530_t;

/* fgets(buf, size) on text at *p, as the C library's: at most size - 1
 * characters, up to and including a newline; false at the end. */
static bool fgets_(char *buf, int size, const char **p)
{
  int n = 0;

  if (**p == 0)
    return false;
  while (n < size - 1 && **p != 0) {
    char c = *(*p)++;
    buf[n++] = c;
    if (c == '\n')
      break;
  }
  buf[n] = 0;
  return true;
}

/* c.Load ScanInetStartup and its Get* functions, as they read, with
 * their buffers' sizes (256, and 20 for the line under a title): lines
 * up to the first "|\n"; then a title and the line under it; Host name,
 * Interface, Name resolver and Routing read up to and including a line
 * starting "|"; any other title (AUN, Access, Loopback) reads nothing
 * more, so its lines are taken as titles in turn. */
static void load530(const char *text, load530_t *l, const char *const *names, const char *const *units,
                    int n)
{
  const char *p = text;
  char        buffer[256], buffer2[20];

  memset(l, 0, sizeof *l);
  for (int i = 0; i < n; i++) {
    snprintf(l->ifs[i].name, sizeof l->ifs[i].name, "%s", names[i]);
    snprintf(l->ifs[i].unit, sizeof l->ifs[i].unit, "%s", units[i]);
  }
  l->nifs = n;
  while (fgets_(buffer, sizeof buffer, &p))
    if (buffer[0] == '|' && buffer[1] == '\n')
      break;
  while (*p != 0) {
    int mode = 0, cur = -1;

    if (!fgets_(buffer, sizeof buffer, &p))
      break;
    (void)fgets_(buffer2, sizeof buffer2, &p);
    if (strstr(buffer, "Host name"))
      mode = 1;
    else if (strstr(buffer, "Interface: ")) {
      char s[64];
      snprintf(s, sizeof s, "%s", strstr(buffer, "Interface: ") + 11);
      s[strcspn(s, "\n")] = 0;
      mode = 2;
      for (int i = 0; i < n; i++)
        if (strcmp(names[i], s) == 0)
          cur = i;
    } else if (strstr(buffer, "Name resolver"))
      mode = 3;
    else if (strstr(buffer, "Routing"))
      mode = 4;
    if (mode == 0)
      continue;
    while (fgets_(buffer, sizeof buffer, &p)) {
      if (buffer[0] == '|')
        break;
      if (mode == 1) {
        if (strstr(buffer, "Inet$HostName"))
          sscanf(buffer, "Set Inet$HostName %63s", l->hostname);
        else if (strstr(buffer, "Inet$LocalDomain"))
          sscanf(buffer, "Set Inet$LocalDomain %63s", l->domain);
      } else if (mode == 2 && cur >= 0 && l->ifs[cur].type[0] == 0) {
        char unit[16] = "";
        if (strstr(buffer, "IfConfig -e ")) {
          sscanf(buffer, "IfConfig -e %15s", unit);
          if (strcmp(unit, units[cur]) == 0) {
            sscanf(buffer + strlen("IfConfig -e ") + strlen(unit), "%31s netmask %31s",
                   l->ifs[cur].addr, l->ifs[cur].mask);
            strcpy(l->ifs[cur].type, "manual");
          } else {
            strcpy(l->ifs[cur].type, "?");    /* "done = TRUE" */
          }
        } else if (strstr(buffer, "DHCPExecute -e -b -w")) {
          const char *d = strstr(buffer, "DHCPExecute -e -b -w");
          sscanf(d, "DHCPExecute -e -b -w %15s", unit);
          if (strcmp(unit, "-p") == 0)
            sscanf(d, "DHCPExecute -e -b -w -p %15s", unit);
          if (strcmp(unit, units[cur]) == 0)
            strcpy(l->ifs[cur].type, "dhcp");
        }
      } else if (mode == 3) {
        char *s = strstr(buffer, "Set Inet$Resolvers");
        if (s)
          sscanf(s, "Set Inet$Resolvers %31s %31s %31s", l->res[0], l->res[1], l->res[2]);
      } else if (mode == 4) {
        if (strstr(buffer, "Route -e add default"))
          sscanf(buffer, "Route -e add default %31s", l->gateway);
      }
    }
  }
}

/* What 5.30's reader finds in two files, the same. */
static void same530(const load530_t *a, const load530_t *b, int line)
{
  checks++;
  if (strcmp(a->hostname, b->hostname) != 0 || strcmp(a->domain, b->domain) != 0 ||
      strcmp(a->gateway, b->gateway) != 0 || strcmp(a->res[0], b->res[0]) != 0 ||
      strcmp(a->res[1], b->res[1]) != 0 || strcmp(a->res[2], b->res[2]) != 0) {
    printf("FAIL line %d: 5.30 reads [%s %s gw %s res %s %s %s] from one, [%s %s gw %s res %s %s %s] from the other\n",
           line, a->hostname, a->domain, a->gateway, a->res[0], a->res[1], a->res[2],
           b->hostname, b->domain, b->gateway, b->res[0], b->res[1], b->res[2]);
    failed++;
    return;
  }
  for (int i = 0; i < a->nifs; i++)
    if (strcmp(a->ifs[i].type, b->ifs[i].type) != 0 || strcmp(a->ifs[i].addr, b->ifs[i].addr) != 0 ||
        strcmp(a->ifs[i].mask, b->ifs[i].mask) != 0) {
      printf("FAIL line %d: 5.30 reads interface %s as [%s %s %s] and [%s %s %s]\n", line,
             a->ifs[i].unit, a->ifs[i].type, a->ifs[i].addr, a->ifs[i].mask, b->ifs[i].type,
             b->ifs[i].addr, b->ifs[i].mask);
      failed++;
      return;
    }
}
#define SAME530(a, b) same530(a, b, __LINE__)

/* --- the Startup file ------------------------------------------------------ */

static void ro800_template(void)
{
  char        *t = slurp("../../RO800Hook/Internet/Startup,feb");
  nf_startup_t s;
  nf_if_t     *e, *w;

  nf_startup_read(t, &s);
  CHECK(s.nifs == 2);
  e = nf_find(&s, "ej0");
  w = nf_find(&s, "wl0");
  CHECK(e != NULL && w != NULL);
  if (e == NULL || w == NULL)
    return;
  SAME(e->name, "Ethernet over USB");
  SAME(e->module, "USB");
  SAME(e->file, "USB");
  CHECK(e->dhcp && e->wait && e->enabled && e->priority == 0);
  SAME(w->name, "Wi-Fi");
  SAME(w->module, "WiFi");
  CHECK(w->dhcp && w->enabled);
  SAME(s.hostname, "");                    /* ARM_NoName: none set, the board's own used */
  SAME(s.etherdevice, "USB");
  SAME(s.servers, "");
  CHECK(!s.servers_fixed && s.resolver);
  CHECK(s.route_mode == NF_ROUTE_AUTO);
  CHECK(s.nother == 0);
  free(t);
}

/* A Startup file made line for line from c.Save's formats: a manual
 * primary with CMOS's address on a second card, a default gateway, two
 * name servers, a local domain, an AUN section and an Access section. */
static const char save530[] =
  "|================================================================|\n"
  "| Startup file for !Internet                                     |\n"
  "|================================================================|\n"
  "\n"
  "|\n"
  "| Host name\n"
  "|\n"
  "Set Inet$HostName riscpc\n"
  "Set Inet$LocalDomain home\n"
  "Set Inet$EtherDevice EtherK\n"
  "Set Inet$EtherIPAddr 192.168.0.20\n"
  "Set Inet$EtherIPMask 255.255.255.0\n"
  "|\n"
  "| Interface: Ethernet (EtherK)\n"
  "|\n"
  "RMEnsure EtherK 1.10 RMLoad System:Modules.Network.EtherK\n"
  "IfConfig -e ek0 192.168.0.20 netmask 255.255.255.0\n"
  "CheckError\n"
  "Set Inet$EtherTypeA <Inet$EtherType>\n"
  "|\n"
  "| Interface: Second card\n"
  "|\n"
  "RMEnsure EtherY 0.30 RMLoad System:Modules.Network.EtherY\n"
  "Run Inet:utils.ReadCMOSIP\n"
  "IfConfig -e ey0 <Inet$CMOSIPAddr> netmask 255.255.0.0\n"
  "|\n"
  "| Loopback\n"
  "|\n"
  "IfConfig -e lo0 127.0.0.1\n"
  "CheckError\n"
  "Set Inet$EtherType <Inet$EtherTypeA>\n"
  "Unset Inet$EtherTypeA\n"
  "|\n"
  "| Name resolver\n"
  "|\n"
  "If \"<Inet$Resolvers>\" = \"\" Then Set Inet$Resolvers 192.168.0.1 8.8.8.8\n"
  "Set Alias$InetLoadResolver \"If <Boot$OSVersion> > 370 Then X ResolverConfig Else RMEnsure Resolver 0.55 RMLoad System:Modules.Network.Resolver\"\n"
  "SetEval Inet$TestEval 1\n"
  "RMEnsure Resolver 0.55 SetEval Inet$TestEval 0\n"
  "If Inet$TestEval THEN ResolverConfig\n"
  "Unset Inet$TestEval\n"
  "|\n"
  "| Routing\n"
  "|\n"
  "Route -e add default 192.168.0.1\n"
  "CheckError\n"
  "Run Choices:Internet.Routes\n"
  "CheckError\n"
  "Set Inet$IsGateway \"\"\n"
  "Set Inet$RouteDOptions \"\"\n"
  "|\n"
  "| Econet\n"
  "|\n"
  "RMFind NetI 6.20 System:Modules.Network.NetI\n"
  "Run Choices:Internet.AUNMap\n"
  "|\n"
  "| Access\n"
  "|\n"
  "IfThere Resources:$.Resources.ShareFS.!Boot then Run Resources:$.Resources.ShareFS.!Boot\n"
  "RMFind Freeway 0.40 System:Modules.Network.Freeway\n";

static void read_530(void)
{
  nf_startup_t s;
  nf_if_t     *k, *y;
  char         out[8192];
  size_t       n;
  load530_t    l;
  static const char *const names[] = { "Ethernet (EtherK)", "Second card" };
  static const char *const units[] = { "ek0", "ey0" };

  nf_startup_read(save530, &s);
  CHECK(s.nifs == 2);
  k = nf_find(&s, "ek0");
  y = nf_find(&s, "ey0");
  CHECK(k != NULL && y != NULL);
  if (k == NULL || y == NULL)
    return;
  CHECK(!k->dhcp && !k->cmos);
  SAME(k->address, "192.168.0.20");
  SAME(k->netmask, "255.255.255.0");
  SAME(k->module, "EtherK");
  CHECK(!y->dhcp && y->cmos);
  SAME(y->netmask, "255.255.0.0");
  SAME(s.hostname, "riscpc");
  SAME(s.domain, "home");
  SAME(s.servers, "192.168.0.1 8.8.8.8");
  CHECK(!s.servers_fixed);
  CHECK(s.route_mode == NF_ROUTE_FIXED);
  SAME(s.route_gateway, "192.168.0.1");
  CHECK(s.nother == 4);                       /* AUN's two, Access's two */

  /* Written back: the AUN and Access lines under the guard that keeps
   * them to 5.30, and 5.30's reader still finds everything it knows. */
  n = nf_startup_write(&s, NULL, out, sizeof out);
  CHECK(n > 0);
  CHECK(strstr(out, "|\n| Econet\n|\nIf Boot$OSVersion < 800 Then RMFind NetI 6.20 System:Modules.Network.NetI\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion < 800 Then RMFind Freeway 0.40") != NULL);
  CHECK(strstr(out, "Run Inet:utils.ReadCMOSIP\nIfConfig -e ey0 <Inet$CMOSIPAddr> netmask 255.255.0.0\n") != NULL);
  CHECK(strstr(out, "Route -e add default 192.168.0.1\nCheckError\n") != NULL);
  load530(out, &l, names, units, 2);
  SAME(l.hostname, "riscpc");
  SAME(l.domain, "home");
  SAME(l.ifs[0].type, "manual");
  SAME(l.ifs[0].addr, "192.168.0.20");
  SAME(l.ifs[0].mask, "255.255.255.0");
  SAME(l.gateway, "192.168.0.1");
  /* Everything 5.30 reads from its own file it reads from ours. */
  {
    load530_t theirs;
    load530(save530, &theirs, names, units, 2);
    SAME530(&theirs, &l);
  }
  /* And once more through our reader: the same configuration. */
  {
    nf_startup_t again;
    char         out2[8192];

    nf_startup_read(out, &again);
    CHECK(again.nifs == 2 && again.nother == 4);
    nf_startup_write(&again, NULL, out2, sizeof out2);
    SAME(out2, out);
  }
}

/* Doc.Plans.Network 6.2's example: ej0 by DHCP, wl0 manual with its own
 * name server and priority 1, fixed name servers, search domains, the
 * Hosts file in Choices. */
static void plan_example(void)
{
  nf_startup_t s;
  nf_if_t     *e, *w;
  char         out[8192];
  bool         wireless[2] = { false, true };
  load530_t    l;
  static const char *const names[] = { "Ethernet over USB", "Wi-Fi" };
  static const char *const units[] = { "ej0", "wl0" };

  memset(&s, 0, sizeof s);
  strcpy(s.hostname, "riscos64");
  strcpy(s.domain, "home");
  strcpy(s.search, "home lan");
  s.nifs = 2;
  e = &s.ifs[0];
  strcpy(e->unit, "ej0");
  strcpy(e->name, "Ethernet over USB");
  strcpy(e->module, "USB");
  strcpy(e->version, "0.01");
  strcpy(e->file, "USB");
  e->enabled = e->dhcp = true;
  w = &s.ifs[1];
  strcpy(w->unit, "wl0");
  strcpy(w->name, "Wi-Fi");
  strcpy(w->module, "WiFi");
  strcpy(w->version, "0.01");
  strcpy(w->file, "WiFi");
  w->enabled = true;
  strcpy(w->address, "192.168.1.62");
  strcpy(w->netmask, "255.255.255.0");
  strcpy(w->gateway, "192.168.1.1");
  strcpy(w->servers, "192.168.1.1");
  w->priority = 1;
  strcpy(s.servers, "1.1.1.1 9.9.9.9");
  s.servers_fixed = true;
  s.hosts_in_choices = true;
  s.resolver = true;

  CHECK(nf_startup_write(&s, wireless, out, sizeof out) > 0);
  CHECK(strstr(out, "DHCPExecute -e -b -w -p ej0\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set Inet$SearchDomains home lan\n") != NULL);
  CHECK(strstr(out, "IfConfig -e wl0 192.168.1.62 netmask 255.255.255.0\nCheckError\n"
                    "Set Inet$wl0$IPAddr 192.168.1.62\nSet Inet$wl0$IPMask 255.255.255.0\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set Inet$wl0$Gateway 192.168.1.1\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set Inet$wl0$Resolvers 192.168.1.1\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then X IfConfig wl0 metric 50\n") != NULL);
  /* A driver or an interface missing on this board does not end the boot
   * (14/12/2026): X before the RMLoad and the metric. */
  CHECK(strstr(out, "RMEnsure WiFi ") != NULL && strstr(out, " X RMLoad System:Modules.Network.") != NULL);
  CHECK(strstr(out, "IfConfig -e wl0 metric") == NULL);
  CHECK(strstr(out, "|\nSet Inet$Resolvers 1.1.1.1 9.9.9.9\nSet Alias$InetLoadResolver") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set Inet$ResolversFixed yes\nSet Inet$EtherDevice") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set InetDBase$Path Choices:Internet.,<Inet$Path>files.\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then Set Inet$DefaultRoute auto\nRun Choices:Internet.Routes\n") != NULL);
  CHECK(strstr(out, "Set Inet$EtherDevice USB\nSet Inet$EtherIPAddr dhcp\nSet Inet$EtherIPMask default\n") != NULL);
  /* 5.30's reader. */
  load530(out, &l, names, units, 2);
  SAME(l.hostname, "riscos64");
  SAME(l.ifs[0].type, "dhcp");
  SAME(l.ifs[1].type, "manual");
  SAME(l.ifs[1].addr, "192.168.1.62");
  /* Ours, round trip. */
  {
    nf_startup_t r;
    char         out2[8192];
    nf_if_t     *rw;

    nf_startup_read(out, &r);
    rw = nf_find(&r, "wl0");
    CHECK(r.nifs == 2 && r.nother == 0 && rw != NULL);
    if (rw != NULL) {
      CHECK(rw->priority == 1 && !rw->dhcp);
      SAME(rw->module, "WiFi");
      SAME(rw->gateway, "192.168.1.1");
      SAME(rw->servers, "192.168.1.1");
    }
    CHECK(r.servers_fixed && r.hosts_in_choices);
    SAME(r.search, "home lan");
    nf_startup_write(&r, wireless, out2, sizeof out2);
    SAME(out2, out);
    /* Multicast DNS (Doc.Plans.DNSSD 9): on unless the file says Off. */
    CHECK(!r.mdns_off && strstr(out, "If Boot$OSVersion >= 800 Then Unset Inet$MDNS\n") != NULL);
    r.mdns_off = true;
    nf_startup_write(&r, wireless, out2, sizeof out2);
    CHECK(strstr(out2, "If Boot$OSVersion >= 800 Then Set Inet$MDNS Off\n") != NULL);
    nf_startup_read(out2, &r);
    CHECK(r.mdns_off && r.nother == 0);
  }
  /* Wi-Fi by DHCP never makes the boot wait; disabled writes nothing. */
  w->dhcp = true;
  e->enabled = false;
  CHECK(nf_startup_write(&s, wireless, out, sizeof out) > 0);
  CHECK(strstr(out, "DHCPExecute -e -w -p wl0\n") != NULL);
  CHECK(strstr(out, ">= 800 Then DHCPExecute -e -b") == NULL);
  CHECK(strstr(out, "| Interface: Ethernet over USB\n|\nIf Boot$OSVersion >= 800 Then Set Inet$ej0$Disabled yes\n|\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion < 800 Then DHCPExecute -e -b -w -p wl0\n"
                    "If Boot$OSVersion >= 800 Then DHCPExecute -e -w -p wl0\n") != NULL);
  {
    load530_t l2;
    load530(out, &l2, names, units, 2);
    SAME(l2.ifs[1].type, "dhcp");             /* 5.30 still knows wl0 */
    SAME(l2.ifs[0].type, "");                 /* ej0 not configured, as 5.30 had it */
  }
  CHECK(strstr(out, "ej0 metric") == NULL);
  {
    nf_startup_t r;
    nf_startup_read(out, &r);
    CHECK(r.nifs == 2 && nf_find(&r, "ej0") != NULL && !nf_find(&r, "ej0")->enabled);
    CHECK(nf_find(&r, "wl0") != NULL && nf_find(&r, "wl0")->dhcp && !nf_find(&r, "wl0")->wait);
  }
  /* Prefer and fixed default routes. */
  s.route_mode = NF_ROUTE_PREFER;
  strcpy(s.route_if, "ej0");
  nf_startup_write(&s, wireless, out, sizeof out);
  CHECK(strstr(out, "Set Inet$DefaultRoute prefer ej0\n") != NULL);
  {
    nf_startup_t r;
    nf_startup_read(out, &r);
    CHECK(r.route_mode == NF_ROUTE_PREFER && strcmp(r.route_if, "ej0") == 0);
  }
  /* A full buffer is refused, never cut short. */
  CHECK(nf_startup_write(&s, wireless, out, 200) == 0 && out[0] == 0);
  nf_startup_write(&s, wireless, out, sizeof out);
  /* Hand-edited lines are kept in their section. */
  {
    nf_startup_t r;
    char         text[8192];

    snprintf(text, sizeof text, "%s", out);
    {
      char *at = strstr(text, "Run Choices:Internet.Routes\n");
      if (at != NULL) {
        memmove(at + 15, at, strlen(at) + 1);
        memcpy(at, "Echo My route!\n", 15);
      }
    }
    nf_startup_read(text, &r);
    CHECK(r.nother == 1);
    nf_startup_write(&r, wireless, out, sizeof out);
    CHECK(strstr(out, "Set Inet$RouteDOptions \"\"\nEcho My route!\n") != NULL);
  }
}

static void checks_(void)
{
  uint32_t a;

  CHECK(nf_parse_addr("192.168.0.254", &a) && a == 0xC0A800FEu);
  CHECK(!nf_parse_addr("192.168.0.256", NULL));
  CHECK(!nf_parse_addr("192.168.0", NULL));
  CHECK(!nf_parse_addr("1.2.3.4.5", NULL));
  CHECK(nf_parse_mask("255.255.240.0", &a) && a == 0xFFFFF000u);
  CHECK(!nf_parse_mask("255.0.255.0", NULL));
  CHECK(nf_valid_hostname("riscos64"));
  CHECK(machine_name_is_default("riscos") && machine_name_is_default("RISCOS") &&
        machine_name_is_default("ARM_NoName") && machine_name_is_default(""));
  CHECK(!machine_name_is_default("riscos64") && !machine_name_is_default("risco") &&
        !machine_name_is_default("Pinebook-Pro-8e84"));
  CHECK(nf_valid_hostname("my-pi.home"));
  CHECK(!nf_valid_hostname("-pi"));
  CHECK(!nf_valid_hostname("pi-"));
  CHECK(!nf_valid_hostname("pi_3"));
  CHECK(!nf_valid_hostname(""));
  CHECK(nf_valid_servers("1.1.1.1 9.9.9.9"));
  CHECK(nf_valid_servers(""));
  CHECK(!nf_valid_servers("1.1.1.1 2.2.2.2 3.3.3.3 4.4.4.4"));
  CHECK(!nf_valid_servers("dns.google"));
  CHECK(nf_priority_metric(0) == 0 && nf_priority_metric(1) == 50 && nf_priority_metric(2) == 150 &&
        nf_priority_metric(9) == 850);
}

/* --- Routes ---------------------------------------------------------------- */

static void routes(void)
{
  char       *blank = slurp("../../RO800Hook/Internet/Routes,feb");
  char        text[4096], out[4096], out2[4096];
  nf_routes_t r;

  nf_routes_read(blank, &r);
  CHECK(r.n == 0);                            /* the example in the comment is a comment */
  /* The user's line kept as it is; the page's section added after it. */
  snprintf(text, sizeof text, "%sIF \"<Inet$Error>\" = \"\" THEN Route -e add -net 2 1.0.0.2\n", blank);
  nf_routes_read(text, &r);
  CHECK(r.n == 1 && !r.routes[0].mine && r.routes[0].dst == 0x02000000u &&
        r.routes[0].mask == 0xFF000000u && r.routes[0].gateway == 0x01000002u);
  r.routes[1] = (nf_route_t){ 0x0A080000u, 0xFFFF0000u, 0xC0A8000Au, true };
  r.routes[2] = (nf_route_t){ 0xAC100519u, 0xFFFFFFFFu, 0xC0A80014u, true };
  r.n = 3;
  CHECK(nf_routes_write(text, &r, out, sizeof out) > 0);
  CHECK(strncmp(out, text, strlen(text)) == 0);
  CHECK(strstr(out, "THEN Route -e add -net 10.8.0.0 -netmask 255.255.0.0 192.168.0.10\n") != NULL);
  CHECK(strstr(out, "THEN Route -e add -host 172.16.5.25 192.168.0.20\n") != NULL);
  {
    nf_routes_t again;
    nf_routes_read(out, &again);
    CHECK(again.n == 3 && !again.routes[0].mine && again.routes[1].mine && again.routes[2].mine);
    CHECK(again.routes[1].dst == 0x0A080000u && again.routes[1].mask == 0xFFFF0000u);
    /* One saved route deleted: the section shrinks, the user's line stays. */
    again.routes[1].mine = false;
    again.routes[1] = again.routes[2];
    again.n = 2;
    CHECK(nf_routes_write(out, &again, out2, sizeof out2) > 0);
    CHECK(strstr(out2, "-net 10.8.0.0") == NULL && strstr(out2, "-host 172.16.5.25") != NULL);
    CHECK(strstr(out2, "Route -e add -net 2 1.0.0.2\n") != NULL);
    CHECK(strncmp(out2, text, strlen(text)) == 0);
  }
  /* No saved routes: 5.30's file comes back exactly. */
  nf_routes_read(blank, &r);
  CHECK(nf_routes_write(blank, &r, out, sizeof out) > 0);
  SAME(out, blank);
  CHECK(nf_routes_write(NULL, &r, out, sizeof out) > 0);
  SAME(out, blank);
  free(blank);
}

/* --- Hosts ----------------------------------------------------------------- */

static void hosts(void)
{
  char      *t = slurp("../../HardDisc4/!Boot/Resources/!Internet/files/Hosts,fff");
  char       out[8192];
  nf_hosts_t h;
  int        entries = 0;

  nf_hosts_read(t, &h);
  for (unsigned i = 0; i < h.n; i++)
    if (h.lines[i].entry) {
      entries++;
      SAME(h.lines[i].address, "127.0.0.1");
      SAME(h.lines[i].names, "loopback localhost loghost");
    }
  CHECK(entries == 1);
  CHECK(nf_hosts_write(&h, out, sizeof out) > 0);
  SAME(out, t);                               /* byte for byte */
  /* An edit and an addition. */
  {
    nf_host_t *e = &h.lines[h.n++];
    memset(e, 0, sizeof *e);
    e->entry = true;
    strcpy(e->address, "192.168.0.10");
    strcpy(e->names, "nas nas.home");
  }
  CHECK(nf_hosts_write(&h, out, sizeof out) > 0);
  CHECK(strstr(out, "\n192.168.0.10     nas nas.home\n") != NULL);
  {
    nf_hosts_t again;
    nf_hosts_read(out, &again);
    CHECK(again.n == h.n && again.lines[again.n - 1].entry);
    SAME(again.lines[again.n - 1].names, "nas nas.home");
  }
  /* A line that is not an entry is kept, and a comment after names. */
  nf_hosts_read("10.0.0.1 a b # the router\nnot an entry\n\n", &h);
  CHECK(h.n == 3 && h.lines[0].entry && !h.lines[1].entry && !h.lines[2].entry);
  SAME(h.lines[0].comment, "# the router");
  h.lines[0].raw[0] = 0;                      /* as an edit leaves it */
  strcpy(h.lines[0].names, "router");
  nf_hosts_write(&h, out, sizeof out);
  SAME(out, "10.0.0.1         router # the router\nnot an entry\n\n");
  free(t);
}

/* The Startup file on Andy's card (read over rd, 21/11/2026 11:45):
 * through our reader and writer, 5.30's reader finds what it found in
 * the original, and Wi-Fi no longer makes the boot wait. */
static void board(void)
{
  char        *t = slurp("files/BoardStartup");
  nf_startup_t s;
  static char  out[8192];
  bool         wireless[2] = { false, true };
  load530_t    a, b;
  static const char *const names[] = { "Ethernet over USB", "Wi-Fi" };
  static const char *const units[] = { "ej0", "wl0" };

  nf_startup_read(t, &s);
  CHECK(s.nifs == 2 && s.nother == 0);
  /* "riscos", the page's old default, is none set (h.machname), and goes
   * back as 5.30's ARM_NoName. */
  SAME(s.hostname, "");
  CHECK(nf_startup_write(&s, wireless, out, sizeof out) > 0);
  CHECK(strstr(out, "Set Inet$HostName ARM_NoName\n") != NULL);
  load530(t, &a, names, units, 2);
  load530(out, &b, names, units, 2);
  snprintf(a.hostname, sizeof a.hostname, "%s", b.hostname);   /* the one difference */
  SAME530(&a, &b);
  SAME(b.ifs[0].type, "dhcp");
  SAME(b.ifs[1].type, "dhcp");
  CHECK(strstr(out, "DHCPExecute -e -b -w -p ej0\n") != NULL);
  CHECK(strstr(out, "If Boot$OSVersion >= 800 Then DHCPExecute -e -w -p wl0\n") != NULL);
  free(t);
}

/* Doc.Plans.Proxy and Doc.Plans.WakeOnLAN: the two Obey files, written
 * and read back, and the POSIX variables derived. */
static void proxy_wol(void)
{
  nf_proxy_t p, q;
  nf_wol_t   w, v;
  char       out[4096], mac[18];

  memset(&p, 0, sizeof p);
  p.mode = NF_PROXY_MANUAL;
  snprintf(p.http, sizeof p.http, "proxy.lan:3128");
  p.same = true;
  snprintf(p.socks, sizeof p.socks, "10.0.0.9:1080");
  snprintf(p.none, sizeof p.none, "<local>, .lan 192.168.0.0/16");
  CHECK(nf_proxy_write(&p, out, sizeof out) > 0);
  CHECK(strstr(out, "Set Inet$ProxyMode Manual\n") != NULL);
  CHECK(strstr(out, "Set Inet$ProxyHTTPS proxy.lan:3128\n") != NULL);
  CHECK(strstr(out, "Set Inet$ProxyNone |<local>, .lan 192.168.0.0/16\n") != NULL);
  CHECK(strstr(out, "Set PosixEnv$http_proxy http://proxy.lan:3128/\n") != NULL);
  CHECK(strstr(out, "Set PosixEnv$HTTPS_PROXY http://proxy.lan:3128/\n") != NULL);
  CHECK(strstr(out, "Set PosixEnv$all_proxy socks5h://10.0.0.9:1080/\n") != NULL);
  CHECK(strstr(out, "Set PosixEnv$no_proxy .lan,192.168.0.0/16\n") != NULL);
  CHECK(strstr(out, "Unset PosixEnv$auto_proxy\n") != NULL);
  CHECK(strstr(out, "Unset Inet$ProxyPAC\n") != NULL);
  nf_proxy_read(out, &q);
  CHECK(q.mode == NF_PROXY_MANUAL && q.same);
  SAME(q.http, "proxy.lan:3128");
  SAME(q.socks, "10.0.0.9:1080");
  SAME(q.none, "<local>, .lan 192.168.0.0/16");
  /* A separate HTTPS proxy; then Auto, and Off leaves POSIX programs none. */
  snprintf(p.https, sizeof p.https, "secure.lan:8443");
  p.same = false;
  CHECK(nf_proxy_write(&p, out, sizeof out) > 0);
  nf_proxy_read(out, &q);
  CHECK(!q.same);
  SAME(q.https, "secure.lan:8443");
  p.mode = NF_PROXY_AUTO;
  snprintf(p.pac, sizeof p.pac, "http://wpad.lan/wpad.dat");
  CHECK(nf_proxy_write(&p, out, sizeof out) > 0);
  CHECK(strstr(out, "Set PosixEnv$auto_proxy http://wpad.lan/wpad.dat\n") != NULL);
  CHECK(strstr(out, "Unset PosixEnv$http_proxy\n") != NULL);
  nf_proxy_read(out, &q);
  CHECK(q.mode == NF_PROXY_AUTO);
  SAME(q.pac, "http://wpad.lan/wpad.dat");
  SAME(q.http, "proxy.lan:3128");          /* kept for when Manual comes back */
  p.mode = NF_PROXY_OFF;
  CHECK(nf_proxy_write(&p, out, sizeof out) > 0);
  CHECK(strstr(out, "Set Inet$ProxyMode Off\n") != NULL && strstr(out, "Unset PosixEnv$http_proxy\n") != NULL &&
        strstr(out, "Unset PosixEnv$NO_PROXY\n") != NULL);
  nf_proxy_read("", &q);
  CHECK(q.mode == NF_PROXY_OFF && q.http[0] == 0 && q.same);
  CHECK(nf_valid_proxy("") && nf_valid_proxy("proxy:3128") && nf_valid_proxy("10.0.0.1:80"));
  CHECK(!nf_valid_proxy("proxy") && !nf_valid_proxy("proxy:0") && !nf_valid_proxy("pro xy:80") &&
        !nf_valid_proxy(":80") && !nf_valid_proxy("proxy:70000"));
  CHECK(nf_proxy_write(&p, out, 40) == 0);

  CHECK(nf_valid_mac("B8-27-EB-12-34-56", mac));
  SAME(mac, "b8:27:eb:12:34:56");
  CHECK(nf_valid_mac("b827eb123456", mac) && !nf_valid_mac("b8:27:eb:12:34", mac) &&
        !nf_valid_mac("01:00:5e:00:00:01", mac) && !nf_valid_mac("b8:27:eb:12:34:56:", mac));
  memset(&w, 0, sizeof w);
  w.on = true;
  nf_wol_remember(&w, "00:e0:4c:68:00:01");
  nf_wol_remember(&w, "b8:27:eb:12:34:56");
  nf_wol_remember(&w, "00-E0-4C-68-00-01");               /* again: to the front */
  CHECK(w.nhosts == 2);
  SAME(w.hosts[0], "00:e0:4c:68:00:01");
  for (int i = 0; i < 10; i++) {
    char t[18];
    snprintf(t, sizeof t, "02:00:00:00:00:%02x", i);
    nf_wol_remember(&w, t);
  }
  CHECK(w.nhosts == NF_WOL_HOSTS);
  SAME(w.hosts[0], "02:00:00:00:00:09");
  CHECK(nf_wol_write(&w, out, sizeof out) > 0);
  CHECK(strstr(out, "Set Inet$WakeOnLAN On\n") != NULL);
  nf_wol_read(out, &v);
  CHECK(v.on && v.nhosts == NF_WOL_HOSTS);
  SAME(v.hosts[7], "02:00:00:00:00:02");
  w.on = false;
  w.nhosts = 0;
  CHECK(nf_wol_write(&w, out, sizeof out) > 0);
  CHECK(strstr(out, "Set Inet$WakeOnLAN Off\nUnset Inet$WakeOnLANHosts\n") != NULL);
}

int main(void)
{
  board();
  ro800_template();
  read_530();
  plan_example();
  checks_();
  routes();
  hosts();
  proxy_wol();
  printf("nettest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
