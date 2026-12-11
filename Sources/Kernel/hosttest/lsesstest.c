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

/* lsesstest: h.loginrule, the login session's rules (Doc.Plans.
 * FastUserSwitching 3.2), on the host: where a start, a chain and a fork
 * take a task's session from, which values may be given, and who may set
 * one.  The kernel's own self-test (c.testlsess) checks the same on the
 * machine with real tasks. */

#include <stdio.h>

#include "loginrule.h"

static int failures, checks;

#define CHECK(cond, ...) do { checks++; \
  if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                 printf("\n"); } \
} while (0)

int main(void)
{
  /* login_session_for_start(has_starter, starter, console, as_root, given, value, chain) */
  CHECK(login_session_for_start(true, 3, 1, false, false, 0, false) == 3,
        "a task's start takes its starter's");
  CHECK(login_session_for_start(false, 0, 1, false, false, 0, false) == 1,
        "a start with no calling task takes the console's");
  CHECK(login_session_for_start(false, 0, 0, false, false, 0, false) == 0,
        "nobody logged in: the machine's");
  CHECK(login_session_for_start(false, 0, 1, true, false, 0, false) == 0,
        "root's ids asked for (rd, the self-test run): the machine's");
  CHECK(login_session_for_start(true, 3, 1, true, false, 0, false) == 0,
        "root's ids asked for by a task's privileged start: the machine's");
  CHECK(login_session_for_start(true, 3, 1, false, true, 5, false) == 5,
        "bit 10 replaces the starter's");
  CHECK(login_session_for_start(false, 0, 1, false, true, 5, false) == 5,
        "bit 10 replaces the console's");
  CHECK(login_session_for_start(false, 0, 1, true, true, 5, false) == 5,
        "bit 10 with root's ids: the session given");
  CHECK(login_session_for_start(true, 3, 1, false, true, 5, true) == 3,
        "a chain is the same task: bit 10 does not move it");
  CHECK(login_session_for_start(true, 3, 9, false, false, 0, true) == 3,
        "a chain keeps its own, whatever the console's");
  for (uint32_t s = 0; s < 20; s++)
    CHECK(login_session_for_fork(s) == s, "a fork keeps %u", (unsigned)s);
  CHECK(login_session_valid(0) && login_session_valid(1) && login_session_valid(65535),
        "0 to 65535 are sessions");
  CHECK(!login_session_valid(65536) && !login_session_valid(0xFFFFFFFFull) &&
          !login_session_valid(0xFFFFFFFFFFFFFFFFull),
        "above 65535 is not (OS_Process 25's -1 reads, it never sets)");
  CHECK(login_session_may_set(true) && !login_session_may_set(false),
        "privileged code sets; a program, root or not, does not");
  /* A chain of starts, forks and chains from a session given once never
   * leaves it, whatever the console's does meanwhile. */
  {
    uint32_t s = login_session_for_start(false, 0, 1, false, true, 2, false), console = 1;

    for (int i = 0; i < 1000; i++) {
      console = (console + 1) % 4;
      switch (i % 3) {
      case 0: s = login_session_for_start(true, s, console, false, false, 0, false); break;
      case 1: s = login_session_for_fork(s); break;
      default: s = login_session_for_start(true, s, console, false, false, 0, true); break;
      }
    }
    CHECK(s == 2, "a thousand starts, forks and chains stay in session 2 (got %u)",
          (unsigned)s);
  }
  printf("lsesstest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
