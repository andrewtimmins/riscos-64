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

"""fatlabel: a FAT32 volume's label, in its own case, in both places it is
kept, for the card tools (Tools.pi.mkimage, cardmove, demo.mkdemo,
demo.mkmirror; Tools.rk3399.mkcard).

FatFS names the disc by the boot sector's copy (offset 71 on FAT32, and the
backup boot sector's); Windows shows the root directory's label entry.
mformat -v writes the boot sector's in the case given, but the root's as a
capitalised short entry with a long name piece in front of it, so a card
labelled TryBoot showed as TRYBOOT on Windows.  As FatFS's *NameDisc does
(c.module fat_name_disc, c.dir fat_dir_label): the root's label entry gets
the eleven bytes as given, long name pieces in front of it are deleted, and
one is made in the first free slot if the root has none.

Call it on a freshly formatted partition, before files are copied on, so
the root's first cluster holds everything there is."""

import struct

SECTOR = 512
ATTR_LABEL = 0x08
ATTR_DIRECTORY = 0x10
ATTR_LONG_NAME = 0x0F
DELETED = 0xE5


def set_label(path, offset, label):
    """The FAT32 partition at byte offset in the file path is labelled
    label (at most eleven characters of ASCII, case kept)."""
    name = label.encode("ascii")
    if len(name) > 11:
        raise ValueError("FAT label %r is longer than 11 characters" % label)
    name = name.ljust(11)
    with open(path, "r+b") as f:
        f.seek(offset)
        boot = f.read(SECTOR)
        if boot[510:512] != b"\x55\xaa":
            raise ValueError("%s at %d: no FAT boot sector" % (path, offset))
        per_sector = struct.unpack_from("<H", boot, 11)[0]
        per_cluster = boot[13]
        reserved = struct.unpack_from("<H", boot, 14)[0]
        fats = boot[16]
        fat_size = struct.unpack_from("<I", boot, 36)[0]
        root = struct.unpack_from("<I", boot, 44)[0]
        backup = struct.unpack_from("<H", boot, 50)[0]
        if fat_size == 0 or root < 2:
            raise ValueError("%s at %d: not FAT32" % (path, offset))
        for at in {0, backup} - {0xFFFF}:
            f.seek(offset + at * per_sector + 71)
            f.write(name)
        start = offset + (reserved + fats * fat_size + (root - 2) * per_cluster) * per_sector
        f.seek(start)
        cluster = bytearray(f.read(per_cluster * per_sector))
        free = None
        pieces = []
        done = False
        for at in range(0, len(cluster), 32):
            first, attr = cluster[at], cluster[at + 11]
            if first == 0:
                if free is None:
                    free = at
                break
            if first == DELETED:
                if free is None:
                    free = at
                pieces = []
                continue
            if attr & ATTR_LONG_NAME == ATTR_LONG_NAME:
                pieces.append(at)
                continue
            if attr & ATTR_LABEL and not attr & ATTR_DIRECTORY:
                for p in pieces:
                    cluster[p] = DELETED
                cluster[at:at + 11] = name
                done = True
                break
            pieces = []
        if not done:
            if free is None:
                raise ValueError("%s at %d: no room for the label in the root" % (path, offset))
            cluster[free:free + 32] = name + bytes([ATTR_LABEL]) + bytes(20)
        f.seek(start)
        f.write(cluster)
