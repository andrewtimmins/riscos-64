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
"""checklayouts: every layout file, as c.layout reads it (layouttest
dump), held against its source, key by key and level by level: 5.30's
InternationalKeyboard layout (tools.read530) or xkeyboard-config's symbols
(tools.readxkb, test.xkb).  Every file must have a source.

  checklayouts.py <layouttest> <Layouts dir> <5.30 IntKey dir> <xkb dir>
"""

import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import read530   # noqa: E402
import readxkb   # noqa: E402

ACCENT_NAMES = {"dotabove", "ring", "acute", "grave", "circumflex", "tilde", "macron", "breve",
                "diaeresis", "doubleacute", "caron", "tonos", "cedilla", "ogonek",
                "dialytikatonos", "stroke"}
INVARIANT = {0x28: 13, 0x29: 27, 0x2A: 8, 0x4C: 127}


def value(word):
    if word.startswith("dead:"):
        return word[5:]
    v = int(word, 16)
    return None if v == 0 else v


def main():
    tool, layouts, src530, srcxkb = sys.argv[1:5]
    failures = checked = 0
    for name in sorted(os.listdir(layouts)):
        dump = subprocess.run([tool, "dump", os.path.join(layouts, name)], capture_output=True,
                              text=True)
        if dump.returncode != 0:
            print("FAIL %s: %s" % (name, dump.stdout.strip()))
            failures += 1
            continue
        got, number = {}, None
        for line in dump.stdout.splitlines():
            w = line.split()
            if w[0] == "keyboard":
                number = int(w[1])
            elif w[0] != "name":
                got[int(w[0], 16)] = ([value(x) for x in w[1:5]], [value(x) for x in w[5:9]])
        if name in read530.LAYOUTS:
            f, _, want_number, _ = read530.LAYOUTS[name]
            want = read530.read_layout(src530, f)
        elif name in readxkb.LAYOUTS:
            f, s, _, want_number = readxkb.LAYOUTS[name]
            want = readxkb.layout(srcxkb, f, s)
            for u, (l, c) in list(want.items()):
                l = [None if isinstance(x, str) and x not in ACCENT_NAMES else x for x in l]
                c = [None if isinstance(l[v], str) else c[v] for v in range(4)]
                if u == 0x2C:
                    l[0] = l[1] = 0x20
                want[u] = (l, c)
        else:
            print("FAIL %s: no source" % name)
            failures += 1
            continue
        if number != want_number:
            print("FAIL %s: keyboard %s, want %s" % (name, number, want_number))
            failures += 1
        for usage in sorted(set(got) | set(want)):
            if usage in INVARIANT or 0x54 <= usage <= 0x63:
                continue
            # Space is every layout's, a file naming it or not.
            if usage == 0x2C and usage not in want:
                want[usage] = ([0x20, 0x20, None, None], [None] * 4)
            g = got.get(usage, ([None] * 4, [None] * 4))
            w = want.get(usage, ([None] * 4, [None] * 4))
            # Caps Lock giving the level's own character is the same as none.
            gc = [None if g[1][v] == g[0][v] else g[1][v] for v in range(4)]
            wc = [None if w[1][v] == w[0][v] else w[1][v] for v in range(4)]
            checked += 1
            if g[0] != w[0] or gc != wc:
                print("FAIL %s key %02X: %s %s, source %s %s" % (name, usage, g[0], gc, w[0], wc))
                failures += 1
    print("checklayouts: %d keys in %d layouts, %s" % (checked, len(os.listdir(layouts)),
                                                     "FAILED (%d)" % failures if failures else "all as their sources"))
    return 1 if failures else 0


sys.exit(main())
