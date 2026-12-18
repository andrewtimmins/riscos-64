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
"""readxkb: which character is on which key in an xkeyboard-config symbols
file (its own includes followed; level3, compose and the like, which name
no characters, left out), as HID usage -> [four levels]: a UCS code, a
dead key's accent name, or None.  Keysym names are turned into UCS codes
by xorgproto's keysymdef.h.  Shared by tools.convertxkb and
test.checklayouts.  The facts only are taken: which character a key
gives; the files' licences are recorded in Licensing.IntKeyLayouts."""

import os
import re

# Ours made this way: name -> (file, section, title, keyboard number).
LAYOUTS = {
    "UKExtended": ("gb", "extd", "United Kingdom (extended)", 73),
    "USAIntl": ("us", "intl", "United States (international, dead keys)", 74),
    "Ireland": ("ie", "basic", "Irish", 22),
    "Portugal": ("pt", "basic", "Portuguese", 8),
    "SwissFrench": ("ch", "fr", "Swiss French", 75),
    "Poland": ("pl", "basic", "Polish (programmer's)", 76),
    "Czech": ("cz", "basic", "Czech", 77),
}

USAGE = {"TLDE": [0x35], "AE11": [0x2D], "AE12": [0x2E], "AD11": [0x2F], "AD12": [0x30],
         "AC10": [0x33], "AC11": [0x34], "BKSL": [0x31, 0x32], "AB08": [0x36], "AB09": [0x37],
         "AB10": [0x38], "LSGT": [0x64], "SPCE": [0x2C]}
for i in range(10):
    USAGE["AE%02d" % (i + 1)] = [0x1E + i]
for row, letters in (("AD", "qwertyuiop"), ("AC", "asdfghjkl"), ("AB", "zxcvbnm")):
    for i, l in enumerate(letters):
        USAGE["%s%02d" % (row, i + 1)] = [0x04 + ord(l) - ord("a")]

DEAD = {"grave": "grave", "acute": "acute", "circumflex": "circumflex", "tilde": "tilde",
        "macron": "macron", "breve": "breve", "abovedot": "dotabove", "diaeresis": "diaeresis",
        "abovering": "ring", "doubleacute": "doubleacute", "caron": "caron",
        "cedilla": "cedilla", "ogonek": "ogonek", "stroke": "stroke"}

_keysyms = None


def keysyms(d):
    global _keysyms
    if _keysyms is None:
        _keysyms = {}
        for line in open(os.path.join(d, "keysymdef.h"), encoding="latin-1"):
            m = re.match(r"#define XK_(\w+)\s+0x([0-9a-fA-F]+)\s*/\*[ (]*U\+([0-9A-Fa-f]+)", line)
            if m:
                _keysyms[m.group(1)] = int(m.group(3), 16)
                continue
            # An alias (guillemotleft for guillemetleft): Latin-1's keysyms
            # are their own codes, Unicode's &1000000 plus theirs.
            m = re.match(r"#define XK_(\w+)\s+0x([0-9a-fA-F]+)", line)
            if m:
                v = int(m.group(2), 16)
                if 0x20 <= v <= 0xFF or 0x1000100 <= v <= 0x110FFFF:
                    _keysyms.setdefault(m.group(1), v if v <= 0xFF else v - 0x1000000)
    return _keysyms


def keysym(d, name):
    if name in ("NoSymbol", ""):
        return None
    if name.startswith("dead_"):
        return DEAD.get(name[5:], "?" + name)
    m = re.match(r"^U([0-9A-Fa-f]{4,6})$", name)
    if m:
        return int(m.group(1), 16)
    if len(name) == 1:
        return ord(name)
    k = keysyms(d).get(name)
    if k is None:
        return "?" + name
    return k


def sections(d, f):
    text = open(os.path.join(d, f), encoding="utf-8").read()
    text = re.sub(r"//[^\n]*", "", text)
    out, default = {}, None
    for m in re.finditer(r'((?:\w+\s+)*)xkb_symbols\s+"([^"]+)"\s*\{', text):
        depth, i = 1, m.end()
        while depth:
            depth += {"{": 1, "}": -1}.get(text[i], 0)
            i += 1
        out[m.group(2)] = text[m.end():i - 1]
        if "default" in m.group(1):
            default = m.group(2)
    return out, default


def read(d, f, section=None, keys=None):
    if keys is None:
        keys = {}
    secs, default = sections(d, f)
    body = secs[section or default]
    for st in body.split(";"):
        st = st.strip()
        m = re.match(r'^(?:augment\s+|override\s+)?include\s+"([^"(]+)(?:\(([^)]+)\))?"', st)
        if m:
            if os.path.exists(os.path.join(d, m.group(1))):
                read(d, m.group(1), m.group(2), keys)
            continue
        m = re.match(r"^(replace\s+)?(?:override\s+|augment\s+)?key\s+<(\w+)>\s*\{(.*)\}$", st, re.S)
        if not m or m.group(2) not in USAGE:
            continue
        inner = m.group(3)
        lists = re.findall(r"\[([^\]]*)\]", inner)
        if not lists:
            continue
        syms = [s.strip() for s in lists[0].split(",")]
        typ = re.search(r'type(?:\[\w+\])?\s*=\s*"([^"]+)"', inner)
        for usage in USAGE[m.group(2)]:
            old = keys.get(usage, {"levels": [None] * 4, "type": None})
            levels = list(old["levels"])
            for v, s in enumerate(syms[:4]):
                c = keysym(d, s)
                if c is not None or m.group(1):
                    levels[v] = c
            keys[usage] = {"levels": levels, "type": typ.group(1) if typ else old["type"]}
    return keys


def one_case(c, upper):
    if not isinstance(c, int):
        return None
    s = chr(c).upper() if upper else chr(c).lower()
    return ord(s) if len(s) == 1 and s != chr(c) else None


def layout(d, f, section):
    """usage -> (levels, caps) as our files have them: a case pair on a
    level pair is Caps Lock's (xkb's ALPHABETIC types); any other cased
    character becomes its capital with Caps Lock (libxkbcommon's Lock
    transformation)."""
    out = {}
    for usage, k in read(d, f, section).items():
        levels = k["levels"]
        caps = [None] * 4
        for a in (0, 2):
            lo, hi = levels[a], levels[a + 1]
            if isinstance(lo, int) and isinstance(hi, int) and one_case(lo, True) == hi:
                caps[a], caps[a + 1] = hi, lo
            else:
                for v in (a, a + 1):
                    caps[v] = one_case(levels[v], True)
        out[usage] = (levels, caps)
    return out
