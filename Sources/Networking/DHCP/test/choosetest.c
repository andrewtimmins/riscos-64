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
/* choosetest: c.choose through the board's cases (21/11/2026): ej0 from
 * 192.168.0.254, wl0 from 192.168.1.1 a moment later, either order; the
 * cable out and back; no lease; no router; two of a kind; servers
 * merged.  And the Network page's (Doc.Plans.Network 8.2): interfaces
 * with manual addresses, an interface's own metric, Inet$DefaultRoute's
 * prefer and fixed, Inet$ResolversFixed, Inet$<if>$Resolvers. */

#include <stdio.h>
#include <string.h>

#include "choose.h"

#define IP(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (d))

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAIL: %s\n", what);
  }
}

static choose_if_t ej0(void)
{
  choose_if_t i;
  memset(&i, 0, sizeof i);
  i.bound = true;
  i.link_up = true;
  i.order = 0;
  i.router = IP(192, 168, 0, 254);
  i.dns[0] = IP(192, 168, 0, 254);
  i.ndns = 1;
  return i;
}

static choose_if_t wl0(void)
{
  choose_if_t i;
  memset(&i, 0, sizeof i);
  i.bound = true;
  i.link_up = true;
  i.wireless = true;
  i.order = 1;
  i.router = IP(192, 168, 1, 1);
  i.dns[0] = IP(192, 168, 1, 1);
  i.ndns = 1;
  return i;
}

int main(void)
{
  choose_if_t c[4];
  uint32_t    s[CHOOSE_SERVERS];
  unsigned    n;

  /* Only ej0 bound so far: ej0's route and server. */
  c[0] = ej0(); c[1] = wl0(); c[1].bound = false;
  check(choose_route(c, 2) == 0, "ej0 alone carries the route");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 1 && s[0] == IP(192, 168, 0, 254), "ej0 alone: its name server only");

  /* wl0 binds after ej0 (the 21/11 boot): ej0 keeps the route, its
   * server first, wl0's after. */
  c[1].bound = true;
  check(choose_route(c, 2) == 0, "wl0's later lease does not take the route");
  check(choose_primary(c, 2) == 0, "ej0 stays primary");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 0, 254) && s[1] == IP(192, 168, 1, 1),
        "resolvers: wired first, then Wi-Fi");

  /* The other order in the table and of control: wired still wins. */
  c[0] = wl0(); c[0].order = 0; c[1] = ej0(); c[1].order = 1;
  check(choose_route(c, 2) == 1, "wired beats wireless whatever the order");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 0, 254), "wired's server first whatever the order");

  /* The cable out: Wi-Fi takes over, its server only; and back. */
  c[0] = ej0(); c[1] = wl0();
  c[0].link_up = false;
  check(choose_route(c, 2) == 1, "cable out: wl0 takes the route");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 1 && s[0] == IP(192, 168, 1, 1), "cable out: wl0's server only");
  c[0].link_up = true;
  check(choose_route(c, 2) == 0, "cable back: ej0 takes the route back");

  /* ej0's lease ran out, or it never got one. */
  c[0].bound = false;
  check(choose_route(c, 2) == 1, "no wired lease: wl0");
  /* Neither has a lease. */
  c[1].bound = false;
  check(choose_route(c, 2) == -1, "no lease: no route chosen");
  check(choose_primary(c, 2) == -1, "no lease: no primary");
  check(choose_servers(c, 2, -1, s, CHOOSE_SERVERS) == 0, "no lease: no name servers");

  /* Wired with no router and Wi-Fi with one: the route goes through
   * Wi-Fi, and the primary is the route's. */
  c[0] = ej0(); c[1] = wl0();
  c[0].router = 0;
  check(choose_route(c, 2) == 1, "wired without a router: the route via wl0");
  check(choose_primary(c, 2) == 1, "primary follows the route");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 1, 1) && s[1] == IP(192, 168, 0, 254),
        "route's servers first, then the wired one's");
  /* Only the router-less wired one: no route, but it is primary. */
  c[1].bound = false;
  check(choose_route(c, 2) == -1 && choose_primary(c, 2) == 0,
        "router-less alone: primary, no route");

  /* Two wired: the one put under control first wins. */
  c[0] = ej0(); c[1] = ej0(); c[1].order = 1; c[1].router = IP(10, 0, 0, 1);
  c[0].order = 2;
  check(choose_route(c, 2) == 1, "two wired: the first under control");

  /* The same server twice, and more than three in all. */
  c[0] = ej0(); c[1] = wl0(); c[2] = wl0(); c[2].order = 2;
  c[0].dns[1] = IP(1, 1, 1, 1); c[0].ndns = 2;
  c[1].dns[0] = IP(192, 168, 0, 254); c[1].dns[1] = IP(8, 8, 8, 8); c[1].ndns = 2;
  c[2].dns[0] = IP(9, 9, 9, 9); c[2].ndns = 1;
  n = choose_servers(c, 3, choose_primary(c, 3), s, CHOOSE_SERVERS);
  check(n == 3 && s[0] == IP(192, 168, 0, 254) && s[1] == IP(1, 1, 1, 1) &&
        s[2] == IP(8, 8, 8, 8), "no server twice, three at most, in rank order");

  check(choose_metric(&c[0]) == 100 && choose_metric(&c[1]) == 600, "metrics 100 and 600");

  /* --- manual interfaces ------------------------------------------- */

  /* ej0 set by hand (Inet$ej0$Gateway, Inet$ej0$Resolvers), wl0 by DHCP:
   * the manual wired one carries the route and its servers come first. */
  c[0] = ej0(); c[0].manual = true; c[0].order = 1000;
  c[1] = wl0(); c[1].order = 0;
  check(choose_route(c, 2) == 0, "manual wired beats DHCP wireless");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 0, 254) && s[1] == IP(192, 168, 1, 1),
        "manual wired's servers first");
  /* With no Inet$ej0$Gateway it cannot carry the route; its servers
   * still count. */
  c[0].router = 0;
  check(choose_route(c, 2) == 1, "manual without a gateway: route via wl0");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 1, 1) && s[1] == IP(192, 168, 0, 254),
        "manual without a gateway: its servers after the route's");
  /* Disabled or without an address (bound false), or no link: not fit. */
  c[0] = ej0(); c[0].manual = true; c[0].order = 1000; c[0].bound = false;
  check(choose_route(c, 2) == 1, "manual without an address: not chosen");
  c[0].bound = true; c[0].link_up = false;
  check(choose_route(c, 2) == 1, "manual without a link: not chosen");
  /* A DHCP wired and a manual wired: the DHCP one, put under control,
   * comes first. */
  c[0] = ej0(); c[0].manual = true; c[0].order = 1000; c[0].router = IP(10, 0, 0, 1);
  c[1] = ej0(); c[1].order = 0;
  check(choose_route(c, 2) == 1, "two wired: DHCP's before the manual one");

  /* --- an interface's own metric ------------------------------------- */

  c[0] = ej0(); c[1] = wl0();
  c[1].metric = 50;
  check(choose_metric(&c[1]) == 50 && choose_route(c, 2) == 1, "wl0 metric 50 beats ej0's 100");
  c[1].metric = 0; c[0].metric = 700;
  check(choose_metric(&c[0]) == 700 && choose_route(c, 2) == 1, "ej0 metric 700 loses to wl0's 600");
  c[0].metric = 600;
  check(choose_route(c, 2) == 0, "equal metrics: the first under control");
  n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 0, 254), "metric decides the servers' order too");

  /* --- Inet$DefaultRoute: prefer ---------------------------------------- */

  c[0] = ej0(); c[1] = wl0();
  check(choose_route_prefer(c, 2, -1) == 0, "prefer none: the choice");
  check(choose_route_prefer(c, 2, 1) == 1, "prefer wl0: wl0 while fit");
  check(choose_primary_prefer(c, 2, 1) == 1, "prefer wl0: wl0 primary");
  n = choose_servers(c, 2, choose_primary_prefer(c, 2, 1), s, CHOOSE_SERVERS);
  check(n == 2 && s[0] == IP(192, 168, 1, 1), "prefer wl0: its servers first");
  c[1].link_up = false;
  check(choose_route_prefer(c, 2, 1) == 0, "prefer wl0, its link down: auto (ej0)");
  c[1].link_up = true; c[1].router = 0;
  check(choose_route_prefer(c, 2, 1) == 0, "prefer wl0 without a router: auto (ej0)");
  c[1] = wl0(); c[1].bound = false;
  check(choose_route_prefer(c, 2, 1) == 0, "prefer wl0 without a lease: auto (ej0)");
  check(choose_route_prefer(c, 2, 7) == 0, "prefer an index out of range: auto");

  /* --- Inet$DefaultRoute: the text ------------------------------------ */
  {
    choose_policy_t pol;
    check(choose_policy(NULL, &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "unset: auto");
    check(choose_policy("", &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "empty: auto");
    check(choose_policy(" auto ", &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "auto");
    check(choose_policy("prefer wl0", &pol) && pol.mode == CHOOSE_ROUTE_PREFER &&
          strcmp(pol.ifname, "wl0") == 0, "prefer wl0");
    check(choose_policy("Fixed 192.168.0.1", &pol) && pol.mode == CHOOSE_ROUTE_FIXED &&
          pol.gateway == IP(192, 168, 0, 1), "fixed 192.168.0.1, any case");
    check(!choose_policy("fixed", &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "fixed alone: auto");
    check(!choose_policy("fixed 192.168.0", &pol) && pol.mode == CHOOSE_ROUTE_AUTO,
          "fixed with a bad address: auto");
    check(!choose_policy("prefer", &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "prefer alone: auto");
    check(!choose_policy("prefer ej0 wl0", &pol) && pol.mode == CHOOSE_ROUTE_AUTO,
          "a word too many: auto");
    check(!choose_policy("sometimes", &pol) && pol.mode == CHOOSE_ROUTE_AUTO, "unknown: auto");
  }

  /* --- name servers: the variables ------------------------------------- */
  {
    uint32_t    a = 0, got[CHOOSE_SERVERS];
    choose_if_t i = ej0();
    check(choose_parse_servers("192.168.0.254 192.168.1.1", got, CHOOSE_SERVERS) == 2 &&
          got[0] == IP(192, 168, 0, 254) && got[1] == IP(192, 168, 1, 1), "two servers");
    check(choose_parse_servers(" 1.1.1.1,8.8.8.8  1.1.1.1 bad 9.9.9.9 4.4.4.4", got,
                               CHOOSE_SERVERS) == 3 && got[2] == IP(9, 9, 9, 9),
          "commas, a repeat and a bad word skipped, three at most");
    check(choose_parse_servers("", got, CHOOSE_SERVERS) == 0, "none");
    check(choose_parse_address(" 192.168.0.1 ", &a) && a == IP(192, 168, 0, 1), "a gateway");
    check(!choose_parse_address("192.168.0.1 10.0.0.1", &a), "two gateways: none");
    check(!choose_override_servers(&i, "") && i.ndns == 1 && i.dns[0] == IP(192, 168, 0, 254),
          "Inet$ej0$Resolvers empty: the lease's servers stay");
    check(choose_override_servers(&i, "1.1.1.1 8.8.4.4") && i.ndns == 2 &&
          i.dns[0] == IP(1, 1, 1, 1) && i.dns[1] == IP(8, 8, 4, 4),
          "Inet$ej0$Resolvers set: replaces the lease's");
    c[0] = i; c[1] = wl0();
    n = choose_servers(c, 2, choose_primary(c, 2), s, CHOOSE_SERVERS);
    check(n == 3 && s[0] == IP(1, 1, 1, 1) && s[1] == IP(8, 8, 4, 4) &&
          s[2] == IP(192, 168, 1, 1), "the replacement ranked as the lease's were");
    check(choose_sets_resolvers(NULL) && choose_sets_resolvers("") &&
          choose_sets_resolvers("   "), "Inet$ResolversFixed unset or blank: elect sets them");
    check(!choose_sets_resolvers("yes") && !choose_sets_resolvers(" 1"),
          "Inet$ResolversFixed set: elect leaves Inet$Resolvers alone");
  }

  printf("choosetest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
