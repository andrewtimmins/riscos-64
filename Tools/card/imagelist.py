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
"""imagelist: a finished card image's HardDisc, listed for Tools/parity
--images (CardImage 3.1.3): {path: (kind, file type, bytes, SHA-256, uid,
gid, mode)}, path from the disc's root with "/" between names as RISC OS
has them ("/" in a name is shown as "."), kind "dir" or "file".

The HardDisc is the image's last MBR partition (the Pi's 2, the
Pinebook's 3).  ADFS G is read with Tools.adfs gdisc, one file at a time;
FAT32 by mtools into a temporary directory beside the image (it needs room
for the whole disc).
"""
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.realpath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "adfs"))
import gdisc  # noqa: E402

G_TYPE = "da"


def partitions(image):
    out = json.loads(subprocess.run(["sfdisk", "-J", image], capture_output=True, text=True,
                                    check=True).stdout)["partitiontable"]["partitions"]
    return [(int(p["start"]), int(p["size"]), p["type"].lower()) for p in out]


def g_listing(image, start):
    out = {}
    with open(image, "rb") as f:
        c = gdisc.Checker(f, start * 512).load()
        c.check_map()

        def walk(address, prefix):
            head = c.object_read(address, 32)
            size = struct.unpack_from("<I", head, 8)[0]
            b = c.object_read(address, size)
            entries_at = struct.unpack_from("<H", b, 2)[0]
            count = struct.unpack_from("<I", b, 12)[0]
            heap_at = entries_at + count * 64
            for i in range(count):
                raw = b[entries_at + i * 64:entries_at + i * 64 + 64]
                length, addr, tw = struct.unpack_from("<QII", raw, 0)
                mode, _atts, uid, gid = struct.unpack_from("<HHII", raw, 16)
                at, nlen, _flags = struct.unpack_from("<IHH", raw, 56)
                name = gdisc.name_decode(b[heap_at + at:heap_at + at + nlen])
                path = prefix + name.replace("/", ".")
                kind = (tw >> 12) & 0xF
                if kind == gdisc.KIND_LINKED:
                    node = c.object_read(addr, 80)[16:]
                    length, addr, tw = struct.unpack_from("<QII", node, 0)
                    mode, _atts, uid, gid = struct.unpack_from("<HHII", node, 16)
                    kind = (tw >> 12) & 0xF
                if kind == gdisc.KIND_DIR:
                    out[path] = ("dir", None, 0, None, uid, gid, mode & 0o7777)
                    walk(addr, path + "/")
                else:
                    data = c.object_read(addr, length) if length else b""
                    out[path] = ("file", tw & 0xFFF, length, hashlib.sha256(data).hexdigest(), uid, gid,
                                 mode & 0o7777)
        walk(c.root, "")
    return out


def fat_listing(image, start):
    out = {}
    tmp = tempfile.mkdtemp(prefix="imagelist-", dir=os.path.dirname(os.path.abspath(image)))
    try:
        env = dict(os.environ, MTOOLS_SKIP_CHECK="1", LC_ALL="C.UTF-8")
        subprocess.run(["mcopy", "-i", "%s@@%d" % (image, start * 512), "-s", "-m", "-n", "::/*", tmp],
                       check=True, env=env, stdout=subprocess.DEVNULL)
        for d, ds, fs in os.walk(tmp):
            for x in ds + fs:
                full = os.path.join(d, x)
                rel = os.path.relpath(full, tmp)
                name, ftype = gdisc.riscos_name(os.path.basename(rel))
                path = "/".join([gdisc.riscos_name(p)[0].replace("/", ".") for p in rel.split(os.sep)[:-1]] +
                                [name.replace("/", ".")])
                if os.path.isdir(full):
                    out[path] = ("dir", None, 0, None, None, None, None)
                else:
                    h = hashlib.sha256()
                    with open(full, "rb") as fh:
                        for chunk in iter(lambda: fh.read(1 << 20), b""):
                            h.update(chunk)
                    out[path] = ("file", ftype, os.path.getsize(full), h.hexdigest(), None, None, None)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return out


def listing(image):
    """The image's HardDisc (its last partition), listed."""
    start, _size, ptype = partitions(image)[-1]
    return g_listing(image, start) if ptype.endswith(G_TYPE) else fat_listing(image, start)


def each_file(image):
    """Every file of the image's HardDisc: (path, file type, bytes), one at a
    time (Tools/card/auditimage).  Paths as listing() gives them."""
    start, _size, ptype = partitions(image)[-1]
    if not ptype.endswith(G_TYPE):
        tmp = tempfile.mkdtemp(prefix="imagelist-", dir=os.path.dirname(os.path.abspath(image)))
        try:
            env = dict(os.environ, MTOOLS_SKIP_CHECK="1", LC_ALL="C.UTF-8")
            subprocess.run(["mcopy", "-i", "%s@@%d" % (image, start * 512), "-s", "-m", "-n", "::/*", tmp],
                           check=True, env=env, stdout=subprocess.DEVNULL)
            for d, _ds, fs in os.walk(tmp):
                for x in fs:
                    rel = os.path.relpath(os.path.join(d, x), tmp)
                    parts = [gdisc.riscos_name(p)[0].replace("/", ".") for p in rel.split(os.sep)]
                    with open(os.path.join(d, x), "rb") as fh:
                        yield "/".join(parts), gdisc.riscos_name(x)[1], fh.read()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        return
    with open(image, "rb") as f:
        c = gdisc.Checker(f, start * 512).load()
        c.check_map()
        stack = [(c.root, "")]
        while stack:
            address, prefix = stack.pop()
            head = c.object_read(address, 32)
            size = struct.unpack_from("<I", head, 8)[0]
            b = c.object_read(address, size)
            entries_at = struct.unpack_from("<H", b, 2)[0]
            count = struct.unpack_from("<I", b, 12)[0]
            heap_at = entries_at + count * 64
            for i in range(count):
                raw = b[entries_at + i * 64:entries_at + i * 64 + 64]
                length, addr, tw = struct.unpack_from("<QII", raw, 0)
                at, nlen, _flags = struct.unpack_from("<IHH", raw, 56)
                path = prefix + gdisc.name_decode(b[heap_at + at:heap_at + at + nlen]).replace("/", ".")
                kind = (tw >> 12) & 0xF
                if kind == gdisc.KIND_LINKED:
                    node = c.object_read(addr, 80)[16:]
                    length, addr, tw = struct.unpack_from("<QII", node, 0)
                    kind = (tw >> 12) & 0xF
                if kind == gdisc.KIND_DIR:
                    stack.append((addr, path + "/"))
                elif kind == gdisc.KIND_FILE:
                    yield path, tw & 0xFFF, c.object_read(addr, length) if length else b""

