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
"""paper4vars.py <gtk4-paper.css> <out>: Paper's GTK 4 rules with every
Paper colour token (@paper_*) put as libadwaita's own CSS variables, or a
mix of them, so that the rules follow light and dark as they change.

The launcher writes the result as the person's gtk-4.0/gtk.css, which GTK
4 loads once, at a program's start.  With the colours fixed there (as
paper.css has them) a running program could not follow the desktop from
light to dark; with them as variables, libadwaita's own palette (which
libadwaita swaps when GSettings' color-scheme changes) and, for a plain
GTK 4 program, the Paper theme's :root (RiscOS-Paper or -PaperDark, which
GTK swaps when GSettings' gtk-theme changes) give them.  Run by mkappsunix
(unixgui_theme)."""
import re
import sys

MIX = "color-mix(in srgb, %s %d%%, transparent)"
TOKENS = {
    "paper_window": "var(--window-bg-color)",
    "paper_view": "var(--view-bg-color)",
    "paper_fg": "var(--window-fg-color)",
    "paper_title_off": "var(--headerbar-backdrop-color)",
    "paper_title": "var(--headerbar-bg-color)",
    "paper_sep": "var(--headerbar-shade-color)",
    "paper_card_edge": "var(--card-shade-color)",
    "paper_card": "var(--card-bg-color)",
    "paper_menu_edge": MIX % ("currentColor", 12),
    "paper_menu": "var(--popover-bg-color)",
    "paper_accent_fg": "var(--accent-fg-color)",
    "paper_accent": "var(--accent-bg-color)",
    "paper_danger": "var(--destructive-bg-color)",
    "paper_ctl_edge": MIX % ("currentColor", 14),
    "paper_ctl_hover": "color-mix(in srgb, var(--window-fg-color) 12%, var(--view-bg-color))",
    "paper_ctl_active": "color-mix(in srgb, var(--window-fg-color) 17%, var(--view-bg-color))",
    "paper_ctl": "color-mix(in srgb, var(--window-fg-color) 7%, var(--view-bg-color))",
    "paper_hover": MIX % ("currentColor", 7),
    "paper_mark_edge": MIX % ("currentColor", 25),
    "paper_thumb_hover": MIX % ("currentColor", 48),
    "paper_thumb": MIX % ("currentColor", 30),
    "paper_tooltip_fg": "var(--popover-fg-color)",
    "paper_tooltip": "var(--popover-bg-color)",
}


def colour(name):
    if name not in TOKENS:
        raise SystemExit("paper4vars: no variable for @%s" % name)
    return TOKENS[name]


def main():
    text = open(sys.argv[1], encoding="utf-8").read()
    # Only the rules: from the first section heading on (the named
    # colours before it are paper.css's, fixed, for older GTK).
    at = text.index("/* --- buttons")
    rules = text[at:]
    # alpha(@token, a) first, as a mix with transparent.
    rules = re.sub(r"alpha\(@(paper_[a-z_]+),\s*([0-9.]+)\)",
                   lambda m: "color-mix(in srgb, %s %d%%, transparent)" % (colour(m.group(1)),
                                                                         round(float(m.group(2)) * 100)),
                   rules)
    rules = re.sub(r"@(paper_[a-z_]+)", lambda m: colour(m.group(1)), rules)
    if "@paper" in rules:
        raise SystemExit("paper4vars: a token left")
    with open(sys.argv[2], "w", encoding="utf-8") as f:
        f.write("/* Paper's GTK 4 rules on libadwaita's variables (UnixGUI-bin/paper4vars.py,\n"
                " * from recipes/gtk3-theme-riscos paper/gtk4-paper.css). */\n")
        f.write(rules)


main()
