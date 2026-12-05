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
# in Paper's light palette and again as "-dark" in the ModernDark
# palette (Themes.ModernDark.Palette: the window 1E1E22, cards 2C2C31,
# text white).  A host drawing, near the Wimp's, not the board's screen.
import glob, importlib.machinery, importlib.util, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
NETRENDER = os.path.join(HERE, "..", "..", "..", "SystemRes", "DesktopBoot", "Configure", "test", "netrender")
DARK = [(44, 44, 49), (30, 30, 34), (37, 37, 41), (74, 74, 82), (116, 116, 124), (160, 160, 168),
        (200, 200, 206), (240, 240, 244), (110, 158, 234), (232, 192, 64), (76, 191, 112), (240, 88, 94),
        (44, 44, 49), (86, 176, 126), (240, 154, 68), (47, 79, 127)]


def load(cards):
    os.environ["CARDS"] = "1" if cards else "0"
    loader = importlib.machinery.SourceFileLoader("netrender%d" % cards, NETRENDER)
    spec = importlib.util.spec_from_loader(loader.name, loader)
    m = importlib.util.module_from_spec(spec)
    loader.exec_module(m)
    return m


def main():
    d = sys.argv[1]
    classic, modern = load(False), load(True)
    n = 0
    for p in sorted(glob.glob(os.path.join(d, "send-*.txt"))):
        if "-modern" in p:
            modern.draw(p)
            dark = p.replace("-modern", "-dark")
            shutil.copy(p, dark)
            modern.WIMP = DARK
            modern.draw(dark)
            modern.WIMP = load(True).WIMP
            n += 2
        else:
            classic.draw(p)
            n += 1
    print("shots: %d pictures" % n)


if __name__ == "__main__":
    main()
