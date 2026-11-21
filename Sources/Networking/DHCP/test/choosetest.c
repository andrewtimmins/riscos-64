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
 * merged. */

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

  printf("choosetest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
