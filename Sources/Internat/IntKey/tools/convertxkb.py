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
"""convertxkb: our layout files for the layouts 5.30 has none of, from the
facts in xkeyboard-config's symbols files (which character each key
gives; tools.readxkb, Licensing.IntKeyLayouts).

  tools/convertxkb.py <directory of the symbols files and keysymdef.h> <output directory>
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from readxkb import LAYOUTS, layout   # noqa: E402
from convert530 import token          # noqa: E402

HEADER = """# {title}: a keyboard layout for RISC OS 8's InternationalKeyboard
# (Doc.Interface.Keyboard, "Layout files").  Made by tools.convertxkb from
# which character each key gives in xkeyboard-config's symbols/{f}({s})
# (facts only; Licensing.IntKeyLayouts).
"""


def main():
    d, out = sys.argv[1], sys.argv[2]
    for name, (f, s, title, number) in LAYOUTS.items():
        keys = layout(d, f, s)
        lines = [HEADER.format(title=title, f=f, s=s), "Name     %s" % name, "Title    %s" % title,
                 "Keyboard %d" % number, "XKB      %s(%s)" % (f, s) if s != "basic" else "XKB      %s" % f,
                 "Source   xkeyboard-config symbols/%s(%s), facts only" % (f, s), ""]
        for usage in sorted(keys):
            levels, caps = keys[usage]
            levels = [None if isinstance(c, str) and c.startswith("?") else c for c in levels]
            if usage == 0x2C:
                levels[0] = levels[1] = 0x20
            flag, c = "", list(caps)
            if c[0] is not None and c[0] == levels[1] and c[1] == levels[0]:
                flag, c[0], c[1] = "C", None, None
            if c[2] is not None and c[2] == levels[3] and c[3] == levels[2]:
                flag, c[2], c[3] = flag + ("C" if flag else "C2"), None, None
            if all(l is None for l in levels):
                continue
            words = [token(levels[v], c[v] if not isinstance(levels[v], str) else None) for v in range(4)]
            lines.append(("Key %02X   " % usage + " ".join("%-8s" % w for w in words) + " " + flag).rstrip())
        with open(os.path.join(out, name), "w", encoding="utf-8") as fh:
            fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
