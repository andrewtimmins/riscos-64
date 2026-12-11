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

/* sessionblockstest.c: h.sessionblocks on the build machine.  The cases
 * are what the desktop modules rely on (Doc.Plans.FastUserSwitching
 * 14.9): each session finds its own block and never another's; the
 * machine's is slot 0; a session's block survives its desktop ending
 * until a new session needs the slot, and is then handed back to be
 * freed; a full table shares the machine's; a session coming back finds
 * the block it had. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../h/sessionblocks"

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

typedef struct {
  uint32_t owner;                         /* what a module would keep: whose it is */
  char     backdrop[32];
} block_t;

static block_t *made(uint32_t owner, const char *backdrop)
{
  block_t *b = calloc(1, sizeof *b);

  b->owner = owner;
  snprintf(b->backdrop, sizeof b->backdrop, "%s", backdrop);
  return b;
}

int main(void)
{
  sessionblocks_t t;
  block_t        *machine = made(0, "machine"), *a = made(1, "A's"), *b = made(2, "B's");
  void           *old = (void *)1;
  block_t        *got;

  (void)old;

  memset(&t, 0, sizeof t);
  check(sessionblocks_find(&t, 1) == NULL && sessionblocks_find(&t, 0) == NULL,
        "a table not made finds nothing");
  sessionblocks_init(&t, machine);
  check(sessionblocks_find(&t, 0) == machine, "session 0 (the machine's) is slot 0");
  check(sessionblocks_find(&t, 1) == NULL, "a session with no block finds none");
  check(sessionblocks_find_or_machine(&t, 1) == machine, "and falls back to the machine's");

  check(sessionblocks_add(&t, 1, a, &old) && old == NULL, "A's block put in, nothing handed back");
  check(sessionblocks_add(&t, 2, b, &old) && old == NULL, "B's block put in");
  got = sessionblocks_find(&t, 1);
  check(got == a && strcmp(got->backdrop, "A's") == 0, "A finds A's block (A's backdrop)");
  got = sessionblocks_find(&t, 2);
  check(got == b && strcmp(got->backdrop, "B's") == 0, "B finds B's block, never A's");
  check(sessionblocks_find(&t, 0) == machine, "the machine's is untouched");

  {
    block_t *again = made(1, "A's second");

    check(!sessionblocks_add(&t, 1, again, &old) && old == NULL &&
              sessionblocks_find(&t, 1) == a,
          "a second block for A is refused: A keeps the one it has");
    free(again);
  }
  check(!sessionblocks_add(&t, 0, made(0, "x"), &old), "the machine's slot is never added to");

  /* A's desktop ends: the block stays until a new session needs room. */
  sessionblocks_end(&t, 1);
  check(sessionblocks_find(&t, 1) == a, "A's desktop ended: its block is still found");
  {
    block_t *a_back = made(1, "A again");

    check(!sessionblocks_add(&t, 1, a_back, &old) && sessionblocks_find(&t, 1) == a,
          "A's desktop restarted: it finds the block it had");
    free(a_back);
  }
  sessionblocks_end(&t, 1);

  /* Fill the table: sessions 3 to 7 take the five free slots. */
  for (uint32_t s = 3; s <= 7; s++) {
    block_t *n = made(s, "more");

    if (!sessionblocks_add(&t, s, n, &old) || old != NULL) {
      check(false, "a free slot is taken before an ended session's");
      break;
    }
  }
  check(sessionblocks_find(&t, 7) != NULL && sessionblocks_find(&t, 1) == a,
        "seven sessions and the machine fill the table; A's ended block is kept meanwhile");
  {
    block_t *nine = made(8, "eight"), *ten = made(10, "ten");

    check(sessionblocks_add(&t, 8, nine, &old) && old == a,
          "the eighth session takes the ended A's slot, and A's block is handed back to free");
    check(sessionblocks_find(&t, 1) == NULL && sessionblocks_find(&t, 8) == nine,
          "A is found no more; session 8 finds its own");
    check(!sessionblocks_add(&t, 10, ten, &old) && old == NULL,
          "a full table with nobody ended refuses another");
    check(sessionblocks_find_or_machine(&t, 10) == machine, "which shares the machine's");
    check(sessionblocks_find(&t, 2) == b, "B is untouched throughout");
    free(ten);
  }

  {
    unsigned n = 0;

    for (unsigned i = 0; i < SESSIONBLOCKS_SLOTS; i++)
      if (sessionblocks_at(&t, i) != NULL)
        n++;
    check(n == SESSIONBLOCKS_SLOTS && sessionblocks_session_at(&t, 0) == 0,
          "sessionblocks_at walks every block, the machine's first");
  }

  printf("sessionblockstest: %d failed\n", failures);
  return failures != 0;
}
