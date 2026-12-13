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
# mkrender.py <clif A> <clif B> <out>: h.v7rshaders, the render path's
# shaders and their uniform templates, from two glcap captures (A at
# 128x128, B at 256x64 with other parameters: V3D_DEBUG=clif of Mesa
# 25.2.8 on the Pi 5).  Each job's GL shader state record names its
# shaders' code and uniforms; the code is copied, the uniform words that
# differ between A and B are checked to be the ones the engine fills
# (the frame's size and the operation's parameters), the rest kept.
import re, struct, sys

def load(p):
    t = open(p, errors="replace").read()
    ops = {}
    for m in re.finditer(r"=== glcap: (\w+) ===(.*?)(?==== glcap|\Z)", t, re.S):
        bufs = {}
        for mm in re.finditer(r"@buffer (\w+)_0x([0-9a-f]+)\n(?:(?!@buffer)[^\n]*\n)*?@format binary[^\n]*\n((?:0x[0-9a-f]{8} ?\s*)+)", m.group(2)):
            bufs[int(mm.group(2), 16)] = [int(w, 16) for w in re.findall(r"0x([0-9a-f]{8})", mm.group(3))]
        b = re.search(r"@add_bin 0\n.*?/\* 0x([0-9a-f]+) \*/", m.group(2), re.S)
        ops[m.group(1)] = (bufs, int(b.group(1), 16))
    return ops

def word(bufs, a):
    for base, ws in bufs.items():
        if base <= a < base + 4 * len(ws):
            return ws[(a - base) // 4]
    raise KeyError(hex(a))

def record(bufs, bcl):
    def w0(a):
        try:
            return word(bufs, a)
        except KeyError:
            return 0
    raw = b"".join(w0(bcl + 4 * i).to_bytes(4, "little") for i in range(40))
    i = raw.find(bytes([64]), 0x60)
    rec = int.from_bytes(raw[i + 1:i + 5], "little") & ~31
    return [word(bufs, rec + 4 * k) for k in range(12)]

A, B = load(sys.argv[1]), load(sys.argv[2])
f = lambda w: struct.unpack("<f", struct.pack("<I", w))[0]
# The parameters of each uniform stream: word index -> name (checked).
PARAMS = {
    "BLEND":  {2: "force", 4: "ga"},
    "FILL":   {2: "r", 3: "g", 4: "b", 5: "a", 6: "ga"},
    "SHADOW": {2: "orgx", 3: "orgy", 4: "box0", 5: "box1", 6: "box2", 7: "box3", 9: "sz", 10: "ga"},
    "VS":     {0: "halfw64", 3: "halfh64"},
    "CS":     {3: "halfw64", 4: "halfh64"},
}
code_base = None
out = []
streams = {}
for op in ("BLEND", "FILL", "SHADOW"):
    (ba, bcla), (bb, bclb) = A[op], B[op]
    ra, rb = record(ba, bcla), record(bb, bclb)
    assert ra[:8] == rb[:8] and ra[9:12] == rb[9:12], op
    fs, fsu, vs, vsu, cs, csu = ra[2], ra[3], ra[4], ra[5], ra[6], ra[7]
    nfs = (vsu - fsu) // 4 if vsu > fsu else None
    lens = {"FS": nfs, "VS": (csu - vsu) // 4, "CS": 10}
    for kind, ua, ub, n in (("FS", fsu, rb[3], lens["FS"]), ("VS", vsu, rb[5], lens["VS"]), ("CS", csu, rb[7], 10)):
        wa = [word(ba, ua + 4 * i) for i in range(n)]
        wb = [word(bb, ub + 4 * i) for i in range(n)]
        key = op if kind == "FS" else kind
        params = PARAMS[key]
        for i, (x, y) in enumerate(zip(wa, wb)):
            if x != y:
                assert i in params, (op, kind, i, hex(x), hex(y))
        streams[key] = (wa, params)
    streams[op + "_rec"] = ra
    code_base = 0x01053060
# The code: from the first FS to the end of the last dump's shader buffer.
bufs, _ = A["SHADOW"]
cb = max(b for b in bufs if b <= 0x01053060 < b + 4 * len(bufs[b]))
codews = bufs[cb][(0x01053060 - cb) // 4:]
o = open(sys.argv[3], "w")
o.write("""/* h.v7rshaders: the V3D 7.1 2D engine's render path, its shaders and their
 * uniform templates as Mesa 25.2.8's v3d driver made them on the Pi 5
 * (tools/glcap: glcap.c the GL ES draws, mkrender.py this file, from two
 * captures at different sizes and parameters).  Generated: do not edit.
 *
 * The code is one blob, each shader at its offset; the GL shader state
 * record's first two words and the attribute record are Mesa's; a
 * stream's words are kept but for the parameters (named), which the
 * engine fills (c.v7rnd). */

""")
o.write("static const uint32_t v7r_code[%d] = {\n" % len(codews))
for i in range(0, len(codews), 6):
    o.write("\t" + " ".join("0x%08Xu," % w for w in codews[i:i + 6]) + "\n")
o.write("};\n")
def off(a):
    return (a & ~7) - 0x01053060
for op in ("BLEND", "FILL", "SHADOW"):
    r = streams[op + "_rec"]
    o.write("#define V7R_%s_FS 0x%Xu   /* code offset; flags %u */\n" % (op, off(r[2]), r[2] & 7))
    o.write("#define V7R_%s_FS_FLAGS %uu\n" % (op, r[2] & 7))
r = streams["BLEND_rec"]
o.write("#define V7R_VS 0x%Xu\n#define V7R_VS_FLAGS %uu\n#define V7R_CS 0x%Xu\n#define V7R_CS_FLAGS %uu\n" %
        (off(r[4]), r[4] & 7, off(r[6]), r[6] & 7))
o.write("static const uint32_t v7r_record[2] = { 0x%08Xu, 0x%08Xu };\n" % (r[0], r[1]))
o.write("static const uint32_t v7r_attr[3] = { 0x%08Xu, 0x%08Xu, 0x%08Xu };\n" % (r[9], r[10], r[11]))
for key in ("BLEND", "FILL", "SHADOW", "VS", "CS"):
    ws, params = streams[key]
    o.write("static const uint32_t v7r_%s_unif[%d] = {\n" % (key.lower(), len(ws)))
    for i, w in enumerate(ws):
        o.write("\t0x%08Xu,%s\n" % (w, "  /* %s */" % params[i] if i in params else ""))
    o.write("};\n")
o.close()
