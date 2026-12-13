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
# cldecode.py <v3d_packet.xml> <clif> [ver]: the binning and render lists
# of each job in a CLIF dump (Mesa's V3D_DEBUG=clif) decoded with Mesa's
# packet descriptions (src/broadcom/cle/v3d_packet.xml, MIT) for V3D 7.1,
# and the structs a list points at named where the dump has them.
import re, sys
import xml.etree.ElementTree as ET

xmlp, clifp = sys.argv[1:3]
ver = int(sys.argv[3]) if len(sys.argv) > 3 else 71

def num(v):
    return int(v[:-1]) * 8 if v.endswith("b") else int(v, 0)

def ok(e):
    lo = int(e.get("min_ver", "0")); hi = int(e.get("max_ver", "999"))
    return lo <= ver <= hi

root = ET.parse(xmlp).getroot()
packets = {}
structs = {}
for p in root.iter("packet"):
    if not ok(p):
        continue
    fields = [(f.get("name"), num(f.get("start")), num(f.get("size")), f.get("type"), f.get("minus_one"))
              for f in p.iter("field") if ok(f)]
    bits = max([s + z for _, s, z, _, _ in fields], default=0)
    length = 1 + (bits + 7) // 8
    subid = None
    for f in p.iter("field"):
        if f.get("name") == "sub-id" and ok(f):
            subid = int(f.get("default", "0"))
    packets.setdefault(int(p.get("code")), []).append((p.get("name"), p.get("cl", ""), length, fields, subid))
for s in root.iter("struct"):
    if ok(s):
        fields = [(f.get("name"), num(f.get("start")), num(f.get("size")), f.get("type"), f.get("minus_one"))
                  for f in s.iter("field") if ok(f)]
        structs[s.get("name")] = fields

def getbits(b, start, size):
    v = int.from_bytes(b, "little")
    return (v >> start) & ((1 << size) - 1)

def show(fields, b, indent="    "):
    out = []
    for name, start, size, typ, m1 in fields:
        if name.startswith("Pad") or name.startswith("pad"):
            continue
        v = getbits(b, start, size)
        if typ == "address":
            v <<= 32 - size
            out.append("%s%s: &%08X" % (indent, name, v))
        elif typ == "float":
            import struct as st
            out.append("%s%s: %g" % (indent, name, st.unpack("<f", v.to_bytes(4, "little"))[0]))
        else:
            if m1:
                v += 1
            out.append("%s%s: %d (&%X)" % (indent, name, v, v))
    return out

text = open(clifp, errors="replace").read()
# Buffers: name -> (base, bytes)
bufs = {}
for m in re.finditer(r"@buffer (\w+)_0x([0-9a-f]+)\n@format binary /\* \[\w+\+0x0+\] \*/\n((?:0x[0-9a-f]{8} ?\s*)+)", text):
    name, base, data = m.group(1), int(m.group(2), 16), m.group(3)
    words = [int(w, 16) for w in re.findall(r"0x([0-9a-f]{8})", data)]
    bufs[(name, base)] = b"".join(w.to_bytes(4, "little") for w in words)

def at(addr):
    for (n, base), data in bufs.items():
        if base <= addr < base + len(data):
            return data[addr - base:]
    return None

lists, shaders = [], []

def decode(addr, end, kind, label):
    print("--- %s list &%08X..&%08X" % (label, addr, end))
    data = at(addr)
    if data is None:
        print("    (not in the dump)")
        return
    i = 0
    while addr + i < end and i < len(data):
        code = data[i]
        cands = packets.get(code, [])
        cands = [c for c in cands if c[1] in ("", kind)] or cands
        if not cands:
            print("  &%08X: unknown packet %d" % (addr + i, code))
            break
        c = cands[0]
        if len(cands) > 1:
            sub = data[i + 1] & 7
            for cc in cands:
                if cc[4] == sub:
                    c = cc
        name, _, length, fields, _ = c
        body = data[i + 1:i + length]
        print("  &%08X: %s (%d bytes) %s" % (addr + i, name, length, body.hex()))
        for line in show(fields, body):
            print(line)
        if name == "Start Address of Generic Tile List":
            lists.append((getbits(body, 0, 32), getbits(body, 32, 32)))
        if name == "GL Shader State":
            shaders.append(getbits(body, 0, 32) & ~31)
        i += length
        if code in (0,):
            break

for m in re.finditer(r"=== glcap: (\w+) ===(.*?)(?==== glcap|\Z)", text, re.S):
    op, body = m.group(1), m.group(2)
    print("=================== %s" % op)
    bufs.clear()
    for mm in re.finditer(r"@buffer (\w+)_0x([0-9a-f]+)\n(?:(?!@buffer)[^\n]*\n)*?@format binary /\* \[\w+\+0x0+\] \*/\n((?:0x[0-9a-f]{8} ?\s*)+)", body):
        words = [int(w, 16) for w in re.findall(r"0x([0-9a-f]{8})", mm.group(3))]
        bufs[(mm.group(1), int(mm.group(2), 16))] = b"".join(w.to_bytes(4, "little") for w in words)
    b = re.search(r"@add_bin 0\n.*?/\* 0x([0-9a-f]+) \*/\n.*?/\* 0x([0-9a-f]+) \*/", body, re.S)
    r = re.search(r"@add_render 0\n.*?/\* 0x([0-9a-f]+) \*/\n.*?/\* 0x([0-9a-f]+) \*/", body, re.S)
    if b:
        decode(int(b.group(1), 16), int(b.group(2), 16), "B", "bin")
    if r:
        decode(int(r.group(1), 16), int(r.group(2), 16), "R", "render")
    for a, e in lists:
        decode(a, e, "R", "generic tile")
    for a in shaders:
        d = at(a)
        print("--- GL Shader State Record at &%08X" % a)
        if d is not None:
            print("    " + d[:80].hex())
            for line in show(structs["GL Shader State Record"], d[:64]):
                print(line)
            for line in show(structs["GL Shader State Attribute Record"], d[64:80], "      attr "):
                print(line)
    lists.clear()
    shaders.clear()
