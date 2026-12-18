#!/usr/bin/env python3
#
# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""mkcompose: c.compose, the dead keys' compositions, from 5.30's
InternationalKeyboard Source.Accents (Castle Technology Ltd, Apache 2.0),
list by list as it has them.

  tools/mkcompose.py <5.30 IntKey Source/Accents> > c/compose
"""

import re
import sys

ORDER = ["Grave", "Acute", "Circumflex", "Tilde", "Macron", "Breve", "DotAbove", "Diaeresis",
         "RingAbove", "DoubleAcute", "Caron", "Tonos", "Cedilla", "Ogonek", "DialytikaTonos",
         "Stroke"]

def main():
    text = open(sys.argv[1], encoding="latin-1").read()
    lists = {}
    current = None
    for line in text.splitlines():
        m = re.match(r"^AccentList_(\w+)", line)
        if m:
            current = m.group(1)
            lists[current] = []
            continue
        m = re.match(r"^\s*&\s*&([0-9A-Fa-f]{4}),&([0-9A-Fa-f]{4,6})", line)
        if m and current:
            lists[current].append((int(m.group(1), 16), int(m.group(2), 16)))
    out = sys.stdout
    out.write(open(sys.argv[2]).read() if len(sys.argv) > 2 else "")
    out.write("""
/* compose.c: what a dead key and the next key make (h.layout kl_compose).
 * Made by tools.mkcompose from 5.30's InternationalKeyboard Source.Accents
 * (Castle Technology Ltd, Apache 2.0), list by list: the first pair of
 * each is Space, which gives the accent alone.  Do not edit; run it. */

#include "layout.h"

typedef struct {
  uint32_t base, made;
} pair_t;

""")
    for name in ORDER:
        pairs = lists.get(name, [])
        out.write("static const pair_t %s[] = {\n" % name.lower())
        for i in range(0, len(pairs), 4):
            out.write("  " + " ".join("{ 0x%04X, 0x%04X }," % p for p in pairs[i:i + 4]) + "\n")
        out.write("  { 0, 0 }\n};\n\n")
    out.write("static const pair_t *const lists[KL_ACCENTS] = {\n  NULL,\n")
    for name in ORDER:
        out.write("  %s,\n" % name.lower())
    out.write("""};

uint32_t kl_compose(unsigned accent, uint32_t base)
{
  if (accent == 0 || accent >= KL_ACCENTS)
    return 0;
  for (const pair_t *p = lists[accent]; p->base != 0; p++)
    if (p->base == base)
      return p->made;
  return 0;
}
""")

main()
