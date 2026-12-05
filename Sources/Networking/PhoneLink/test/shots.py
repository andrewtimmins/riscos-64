#!/usr/bin/env python3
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
#
# shots.py <dir>: work/shots/send-*.txt (test/c/sendshots.c) drawn by
# Configure's test.netrender: "-classic" in 5.30's palette, "-modern"
# in Paper's light palette and again as "-dark" by netrender's Paper
# dark (DARK=1: Themes.ModernDark's palette, button faces, hairlines);
# the program's own sprites from SPRITES (mkapp's PNGs).  A host
# drawing, near the Wimp's, not the board's screen.
import glob, importlib.machinery, importlib.util, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
NETRENDER = os.path.join(HERE, "..", "..", "..", "SystemRes", "DesktopBoot", "Configure", "test", "netrender")


def load(cards, dark=False):
    os.environ["CARDS"] = "1" if cards else "0"
    os.environ["DARK"] = "1" if dark else "0"      # netrender's Paper dark: palette, faces, hairlines
    loader = importlib.machinery.SourceFileLoader("netrender%d%d" % (cards, dark), NETRENDER)
    spec = importlib.util.spec_from_loader(loader.name, loader)
    m = importlib.util.module_from_spec(spec)
    loader.exec_module(m)
    return m


def main():
    d = sys.argv[1]
    classic, modern, darkr = load(False), load(True), load(True, True)
    n = 0
    for p in sorted(glob.glob(os.path.join(d, "send-*.txt"))):
        if "-dark" in p:
            continue
        if "-modern" in p:
            modern.draw(p)
            dark = p.replace("-modern", "-dark")
            shutil.copy(p, dark)
            darkr.draw(dark)
            n += 2
        else:
            classic.draw(p)
            n += 1
    print("shots: %d pictures" % n)


if __name__ == "__main__":
    main()
