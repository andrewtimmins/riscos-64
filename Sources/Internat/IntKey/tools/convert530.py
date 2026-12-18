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
"""convert530: our layout files (Doc.Interface.Keyboard, "Layout files")
from 5.30's InternationalKeyboard layouts (Castle Technology Ltd, Apache
2.0): each one's key, Shift, Alt and Alt+Shift lines, Alt becoming AltGr,
its bracket-tagged capital pairs becoming Caps Lock's, by low-level key
number turned into HID usage (USB c.keymap keymap_low_level, usbkboard's
mapping_table).

  tools/convert530.py <5.30 IntKey directory> <output directory>
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from read530 import read_layout, LAYOUTS   # noqa: E402

HEADER = """# {title}: a keyboard layout for RISC OS 8's InternationalKeyboard
# (Doc.Interface.Keyboard, "Layout files").  Made by tools.convert530 from
# RISC OS 5.30's InternationalKeyboard layout.{src} (Copyright Castle
# Technology Ltd, Apache License 2.0); 5.30's Alt is AltGr here.
"""


def token(c, caps=None):
    def one(c):
        if c is None:
            return "-"
        if isinstance(c, str):
            return "dead:" + c
        if 0x21 <= c <= 0x7E and chr(c) not in "-/#":
            return chr(c)
        return "U+%04X" % c
    t = one(c)
    if caps is not None:
        t += "/" + one(caps)
    return t


def main():
    src, out = sys.argv[1], sys.argv[2]
    for name, (srcname, title, number, xkb) in LAYOUTS.items():
        keys = read_layout(src, srcname)
        lines = [HEADER.format(title=title, src=srcname), "Name     %s" % name,
                 "Title    %s" % title, "Keyboard %d" % number, "XKB      %s" % xkb,
                 "Source   RISC OS 5.30 InternationalKeyboard layout.%s (Apache 2.0)" % srcname, ""]
        for usage in sorted(keys):
            levels, caps = keys[usage]
            flag = ""
            c = list(caps)
            if c[0] is not None and c[0] == levels[1] and c[1] == levels[0]:
                flag, c[0], c[1] = "C", None, None
            if c[2] is not None and c[2] == levels[3] and c[3] == levels[2]:
                flag, c[2], c[3] = flag + ("C" if flag else "C2"), None, None
            words = [token(levels[v], c[v]) for v in range(4)]
            lines.append(("Key %02X   " % usage + " ".join("%-8s" % w for w in words) + " " + flag).rstrip())
        with open(os.path.join(out, name), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
