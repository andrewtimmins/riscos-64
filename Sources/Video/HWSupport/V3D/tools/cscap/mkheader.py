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
# mkheader.py <capture> <mesa log> <out>: h.v7shaders from what cscap
# captured on the board (its v7shaders.h, both grids of each shader) and
# Mesa's own dump (V3D_DEBUG=cs,qpu: each shader's QPU listing, whose
# uniform reads say how long its stream is).  Checks that the two
# captures of a shader agree (code and every word not a parameter or a
# buffer), that cfg 0-2 and 4 are the grid's and cfg 3 the same, then
# writes one entry a shader: code, cfg 3, cfg 5's flags and the stream.
import re, sys

cap, log, outp = sys.argv[1:4]
text = open(cap).read()
blocks = re.findall(r"/\* (v7s_\w+): dispatched (\d+) x (\d+) \*/\n"
                    r"static const uint32_t \w+_cfg\[7\] = \{([^}]*)\};\n"
                    r"static const uint32_t \w+_code\[\d+\] = \{([^}]*)\};\n"
                    r"static const v7u_t \w+_unif\[\] = \{(.*?)\n\};", text, re.S)
counts = []
sec = None
for line in open(log, errors="replace"):
    if re.match(r"MESA_SHADER_COMPUTE prog \S+ QPU:", line):
        sec = [0, 0]; counts.append(sec); continue
    if line.startswith("MESA_SHADER"):
        sec = None; continue
    if sec is not None and line.strip():
        sec[1] += 1
        if "unif" in line:
            sec[0] += 1
assert len(counts) == len(blocks), (len(counts), len(blocks))

def words(s):
    return [int(w, 16) for w in re.findall(r"0x([0-9A-Fa-f]+)u", s)]

def unif(s):
    out = []
    for m in re.finditer(r"\{ (V7U_\w+), (0x[0-9A-Fa-f]+u|\d+) \}", s):
        k, v = m.group(1), m.group(2)
        v = int(v.rstrip("u"), 0)
        out.append((k, v))
    return out

shaders = {}
for (name, nx, ny, cfg, code, uni), (nunif, ninst) in zip(blocks, counts):
    cfg, code, uni = words(cfg), words(code)[:2 * ninst], unif(uni)[:nunif]
    nx, ny = int(nx), int(ny)
    assert cfg[0] == nx << 16 and cfg[1] == ny << 16 and cfg[2] == 1 << 16, (name, cfg)
    assert cfg[4] == nx * ny, (name, cfg[4])
    # A word inside the destination's BO (69632 bytes: 64 KB and Mesa's
    # guard page) is its address; the source's is 135168.
    fixed = []
    for k, v in uni:
        fixed.append((k, v))
    shaders.setdefault(name, []).append((cfg, code, fixed))

rx = re.compile(r"\{ V7U_CONST, (0x[0-9A-Fa-f]+)u \},\s+/\* in a BO of (\d+) bytes at &([0-9A-F]+)")
# Buffer words again, from the comments (unif() kept only the numbers).
def kinds(s, n):
    out = []
    for line in s.split("\n"):
        m = re.search(r"\{ (V7U_\w+), (0x[0-9A-Fa-f]+u|\d+) \}", line)
        if not m:
            continue
        k, v = m.group(1), int(m.group(2).rstrip("u"), 0)
        b = rx.search(line)
        if b:
            size, base = int(b.group(2)), int(b.group(3), 16)
            assert v == base, line
            k = {69632: "V7U_DST", 135168: "V7U_SRC"}[size]
            v = 0
        out.append((k, v))
    return out[:n]

shaders = {}
for (name, nx, ny, cfg, code, uni), (nunif, ninst) in zip(blocks, counts):
    shaders.setdefault(name, []).append((words(cfg), words(code)[:2 * ninst], kinds(uni, nunif)))

with open(outp, "w") as f:
    f.write("""/* h.v7shaders: the V3D 7.1 2D engine's compute shaders as Mesa 25.2.8's
 * v3d compiler made them on the Pi 5 (tools/cscap: shaders.h, the GLSL;
 * cscap.c, the capture; mkheader.py, this file).  Generated: do not edit.
 *
 * Each: the QPU code (8 bytes an instruction), cfg 3 (workgroup size 16,
 * one a supergroup) and cfg 5's flags (Mesa's threading and segment
 * bits, under the code's address), and the uniform stream: a word Mesa
 * put there (V7U_CONST), parameter n of the shader's list in shaders.h
 * (V7U_PARAM), or the destination's or source's GPU address (V7U_DST,
 * V7U_SRC).  cfg 0-2 are the grid (x, y, 1 workgroups << 16), cfg 4 the
 * workgroups in all (checked against both captures). */

""")
    for name, caps in shaders.items():
        (c0, code0, u0), (c1, code1, u1) = caps
        assert c0[3] == c1[3] and (c0[5] & 7) == (c1[5] & 7), name
        n = min(len(code0), len(code1))
        assert code0 == code1, name + " code differs between the two captures"
        for (k0, v0), (k1, v1) in zip(u0, u1):
            assert k0 == k1 and (k0 != "V7U_CONST" or v0 == v1), (name, k0, v0, k1, v1)
        f.write("static const uint32_t %s_code[%d] = {\n" % (name, len(code0)))
        for i in range(0, len(code0), 6):
            f.write("\t" + " ".join("0x%08Xu," % w for w in code0[i:i + 6]) + "\n")
        f.write("};\n")
        f.write("static const v7u_t %s_unif[%d] = {\n" % (name, len(u0)))
        for k, v in u0:
            f.write("\t{ %s, 0x%08Xu },\n" % (k, v) if k == "V7U_CONST" else "\t{ %s, %d },\n" % (k, v))
        f.write("};\n")
        f.write("#define %s_CFG3 0x%08Xu\n#define %s_CFG5 0x%Xu\n\n" % (name.upper(), c0[3], name.upper(), c0[5] & 7))
