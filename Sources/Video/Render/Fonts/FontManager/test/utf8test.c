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


/* utf8test: a UTF8 font's reading of a byte string (c.encoding,
 * font_next_char).  Whole UTF-8 characters are read as they are; a byte
 * that does not start one is its RISC OS Latin-1 character (KernelLib
 * h.alphabet), one byte, and the bytes after it are read again, so a
 * name made under a Latin1 alphabet is shown whole under UTF8 (tlatin1,
 * 18/12/2026: "Caf" &E9 was "Caf", "&DCn&EFc&F8d&E9" was "ncd"). */

#include <stdio.h>
#include <string.h>

#include "font.h"

static int failures;

static void check(const char *what, const char *bytes, const unsigned *want, size_t n)
{
  font_t         f;
  const uint8_t *at = (const uint8_t *)bytes, *end = at + strlen(bytes);
  size_t         i = 0;

  memset(&f, 0, sizeof f);
  f.ucs = true;
  while (at < end && i < n + 1) {
    unsigned c = font_next_char(&f, &at, 1);

    if (i >= n || c != want[i]) {
      printf("FAIL %s: character %zu is &%X, wanted &%X\n", what, i, c,
             i < n ? want[i] : 0u);
      failures++;
      return;
    }
    i++;
  }
  if (i != n || at != end) {
    printf("FAIL %s: %zu characters, wanted %zu\n", what, i, n);
    failures++;
    return;
  }
  printf("ok   %s\n", what);
}

int main(void)
{
  static const unsigned cafe[] = { 'C', 'a', 'f', 0xE9 };
  static const unsigned unicode[] = { 0xDC, 'n', 0xEF, 'c', 0xF8, 'd', 0xE9 };
  static const unsigned resume[] = { 'R', 0xE9, '-', 's', 'u', 'm', 0xE9 };
  static const unsigned euro[] = { 0x20AC, '5', 0x2026, 0x83 };
  static const unsigned copy[] = { 0xE9, 0xA9, 't' };
  static const unsigned over[] = { 0xC0, 0xAF, 'x' };
  static const unsigned tail[] = { 'a', 0xC3 };
  static const unsigned cjk[] = { 0x65E5, 0x1F600, 0xE9 };
  font_t         latin;
  const uint8_t *at = (const uint8_t *)"\xE9";

  check("Latin-1 Caf&E9", "Caf\xE9", cafe, 4);
  check("Latin-1 &DCn&EFc&F8d&E9", "\xDCn\xEF" "c\xF8" "d\xE9", unicode, 7);
  check("UTF-8 R&C3&A9-sum&C3&A9", "R\xC3\xA9-sum\xC3\xA9", resume, 7);
  check("RISC OS Latin-1 &80 5 &8C &83", "\x80" "5\x8C\x83", euro, 4);
  check("lead then continuation then ASCII", "\xE9\xA9t", copy, 3);
  check("overlong C0 AF as two bytes", "\xC0\xAFx", over, 3);
  check("lead cut off at the end", "a\xC3", tail, 2);
  check("UTF-8 CJK, emoji, then Latin-1", "\xE6\x97\xA5\xF0\x9F\x98\x80\xE9", cjk, 3);

  /* A font in its own order is given bytes, as before. */
  memset(&latin, 0, sizeof latin);
  if (font_next_char(&latin, &at, 1) != 0xE9) {
    printf("FAIL a Latin1 font's byte\n");
    failures++;
  } else
    printf("ok   a Latin1 font's byte\n");

  printf("%s\n", failures == 0 ? "utf8test: all passed" : "utf8test: FAILED");
  return failures != 0;
}
