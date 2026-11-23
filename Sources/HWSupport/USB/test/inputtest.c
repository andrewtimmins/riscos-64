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

/* inputtest: c.inputmerge on the host.  Two keyboards pressing at once,
 * the same key on both, one taken away while the other types, and a
 * mouse's button with a touchpad's. */

#include <stdio.h>
#include <string.h>

#include "inputmerge.h"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  }
}

static inputmerge_t  m;
static input_event_t ev[INPUT_EVENTS_MAX];

static unsigned hold(unsigned src, const unsigned *keys, unsigned n)
{
  uint32_t k[INPUT_KEY_WORDS] = { 0 };
  uint8_t  first[16];

  for (unsigned i = 0; i < n; i++) {
    input_key_set(k, keys[i]);
    first[i] = (uint8_t)keys[i];
  }
  return inputmerge_set(&m, src, k, first, n, ev);
}

int main(void)
{
  enum { KBD1 = 0, KBD2 = 1, MOUSE = 4, PAD = 5 };
  unsigned a = 0x3C, shift = 0x4C, b = 0x5A, menu = 0x71, n;

  memset(&m, 0, sizeof m);

  n = hold(KBD1, (unsigned[]){ shift, a }, 2);
  check(n == 2 && ev[0].down && ev[0].key == shift && ev[1].down && ev[1].key == a,
        "keyboard 1: Shift then A go down, in the report's order");
  n = hold(KBD2, (unsigned[]){ b }, 1);
  check(n == 1 && ev[0].down && ev[0].key == b, "keyboard 2 pressing B at once: B down");
  n = hold(KBD2, (unsigned[]){ b, shift }, 2);
  check(n == 0, "keyboard 2's Shift too: no second KeyDown for a key already down");
  n = hold(KBD1, (unsigned[]){ a }, 1);
  check(n == 0, "keyboard 1 letting go of Shift while keyboard 2 holds it: no KeyUp");
  n = hold(KBD2, (unsigned[]){ b }, 1);
  check(n == 1 && !ev[0].down && ev[0].key == shift, "the last Shift let go: Shift up");

  /* Keyboard 2 taken away while keyboard 1 types. */
  n = hold(KBD2, (unsigned[]){ 0 }, 0);
  check(n == 1 && !ev[0].down && ev[0].key == b, "keyboard 2 taken away: its B goes up");
  check(inputmerge_held(&m, a), "and keyboard 1's A stays down");
  n = hold(KBD1, (unsigned[]){ a, b }, 2);
  check(n == 1 && ev[0].down && ev[0].key == b, "keyboard 1 goes on typing: B down");

  /* A mouse's Menu with the touchpad's (and the Pine key's, keyboard 1). */
  n = hold(MOUSE, (unsigned[]){ menu }, 1);
  check(n == 1 && ev[0].down && ev[0].key == menu, "the mouse's Menu down");
  n = hold(PAD, (unsigned[]){ menu }, 1);
  check(n == 0, "the touchpad's Menu too: still one press");
  n = hold(MOUSE, (unsigned[]){ 0 }, 0);
  check(n == 0, "the mouse lets go while the touchpad holds: no release yet");
  n = hold(PAD, (unsigned[]){ 0 }, 0);
  check(n == 1 && !ev[0].down && ev[0].key == menu, "the touchpad lets go: Menu up");

  printf("inputtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
