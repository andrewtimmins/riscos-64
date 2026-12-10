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

"""fatroom: a freshly formatted, empty FAT32 volume given a table with room
to grow, for the card tools (Tools.pi.mkimage, Tools.rk3399.mkcard).

A card image is laid out for an 8 GB card; a fresh card in a bigger SD has
its HardDisc filled to the card at the first start (Kernel h.growdisc,
FatFS c.fatgrow).  A FAT volume's table cannot grow in place, since the
data follows it, so the table is made long enough for the volume the card
may hold: entries past the last cluster are zero, which is free, and
growing the volume is changing its size.  mformat makes the table as long
as the image needs and no longer, so this moves the data area on by the
difference, while the volume is still empty (the root's one cluster is the
only thing to move), before anything is copied on.

  python3 fatroom.py IMAGE OFFSET_BYTES MAX_BYTES    show what it would do

The table is for MAX_BYTES of volume at the image's cluster size; the
volume's size does not change (the clusters it has are fewer by what the
longer table takes).  The room costs 2 x 4 bytes per cluster: 256 MiB for
128 GiB at 4 KB clusters."""

import struct
import sys

SECTOR = 512
MAX_CLUSTERS = 0x0FFFFFF0           # FAT32's table ends here (entries above are special)


def make_room(path, offset, max_bytes):
    """The FAT32 volume at byte offset of path (just made, empty) given a
    table for a volume of max_bytes.  Returns (old table sectors, new table
    sectors, clusters now, clusters the table can hold)."""
    with open(path, "r+b") as f:
        def rd(sector, count=1):
            f.seek(offset + sector * SECTOR)
            return f.read(count * SECTOR)

        def wr(sector, data):
            f.seek(offset + sector * SECTOR)
            f.write(data)

        boot = bytearray(rd(0))
        if boot[510:512] != b"\x55\xaa" or struct.unpack_from("<H", boot, 11)[0] != SECTOR:
            raise ValueError("%s at %d: no FAT32 boot sector" % (path, offset))
        spc = boot[13]
        reserved = struct.unpack_from("<H", boot, 14)[0]
        fats = boot[16]
        fat = struct.unpack_from("<I", boot, 36)[0]
        total = struct.unpack_from("<I", boot, 32)[0]
        root = struct.unpack_from("<I", boot, 44)[0]
        fsinfo = struct.unpack_from("<H", boot, 48)[0]
        backup = struct.unpack_from("<H", boot, 50)[0]
        if fat == 0 or root != 2 or fats != 2:
            raise ValueError("%s at %d: not the FAT32 volume mformat makes" % (path, offset))
        want_clusters = min(max_bytes // (spc * SECTOR), MAX_CLUSTERS)
        new_fat = -(-(want_clusters + 2) * 4 // SECTOR)
        new_fat = (new_fat + 7) // 8 * 8                # whole 4 KB
        if new_fat <= fat:
            return fat, fat, (total - reserved - fats * fat) // spc, fat * SECTOR // 4 - 2
        old_data = reserved + fats * fat
        new_data = reserved + fats * new_fat
        if total <= new_data + 65525 * spc:
            raise ValueError("a table for %d bytes leaves fewer than 65525 clusters" % max_bytes)
        # What the empty volume holds: the first sector of each table copy
        # (clusters 0 to 2 and the media byte) and the root's cluster.
        entries = rd(reserved)
        for extra in range(1, fat):                     # anything else mformat wrote
            if any(rd(reserved + extra)):
                raise ValueError("%s at %d: the table has more in it than an empty volume's"
                                 % (path, offset))
        root_cluster = rd(old_data, spc)
        # The old second table and the old data area are inside the new
        # first and second tables: zeroed, then the new ones written.
        zero = bytes(SECTOR * 64)
        at, end = reserved + 1, new_data + spc
        while at < end:
            n = min(64, end - at)
            wr(at, zero[:n * SECTOR])
            at += n
        wr(reserved, entries)
        wr(reserved + new_fat, entries)
        wr(new_data, root_cluster)
        # The boot sector, its backup, FSInfo and its backup.
        clusters = (total - new_data) // spc
        struct.pack_into("<I", boot, 36, new_fat)
        wr(0, boot)
        if backup not in (0, 0xFFFF):
            b = bytearray(rd(backup))
            if b[510:512] == b"\x55\xaa":
                struct.pack_into("<I", b, 36, new_fat)
                wr(backup, b)
        for s in {fsinfo, backup + 1 if backup not in (0, 0xFFFF) else 0} - {0}:
            i = bytearray(rd(s))
            if struct.unpack_from("<I", i, 0)[0] == 0x41615252 and \
               struct.unpack_from("<I", i, 484)[0] == 0x61417272:
                struct.pack_into("<I", i, 488, clusters - 1)     # all free but the root's
                struct.pack_into("<I", i, 492, 3)
                wr(s, i)
        return fat, new_fat, clusters, new_fat * SECTOR // 4 - 2


GROW_MARK = b"RO64GROW"
GROW_MARK_OFFSET = 0x1A8


def mark_grow(image, on=True):
    """The grow marker (Kernel h.growdisc) put into, or taken out of, sector
    0 of a card image: eight bytes in the MBR's boot code, which nothing
    here boots from.  The first start then makes the last partition and the
    disc in it fill the card."""
    with open(image, "r+b") as f:
        f.seek(0)
        s0 = bytearray(f.read(SECTOR))
        if s0[510:512] != b"\x55\xaa":
            raise ValueError("%s: no partition table to mark" % image)
        s0[GROW_MARK_OFFSET:GROW_MARK_OFFSET + 8] = GROW_MARK if on else bytes(8)
        f.seek(0)
        f.write(s0)


if __name__ == "__main__":
    print(make_room(sys.argv[1], int(sys.argv[2]), int(sys.argv[3])))
