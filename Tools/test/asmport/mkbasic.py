#!/usr/bin/env python3
"""Make a tokenised BBC BASIC file (program format) from a text listing, for
asmport's test: mkbasic.py listing out.  The one-byte tokens come from
asmport's own table (Tools/asmport/c/asmport), so this is a fixture maker,
not a second source of truth.  Line numbers in GOTO are not encoded."""
import re, sys
import os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "asmport", "c", "asmport"), encoding="latin-1").read()
body = src[src.index("bas_one[129]"):src.index("bas_fn[")]
toks = [(m.group(1), int(m.group(2), 16)) for m in re.finditer(r'"([^"]+)",\s*/\* &([0-9A-F]{2})', body)]
# the function forms of PTR, PAGE, TIME, LOMEM, HIMEM (&8F-&93) are used where a value is wanted;
# statement forms (&CF-&D3) are not needed by the fixtures.
toks = [(w, v) for w, v in toks if v not in (0xCC, 0xCF, 0xD0, 0xD1, 0xD2, 0xD3) and w not in ("OTHERWISE",)]
toks.sort(key=lambda t: -len(t[0]))

def tokenise(text):
    out, i, quote = bytearray(), 0, False
    while i < len(text):
        c = text[i]
        if c == '"':
            quote = not quote; out.append(ord(c)); i += 1; continue
        if not quote:
            for w, v in toks:
                if text.startswith(w, i):
                    out.append(v); i += len(w)
                    if v == 0xF4:                      # REM: the rest is text
                        out += text[i:].encode("latin-1"); i = len(text)
                    break
            else:
                out.append(ord(c)); i += 1
        else:
            out.append(ord(c)); i += 1
    return bytes(out)

prog = bytearray()
for line in open(sys.argv[1], encoding="latin-1"):
    line = line.rstrip("\n")
    m = re.match(r"(\d+) ?(.*)", line)
    n, text = int(m.group(1)), m.group(2)
    t = tokenise(text)
    prog += bytes([13, n >> 8, n & 255, len(t) + 4]) + t
prog += bytes([13, 0xFF])
open(sys.argv[2], "wb").write(prog)
