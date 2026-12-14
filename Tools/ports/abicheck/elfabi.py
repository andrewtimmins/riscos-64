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
"""The dynamic ABI of a 64-bit little-endian ELF file, read in Python from
its section headers (no host tools, nothing run): soname, NEEDED, RUNPATH,
the versions it defines and needs, and its dynamic symbols with their
versions.  Used on untrusted files: every offset is bounds-checked and any
damage gives None."""

import struct

SHT_DYNAMIC, SHT_DYNSYM = 6, 11
SHT_VERDEF, SHT_VERNEED, SHT_VERSYM = 0x6ffffffd, 0x6ffffffe, 0x6fffffff
STT = {0: "NOTYPE", 1: "OBJECT", 2: "FUNC", 3: "SECTION", 4: "FILE", 5: "COMMON", 6: "TLS", 10: "IFUNC"}


def _cstr(b, i):
    if i < 0 or i >= len(b):
        return ""
    j = b.find(b"\0", i)
    return b[i:j if j >= 0 else len(b)].decode("utf-8", "replace")


def parse(data):
    """dict(type, soname, needed, runpath, rpath, interp, verdef, verneed
    {file: [versions]}, defs {name: [versions or ""]}, undefs [[name,
    version, file, type, weak]]), or None if data is not a 64-bit LE ELF
    file with section headers."""
    try:
        return _parse(data)
    except (struct.error, IndexError, ValueError, KeyError):
        return None


def _parse(d):
    if len(d) < 64 or d[:4] != b"\x7fELF" or d[4] != 2 or d[5] != 1:
        return None
    e_type, e_machine = struct.unpack_from("<HH", d, 16)
    phoff, shoff = struct.unpack_from("<QQ", d, 32)
    phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from("<HHHHH", d, 54)
    out = {"type": {1: "REL", 2: "EXEC", 3: "DYN"}.get(e_type, str(e_type)), "machine": e_machine,
           "soname": None, "needed": [], "runpath": [], "rpath": [], "interp": None,
           "verdef": [], "verneed": {}, "defs": {}, "undefs": []}
    for i in range(min(phnum, 256)):
        p = phoff + i * phentsize
        p_type, _, p_off, _, _, p_filesz = struct.unpack_from("<IIQQQQ", d, p)
        if p_type == 3 and p_off + p_filesz <= len(d):
            out["interp"] = _cstr(d[p_off:p_off + p_filesz], 0)
    if not shoff or shoff + shnum * shentsize > len(d):
        return out
    secs = []
    for i in range(shnum):
        o = shoff + i * shentsize
        name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from("<IIQQQQIIQQ", d, o)
        secs.append((typ, off, size, link, info, entsize))

    def body(s):
        _, off, size, _, _, _ = s
        if off + size > len(d):
            raise ValueError("section past the end")
        return d[off:off + size]

    def strtab(idx):
        return body(secs[idx]) if 0 <= idx < len(secs) else b""

    dyn = next((s for s in secs if s[0] == SHT_DYNAMIC), None)
    if dyn:
        b, st = body(dyn), strtab(dyn[3])
        for i in range(0, len(b) - 15, 16):
            tag, val = struct.unpack_from("<qQ", b, i)
            if tag == 0:
                break
            if tag == 1:
                out["needed"].append(_cstr(st, val))
            elif tag == 14:
                out["soname"] = _cstr(st, val)
            elif tag == 29:
                out["runpath"] += [x for x in _cstr(st, val).split(":") if x]
            elif tag == 15:
                out["rpath"] += [x for x in _cstr(st, val).split(":") if x]
    vnames = {}          # version index -> (name, file or None)
    for s in secs:
        if s[0] == SHT_VERDEF:
            b, st = body(s), strtab(s[3])
            o = 0
            for _ in range(s[4] or 4096):
                if o + 20 > len(b):
                    break
                ver, flags, ndx, cnt, h, aux, nxt = struct.unpack_from("<HHHHIII", b, o)
                if cnt and o + aux + 8 <= len(b):
                    nm = _cstr(st, struct.unpack_from("<I", b, o + aux)[0])
                    vnames[ndx & 0x7fff] = (nm, None)
                    if not flags & 1:            # VER_FLG_BASE: the soname
                        out["verdef"].append(nm)
                if not nxt:
                    break
                o += nxt
        elif s[0] == SHT_VERNEED:
            b, st = body(s), strtab(s[3])
            o = 0
            for _ in range(s[4] or 4096):
                if o + 16 > len(b):
                    break
                ver, cnt, fl, aux, nxt = struct.unpack_from("<HHIII", b, o)
                f = _cstr(st, fl)
                a = o + aux
                for _ in range(cnt):
                    if a + 16 > len(b):
                        break
                    h, flags, other, nm, anext = struct.unpack_from("<IHHII", b, a)
                    v = _cstr(st, nm)
                    vnames[other & 0x7fff] = (v, f)
                    out["verneed"].setdefault(f, []).append(v)
                    if not anext:
                        break
                    a += anext
                if not nxt:
                    break
                o += nxt
    dsym = next((s for s in secs if s[0] == SHT_DYNSYM), None)
    vsym = next((s for s in secs if s[0] == SHT_VERSYM), None)
    if dsym:
        b, st = body(dsym), strtab(dsym[3])
        vb = body(vsym) if vsym else b""
        n = len(b) // 24
        for i in range(1, n):
            st_name, st_info, st_other, st_shndx, st_value, st_size = struct.unpack_from("<IBBHQQ", b, i * 24)
            name = _cstr(st, st_name)
            if not name:
                continue
            bind, typ = st_info >> 4, STT.get(st_info & 15, str(st_info & 15))
            vi = struct.unpack_from("<H", vb, i * 2)[0] if len(vb) >= i * 2 + 2 else 1
            hidden = bool(vi & 0x8000)
            ver, vfile = vnames.get(vi & 0x7fff, ("", None)) if (vi & 0x7fff) > 1 else ("", None)
            if st_shndx == 0:
                if bind in (1, 2):
                    out["undefs"].append([name, ver, vfile, typ, bind == 2])
            elif bind in (1, 2, 10) and not hidden and (st_other & 3) in (0, 3):
                # A hidden (non-default) version is skipped by our loader's
                # lookup (dynlink.c: versym >= 0), as by glibc's unversioned one.
                out["defs"].setdefault(name, []).append(ver)
    return out


def is_elf(head):
    return head[:4] == b"\x7fELF"
