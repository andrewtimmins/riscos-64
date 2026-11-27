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

/* ethertest: a USB Ethernet link's rate as far as the Configure Network
 * page.  c.ether gives DCI4Stats a type from the rate its driver agreed
 * (h.dci dci_type_for_mbps) and the Internet module's INETCTL_LINKS turns
 * the type back into Mb/s (dci_type_mbps).  It holds the 27/11/2026
 * fault: an RTL8156 at 2.5 Gb/s (cdce, *EJInfo "2500 Mb/s") was shown
 * as 1000 Mb/s, or 100 Mb/s before that, because neither end had a type
 * faster than 1000BASE-T. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "dci.h"

static unsigned checks, failures;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("ethertest: FAILED: %s\n", what);
  }
}

/* What the page is given for a link the driver agreed at mbps: the type
 * asked with or without STATS_EXTENDED_TYPES, as Mb/s. */
static uint32_t shown(unsigned mbps, bool extended)
{
  return dci_type_mbps(dci_type_for_mbps(mbps, extended ? STATS_EXTENDED_TYPES : 0u));
}

int main(void)
{
  static const unsigned rates[] = { 10, 100, 1000, 2500, 5000, 10000 };
  char                  what[80];

  /* The Internet module asks with the bit: every rate comes through. */
  for (unsigned i = 0; i < sizeof rates / sizeof rates[0]; i++) {
    snprintf(what, sizeof what, "%u Mb/s shown as %u", rates[i], rates[i]);
    check(shown(rates[i], true) == rates[i], what);
  }
  check(dci_type_for_mbps(2500, STATS_EXTENDED_TYPES) == ST_TYPE_2500BASET, "2500: type 30");
  check(dci_type_for_mbps(5000, STATS_EXTENDED_TYPES) == ST_TYPE_5GBASET, "5000: type 31");
  check(dci_type_for_mbps(10000, STATS_EXTENDED_TYPES) == ST_TYPE_10GBASET, "10000: type 32");

  /* A caller that does not ask (5.30's clients, DHCP) sees no new type. */
  check(dci_type_for_mbps(2500, 0) == ST_TYPE_1000BASET, "2500, old caller: 1000BASE-T");
  check(dci_type_for_mbps(10000, 0) == ST_TYPE_1000BASET, "10000, old caller: 1000BASE-T");
  check(dci_type_for_mbps(1000, 0) == ST_TYPE_1000BASET, "1000, old caller: 1000BASE-T");
  check(dci_type_for_mbps(100, 0) == ST_TYPE_100BASETX, "100, old caller: 100BASE-TX");
  check(dci_type_for_mbps(10, 0) == ST_TYPE_10BASET, "10, old caller: 10BASE-T");
  check(shown(2500, false) == 1000, "2500, old caller: 1000 Mb/s");

  /* A rate not yet said (a CDC adaptor before its ConnectionSpeedChange):
   * 100BASE-TX, as EtherUSB's c.net. */
  check(dci_type_for_mbps(0, STATS_EXTENDED_TYPES) == ST_TYPE_100BASETX, "unknown: 100BASE-TX");

  /* Types that say no rate: 802.11's, and none. */
  check(dci_type_mbps(ST_TYPE_80211_2G4) == 0 && dci_type_mbps(ST_TYPE_80211_6G) == 0, "802.11: 0");
  check(dci_type_mbps(0) == 0, "type 0: 0");
  check(dci_type_mbps(20) == 1000 && dci_type_mbps(23) == 1000 && dci_type_mbps(12) == 100 &&
        dci_type_mbps(1) == 10, "TCPIPLibs' other wired types");

  printf("ethertest: %u checks, %u failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
