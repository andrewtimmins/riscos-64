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

/* icontexttest.c: how much of an icon's text the Wimp copies (c.icontext),
 * against what 32-bit RISC OS reads: twelve bytes in the block, an
 * indirected text to its terminator, a writable one no further than its
 * buffer less the terminator (s.Wimp04 pushfontstring, s.CnPCaret
 * wscp_clamp_length).  It was cut at 63 bytes before 29/11/2026. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wimp.h"

static int failed;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAIL", what);
  if (!ok)
    failed = 1;
}

static wimp_icon_t icon(uint32_t flags, const char *text, uint32_t size)
{
  wimp_icon_t i;

  memset(&i, 0, sizeof i);
  i.flags = IF_TEXT | flags;
  if ((flags & IF_INDIRECTED) != 0) {
    i.data[0] = 0;                        /* not used here: text passed in */
    i.data[1] = 0;
    i.data[2] = size;
  } else {
    memcpy(i.data, text, strlen(text) < 12 ? strlen(text) : 12);
  }
  return i;
}

int main(void)
{
  const uint32_t writable = 15u << IF_BUTTON_SHIFT;
  char           text[6000];
  size_t         room, n;
  wimp_icon_t    i;
  wimp_win_t     w;
  char          *slots[3] = { NULL, NULL, NULL };

  /* 200 characters, display only: all of them, whatever the buffer says. */
  memset(text, 'a', 200);
  text[200] = 0;
  i = icon(IF_INDIRECTED, text, 201);
  check(wimp_icon_text_span(&i, text, &room) == 200 && room == 0,
        "200-character indirected text copied in full");
  i = icon(IF_INDIRECTED, text, 10);
  check(wimp_icon_text_span(&i, text, &room) == 200,
        "display-only text read to its terminator, not its buffer size (bignum)");

  /* A control character ends it. */
  text[70] = 13;
  check(wimp_icon_text_span(&i, text, &room) == 70, "Return terminates at 70");
  text[70] = 'a';

  /* An unterminated run stops at the cap. */
  memset(text, 'b', sizeof text - 1);
  text[sizeof text - 1] = 0;
  check(wimp_icon_text_span(&i, text, &room) == WIMP_ICON_TEXT_MAX,
        "unterminated text capped at WIMP_ICON_TEXT_MAX");

  /* Writable, a buffer of 100: at most 99 and room for 100. */
  i = icon(IF_INDIRECTED | writable, text, 100);
  n = wimp_icon_text_span(&i, text, &room);
  check(n == 99 && room == 100, "writable 100-byte buffer: 99 characters, room 100");
  i = icon(IF_INDIRECTED | writable, "", 0);
  memset(text, 'c', 300);
  text[300] = 0;
  check(wimp_icon_text_span(&i, text, &room) == 300 && room == 0,
        "writable with buffer size 0: bounded by the terminator only");

  /* In the block: twelve bytes, no terminator needed. */
  i = icon(0, "abcdefghijklmnop", 0);
  check(wimp_icon_text_span(&i, (const char *)i.data, &room) == 12, "block text: 12 bytes");
  i = icon(writable, "abc", 0);
  check(wimp_icon_text_span(&i, (const char *)i.data, &room) == 3 && room == 12,
        "writable block text: room 12");

  /* The copies: their own blocks, replaced and freed. */
  memset(&w, 0, sizeof w);
  w.text = slots;
  w.icon_room = 3;
  memset(text, 'd', 200);
  text[200] = 0;
  check(wimp_icon_set_text(&w, 0, text, 200, 0) && strlen(w.text[0]) == 200,
        "a 200-character copy");
  check(wimp_icon_set_text(&w, 1, "hello", 5, 100) && strcmp(w.text[1], "hello") == 0,
        "a writable copy");
  /* typing up to the room must not overrun: write into it to the limit
   * (AddressSanitizer catches it when it would) */
  memset(w.text[1], 'e', 99);
  w.text[1][99] = 0;
  w.text[1][100] = 0;
  check(strlen(w.text[1]) == 99, "the writable copy holds its whole buffer");
  check(wimp_icon_set_text(&w, 0, w.text[0], 3, 0) && strcmp(w.text[0], "ddd") == 0,
        "set from its own copy");
  check(!wimp_icon_set_text(&w, 3, "x", 1, 0), "an icon out of range is refused");
  wimp_icon_drop_texts(&w);
  check(w.text[0] == NULL && w.text[1] == NULL && w.text[2] == NULL, "all copies freed");

  puts(failed ? "FAILED" : "all passed");
  return failed;
}
