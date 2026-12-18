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
"""read530: a 5.30 InternationalKeyboard layout file read (its Doc.
FileFormat), as HID usage -> ([alone, Shift, Alt, Alt+Shift], [Caps Lock's
of each]); a character is its UCS code, a dead key its accent's name, None
nothing.  Shared by tools.convert530 and test.checklayouts."""

import os
import re

# Ours: name -> (5.30 file, title, OS_Byte 71 keyboard number, XKB name).
LAYOUTS = {
    "UK": ("UK", "United Kingdom", 1, "gb"),
    "USA": ("USA", "United States", 48, "us"),
    "Germany": ("Germany", "German", 7, "de"),
    "France": ("France", "French (AZERTY)", 6, "fr"),
    "Belgium": ("Belgium", "Belgian", 31, "be"),
    "Netherlands": ("Netherlands", "Dutch", 34, "nl"),
    "Switzerland": ("Switzerland", "Swiss German", 35, "ch"),
    "Spain": ("Spain", "Spanish", 5, "es"),
    "Italy": ("Italy", "Italian", 4, "it"),
    "Denmark": ("Denmark", "Danish", 14, "dk"),
    "Norway": ("Norway", "Norwegian", 15, "no"),
    "Sweden": ("Swed-Finl", "Swedish", 11, "se"),
    "Finland": ("Swed-Finl", "Finnish", 12, "fi"),
    "Iceland": ("Iceland", "Icelandic", 16, "is"),
    "Canada": ("Canada", "Canadian multilingual", 19, "ca(multix)"),
    "LatinAm": ("LatinAm", "Latin American", 28, "latam"),
    "Wales": ("Wales", "Welsh", 36, "gb"),
    "Turkey": ("Turkey", "Turkish", 20, "tr"),
    "Esperanto": ("Esperanto", "Esperanto", 9, "epo"),
    "DvorakUK": ("DvorakUK", "Dvorak (UK)", 70, "gb(dvorak)"),
    "DvorakUSA": ("DvorakUSA", "Dvorak (US)", 71, "us(dvorak)"),
    "ColemakUK": ("ColemakUK", "Colemak (UK)", 72, "gb(colemak)"),
}

# USB c.keymap keymap_low_level, inverted: low-level key number -> usages.
LOW_LEVEL = [
    0xFF, 0xFF, 0xFF, 0xFF, 0x3C, 0x52, 0x50, 0x3E, 0x29, 0x3F, 0x40, 0x41, 0x2E, 0x42, 0x43, 0x44,
    0x54, 0x53, 0x2F, 0x30, 0x27, 0x2A, 0x3D, 0x2B, 0x2D, 0x51, 0x28, 0x4F, 0x2C, 0x4E, 0x11, 0x12,
    0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x47, 0x00, 0x1E, 0x26, 0x5F, 0x1B, 0x1C, 0x31,
    0x32, 0x33, 0x33, 0x45, 0x46, 0x10, 0x55, 0x56, 0x57, 0x5D, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
    0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x1F, 0x20, 0x21, 0x34, 0x35, 0x36, 0x64,
    0x62, 0x63, 0x59, 0x22, 0x23, 0x24, 0x3A, 0x4B, 0x67, 0x5A, 0x5B, 0x5C, 0x48, 0x49, 0x4A, 0x37,
    0x38, 0x39, 0x65, 0x66, 0x4D, 0x6A,
]
USAGES = {}
for usage, low in enumerate(LOW_LEVEL):
    if low != 0xFF:
        USAGES.setdefault(low, []).append(usage)

# The character keys: the letters, the number row and the punctuation
# (&04 to &38 but Return, Escape, Backspace and Tab), Space and the key
# beside left Shift.
CHARACTER_USAGES = set(range(0x04, 0x28)) | set(range(0x2C, 0x39)) | {0x64}
KEYPAD_ORDER = [0x23, 0x24, 0x25, 0x37, 0x38, 0x39, 0x3A, 0x48, 0x49, 0x4A, 0x4B, 0x5A, 0x5B,
                0x5C, 0x65, 0x66, 0x67]
ACCENTS = {"GRAVE ACCENT": "grave", "ACUTE ACCENT": "acute", "CIRCUMFLEX ACCENT": "circumflex",
           "TILDE": "tilde", "MACRON": "macron", "BREVE": "breve", "DOT ABOVE": "dotabove",
           "DIAERESIS": "diaeresis", "GREEK DIALYTIKA": "diaeresis", "RING ABOVE": "ring",
           "DOUBLE ACUTE ACCENT": "doubleacute", "CARON": "caron",
           "VERTICAL LINE ABOVE": "tonos", "GREEK TONOS": "tonos", "CEDILLA": "cedilla",
           "OGONEK": "ogonek", "GREEK DIALYTIKA TONOS": "dialytikatonos", "STROKE": "stroke"}

_names = None


def names(src):
    global _names
    if _names is None:
        _names = {}
        for line in open(os.path.join(src, "UniData"), encoding="latin-1"):
            f = line.split(";")
            if len(f) > 1 and not f[1].startswith("<"):
                _names[f[1]] = int(f[0], 16)
            if len(f) > 10 and f[10]:
                _names.setdefault(f[10], int(f[0], 16))
    return _names


def character(src, text):
    """(value, bracket) of one 5.30 character name."""
    text = text.strip()
    bracket = None
    if text[:1] in "[]{}<>()" and len(text) > 1:
        bracket, text = text[0], text[1:]
    if text == "-" or text.startswith("FUNCTION KEY") or text.startswith("SPECIAL KEY"):
        return None, bracket
    if text.startswith("DEAD KEY "):
        return ACCENTS[text[9:]], bracket
    m = re.match(r"CJK UNIFIED IDEOGRAPH-([0-9A-F]+)$", text)
    if m:
        return int(m.group(1), 16), bracket
    return names(src)[text], bracket


PARTNER = {"[": "]", "]": "[", "{": "}", "}": "{", "<": ">", ">": "<", "(": ")", ")": "("}


def read_layout(src, name):
    lines = [l.rstrip("\n") for l in open(os.path.join(src, "layout", name), encoding="latin-1")]
    keys = {}
    i = 0
    layer = None
    while i < len(lines):
        line = lines[i].strip()
        i += 1
        if line.startswith("$Layer"):
            layer = int(line.split()[1])
            if layer != 0:
                raise ValueError("%s: a second layer" % name)
            continue
        if line == "$Keypad":
            for low in KEYPAD_ORDER:
                c, _ = character(src, lines[i].split(";")[0])
                i += 1
                for usage in USAGES.get(low, []):
                    if c is not None:
                        keys[usage] = ([c, c, None, None], [None] * 4)
            continue
        m = re.match(r"^([0-9A-F]{2})( replace)?$", line)
        if layer is None or not m:
            continue
        low = int(m.group(1), 16)
        entries = [character(src, lines[i + k]) for k in range(8)]
        i += 8
        for usage in USAGES.get(low, []):
            if usage not in CHARACTER_USAGES:
                continue
            levels = [entries[v][0] for v in (0, 1, 4, 5)]
            caps = [None] * 4
            for slot, v in enumerate((0, 1, 4, 5)):
                b = entries[v][1]
                if b is None or isinstance(entries[v][0], str):
                    continue
                for e in entries:
                    if e[1] == PARTNER[b]:
                        caps[slot] = e[0]
            if any(l is not None for l in levels):
                keys[usage] = (levels, caps)
    return keys
