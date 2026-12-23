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

/* safetest: h.safelead, when the kernel's watchdog puts the discs back
 * before the hardware's reset, on the host.
 *
 * The Pinebook Pro's cases: the HAL's watchdog at its longest (21691 ms)
 * and *Configure Watchdog 16 (16000 ms), checked once a second from the
 * last pat, as the tick does; a short timeout; an unknown one; and a gap
 * far past the timeout (the count stopped by a sleep), which is never a
 * reset coming. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "safelead.h"

static unsigned checks, failed;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  }
}

/* The first whole second after the last pat at which the tick finds it
 * due, or 0 if it never does in 0 to 60 s. */
static unsigned first_due(uint32_t wait_ms)
{
  for (unsigned s = 0; s <= 60u; s++)
    if (safe_lead_due((uint64_t)s * 1000u, wait_ms))
      return s;
  return 0;
}

int main(void)
{
  /* 21.7 s: due at 17 s, 4.7 s before the reset; still due at 22 s and 23 s,
   * in case a tick was late; not at 24 s. */
  check(first_due(21691u) == 17u, "21691 ms: first due at 17 s");
  check(!safe_lead_due(16000u, 21691u), "21691 ms: not at 16 s");
  check(safe_lead_due(23000u, 21691u), "21691 ms: still due at 23 s (a late tick)");
  check(!safe_lead_due(24000u, 21691u), "21691 ms: not at 24 s (the count was stopped)");
  /* 16 s: due at 11 s. */
  check(first_due(16000u) == 11u, "16000 ms: first due at 11 s");
  check(!safe_lead_due(10999u, 16000u), "16000 ms: not at 10.999 s");
  check(safe_lead_due(17500u, 16000u), "16000 ms: still due at 17.5 s");
  check(!safe_lead_due(17501u, 16000u), "16000 ms: not at 17.501 s");
  /* A short timeout: half of it as the lead. */
  check(first_due(4000u) == 2u, "4000 ms: first due at 2 s");
  check(!safe_lead_due(1999u, 4000u), "4000 ms: not at 1.999 s");
  /* Unknown, and the normal pats a second apart: never. */
  check(first_due(0) == 0 && !safe_lead_due(0, 0), "0 ms: never");
  for (unsigned ms = 0; ms <= 2000u; ms += 100u)
    check(!safe_lead_due(ms, 21691u) && !safe_lead_due(ms, 16000u),
          "a pat a second or two ago: never");
  /* A sleep of minutes with the count stopped: never. */
  check(!safe_lead_due(600000u, 21691u), "600 s with the count stopped: never");
  printf("safetest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
