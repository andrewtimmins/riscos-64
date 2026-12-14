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
"""owners: Tools/card/owners (the release card's owners and modes,
CardImage 2.6) read, and applied to an ADFS G disc being written by
Tools.adfs gdisc's Writer.  One table for every builder: Tools.pi.mkimage
--g and Tools.adfs mkg --owners (Tools.rk3399 mkvendor).

  apply(writer, table=None) -> number of objects given an owner
  rule_for(path, is_dir, mode) -> (uid, gid, mode) or None
"""
import os

HERE = os.path.dirname(os.path.realpath(__file__))
TABLE = os.path.join(HERE, "owners")

S_IFMT = 0o170000


def read(table=None):
    """[(path parts, uid, gid, dir mode, (plain, run) or None, tree)],
    longest path first."""
    rules = []
    with open(table or TABLE, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            w = line.split()
            if len(w) != 6 or w[5] not in ("self", "tree"):
                raise ValueError("%s:%d: want <path> <uid> <gid> <dir mode> <file modes> <self|tree>"
                                 % (table or TABLE, n))
            files = None if w[4] == "-" else tuple(int(x, 8) for x in w[4].split("/"))
            rules.append(([p.lower() for p in w[0].split("/") if p], int(w[1]), int(w[2]),
                          int(w[3], 8), files, w[5] == "tree"))
    rules.sort(key=lambda r: -len(r[0]))
    return rules


def rule_for(rules, parts, is_dir, mode):
    """(uid, gid, mode) for the object at parts (names, compared without
    case as RISC OS does), or None to leave it."""
    low = [p.lower() for p in parts]
    for path, uid, gid, dmode, files, tree in rules:
        if low == path or (tree and low[:len(path)] == path):
            if is_dir:
                return uid, gid, (mode & S_IFMT) | dmode
            if files is None:
                return uid, gid, mode
            return uid, gid, (mode & S_IFMT) | (files[1] if mode & 0o111 else files[0])
    return None


def apply(w, table=None):
    """Every entry of the writer's tree given its rule's owner and mode."""
    import gdisc
    rules = read(table)
    done = 0

    def walk(d, parts):
        nonlocal done
        for name, e in d.entries.items():
            # A name as gdisc holds it ("/" for a '.' in a RISC OS name).
            here = parts + [name]
            is_dir = e.kind == gdisc.KIND_DIR
            r = rule_for(rules, here, is_dir, e.mode)
            if r is not None:
                e.uid, e.gid, e.mode = r
                done += 1
            if is_dir and e.address in w.dirs:
                walk(w.dirs[e.address], here)

    walk(w.root_dir, [])
    return done
