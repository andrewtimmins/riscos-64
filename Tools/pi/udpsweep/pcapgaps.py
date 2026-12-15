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
"""pcapgaps.py CAPTURE BOARD-IP: run.sh's capture, as the wire saw it.

Every IPv4 datagram (its fragments put together by IP id) to or from the
board: for each size and direction, how long from its first fragment to
its last on the wire (median, max), how many spread over 20 ms, and the
time from the request's last fragment to the answer's first (the other
end's turn round) and from the answer's last to the board's next request
(the board's turn round)."""
import struct
import sys
from collections import defaultdict


def frames(path):
    with open(path, "rb") as f:
        head = f.read(24)
        magic = struct.unpack("<I", head[:4])[0]
        nano = magic == 0xA1B23C4D
        while True:
            h = f.read(16)
            if len(h) < 16:
                return
            sec, frac, incl, _ = struct.unpack("<IIII", h)
            data = f.read(incl)
            yield sec + frac / (1e9 if nano else 1e6), data


def main():
    path, board = sys.argv[1], sys.argv[2]
    bip = bytes(int(x) for x in board.split("."))
    grams = {}
    order = []
    for t, d in frames(path):
        if len(d) < 34 or d[12:14] != b"\x08\x00":
            continue
        ip = d[14:]
        src, dst = ip[12:16], ip[16:20]
        ident = struct.unpack(">H", ip[4:6])[0]
        frag = struct.unpack(">H", ip[6:8])[0]
        total = struct.unpack(">H", ip[2:4])[0]
        hl = (ip[0] & 15) * 4
        off = (frag & 0x1FFF) * 8
        more = frag & 0x2000
        out = src == bip
        key = (src, dst, ident)
        g = grams.get(key)
        if g is None:
            g = grams[key] = {"out": out, "first": t, "last": t, "n": 0, "size": 0, "end": None}
            order.append(key)
        g["n"] += 1
        g["last"] = t
        if not more:
            g["size"] = off + total - hl - 8
    stats = defaultdict(list)
    turn = defaultdict(list)
    seq = [grams[k] for k in order]
    for i, g in enumerate(seq):
        stats[(g["out"], g["size"])].append(g["last"] - g["first"])
        if i + 1 < len(seq) and seq[i + 1]["out"] != g["out"]:
            turn[(g["out"], g["size"])].append(seq[i + 1]["first"] - g["last"])
    for (out, size), spans in sorted(stats.items(), key=lambda x: (not x[0][0], x[0][1])):
        spans.sort()
        tr = sorted(turn[(out, size)])
        print("%s %5d: %4d datagrams; first to last fragment median %7.1f us, max %8.1f us, "
              "over 20 ms %d; then the other end's turn median %7.1f us, max %8.1f us, over 20 ms %d" % (
                  "board->host" if out else "host->board", size, len(spans),
                  spans[len(spans) // 2] * 1e6, spans[-1] * 1e6, sum(s > 0.02 for s in spans),
                  tr[len(tr) // 2] * 1e6 if tr else 0, tr[-1] * 1e6 if tr else 0,
                  sum(s > 0.02 for s in tr)))


main()
