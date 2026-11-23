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
"""unhide.py <archive in> <archive out> <regex>: a copy of a static
archive in which every defined global or weak symbol whose name matches
<regex> (Python re, whole name) has default visibility instead of hidden
(lib/shared, mkso -u; tshared 23/11/2026).

A library built static with -fvisibility=hidden marks its public API for
export only when it builds its shared library (poppler-glib's
POPPLER_PUBLIC, for one), so linked whole into a shared object it exports
nothing.  The archive's ELF members are patched where they lie (st_other's
low two bits; nothing moves), so the copy is the same archive otherwise.
Reads and writes only the two files; runs nothing."""
import re
import struct
import sys


def patch_elf(buf, off, size, pat):
    """Patch the ELF64 little-endian relocatable at buf[off:off+size];
    returns how many symbols were made default."""
    if buf[off:off + 4] != b"\x7fELF" or buf[off + 4] != 2 or buf[off + 5] != 1:
        return 0
    shoff, = struct.unpack_from("<Q", buf, off + 0x28)
    shentsize, shnum = struct.unpack_from("<HH", buf, off + 0x3A)
    n = 0
    for i in range(shnum):
        sh = off + shoff + i * shentsize
        sh_type, = struct.unpack_from("<I", buf, sh + 4)
        if sh_type != 2:                      # SHT_SYMTAB
            continue
        sym_off, sym_size, link, _, entsize = struct.unpack_from("<QQIIQ", buf, sh + 0x18)
        strsh = off + shoff + link * shentsize
        str_off, = struct.unpack_from("<Q", buf, strsh + 0x18)
        for j in range(sym_size // entsize):
            s = off + sym_off + j * entsize
            name, info, other, shndx = struct.unpack_from("<IBBH", buf, s)
            bind = info >> 4
            if bind not in (1, 2) or shndx == 0 or (other & 3) != 2:   # global/weak, defined, hidden
                continue
            e = buf.index(b"\0", off + str_off + name)
            if pat.fullmatch(buf[off + str_off + name:e].decode("latin-1")):
                buf[s + 5] = other & ~3
                n += 1
    return n


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    src, dst, rx = sys.argv[1:]
    pat = re.compile(rx)
    buf = bytearray(open(src, "rb").read())
    if buf[:8] != b"!<arch>\n":
        sys.exit("unhide: %s is not an archive" % src)
    pos, n = 8, 0
    while pos + 60 <= len(buf):
        size = int(buf[pos + 48:pos + 58].decode().strip())
        name = buf[pos:pos + 16].decode("latin-1").strip()
        data = pos + 60
        if name.startswith("#1/"):            # BSD long name: not made by GNU ar
            sys.exit("unhide: BSD archive names are not handled")
        n += patch_elf(buf, data, size, pat)
        pos = data + size + (size & 1)
    open(dst, "wb").write(buf)
    print("unhide: %d symbols made default in %s" % (n, dst))
    if n == 0:
        sys.exit("unhide: nothing matched %s" % rx)


main()
