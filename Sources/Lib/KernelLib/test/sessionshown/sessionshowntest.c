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

/* sessionshowntest.c: h.sessionshown on the build machine.  The cases
 * are what phase 5 of Doc.Plans.FastUserSwitching relies on: what of a
 * session not at the screen is muted, silent or withheld, and never the
 * machine's; and a value kept for each login session (CPUPerf's mode),
 * the shown session's in force, each session's own, gone when it ends. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../h/sessionshown"

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

/* CPUPerf's rule: the mode in force is the shown session's, else the
 * system's. */
static int in_force(sessionvalues_t *t, uint32_t shown, int system)
{
  int32_t s = sessionvalues_get(t, shown, -1);

  return s >= 0 ? (int)s : system;
}

int main(void)
{
  sessionvalues_t t;

  /* The rule. */
  check(!session_hidden(0, 0), "nobody signed in: nothing hidden");
  check(!session_hidden(0, 3), "the machine's (session 0) never hidden");
  check(!session_hidden(3, 0), "nobody shown (log-in window): nothing hidden");
  check(!session_hidden(3, 3), "the session shown is not hidden");
  check(session_hidden(3, 4), "another session's is hidden");
  check(session_hidden(65535, 1), "the highest session id is hidden when another is shown");

  /* A sound stream of session A muted while B is shown, heard when A is
   * shown again; the machine's system sound heard throughout. */
  {
    uint32_t shown_seq[] = { 1, 2, 2, 1 };
    bool     a_heard[4], sys_heard[4];

    for (int i = 0; i < 4; i++) {
      a_heard[i] = !session_hidden(1, shown_seq[i]);
      sys_heard[i] = !session_hidden(0, shown_seq[i]);
    }
    check(a_heard[0] && !a_heard[1] && !a_heard[2] && a_heard[3],
          "A's stream: heard, muted while B is shown, heard again");
    check(sys_heard[0] && sys_heard[1] && sys_heard[2] && sys_heard[3],
          "the machine's stream heard throughout");
  }

  /* Values per session. */
  memset(&t, 0, sizeof t);
  check(sessionvalues_get(&t, 5, -1) == -1, "no value: none");
  check(!sessionvalues_set(&t, 0, 2, -1), "session 0 has no slot (the module keeps its own)");
  check(sessionvalues_set(&t, 1, 2, -1), "session 1 sets Powersave");
  check(sessionvalues_set(&t, 2, 1, -1), "session 2 sets Performance");
  check(sessionvalues_get(&t, 1, -1) == 2 && sessionvalues_get(&t, 2, -1) == 1,
        "each session reads its own");
  check(in_force(&t, 1, 0) == 2, "session 1 shown: its mode in force");
  check(in_force(&t, 2, 0) == 1, "session 2 shown: its mode in force");
  check(in_force(&t, 3, 0) == 0, "session 3 shown (none of its own): the system's");
  check(sessionvalues_set(&t, 1, 0, -1) && sessionvalues_get(&t, 1, -1) == 0,
        "session 1 changes its own in place");
  check(sessionvalues_set(&t, 1, -1, -1) && sessionvalues_get(&t, 1, -1) == -1,
        "session 1 goes back to the system's");
  check(sessionvalues_get(&t, 2, -1) == 1, "session 2's untouched by session 1's");
  check(sessionvalues_set(&t, 7, -1, -1), "taking out a value never set is fine");
  check(sessionvalues_drop(&t, 2) && sessionvalues_get(&t, 2, -1) == -1,
        "session 2 signed out: its value gone");
  check(!sessionvalues_drop(&t, 2), "dropping it again: it had none");
  for (uint32_t s = 10; s < 10 + SESSIONVALUES_SLOTS; s++)
    (void)sessionvalues_set(&t, s, 1, -1);
  check(!sessionvalues_set(&t, 99, 1, -1), "a full table refuses a ninth session");
  check(sessionvalues_set(&t, 10, 2, -1) && sessionvalues_get(&t, 10, -1) == 2,
        "a full table still changes a session's own");
  check(sessionvalues_drop(&t, 11) && sessionvalues_set(&t, 99, 1, -1),
        "a slot freed by a sign-out is taken by the next");
  sessionvalues_clear(&t);
  check(sessionvalues_get(&t, 10, -1) == -1 && sessionvalues_get(&t, 99, -1) == -1,
        "cleared: none left");
  /* Ids are never reused until a restart (Users h.sesstable), but a slot
   * must not leak a dropped session's value to a new one. */
  (void)sessionvalues_set(&t, 20, 2, -1);
  (void)sessionvalues_drop(&t, 20);
  check(sessionvalues_get(&t, 21, -1) == -1, "a new session does not inherit an old one's slot value");

  printf("sessionshowntest: %d failed\n", failures);
  return failures != 0;
}
