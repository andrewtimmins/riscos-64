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
"""debicon.py <app dir>: the Debian package file type's sprites (file_a4d
and smfile_a4d, &A4D DebPkg: Doc.Plans.DebFiles, Doc.Plans.Allocations 10)
put into the !Sprites, !Sprites22 and !Sprites11 files there, replacing
any of the same names (mkappstore calls it for !AppStore, whose !Boot
loads them).

The drawing is in the flat style of !Win's type sprites (file_fd9,
file_a4e: a dark outline, flat fills): a closed cardboard package with a
red tape across it.  Each size is made by purepy (the layouts png2sprite.py
makes) and needs PIL only to draw.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.realpath(__file__))
for d in (os.path.join(HERE, "debcore"), os.path.join(HERE, "..", "mkdebapp")):
    if os.path.exists(os.path.join(d, "purepy.py")):
        sys.path.insert(0, d)
        break
import purepy  # noqa: E402

OUTLINE = (38, 38, 38, 255)
FRONT = (200, 149, 79, 255)
LID = (226, 182, 106, 255)
SHADE = (170, 120, 58, 255)
TAPE = (199, 0, 54, 255)


def image():
    """The icon at 136 by 136 (four times 34), as purepy's (w, h, rows)."""
    from PIL import Image, ImageDraw
    n = 136
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # The lid, a little wider than the box, and the box below it.
    d.rectangle((14, 52, 122, 120), fill=FRONT, outline=OUTLINE, width=6)
    d.rectangle((8, 24, 128, 56), fill=LID, outline=OUTLINE, width=6)
    d.rectangle((20, 56, 116, 64), fill=SHADE)
    # The tape down the middle, over lid and box.
    d.rectangle((58, 27, 78, 53), fill=TAPE)
    d.rectangle((58, 58, 78, 117), fill=TAPE)
    # A label on the box.
    d.rectangle((88, 92, 112, 110), fill=(255, 255, 255, 255), outline=OUTLINE, width=3)
    px = im.load()
    return n, n, [[px[x, y] for x in range(n)] for y in range(n)]


def area(sprites):
    body = b"".join(sprites)
    return struct.pack("<III", len(sprites), 16, 16 + len(body)) + body


def read_area(path):
    """[(name, bytes)] of a sprite file's sprites."""
    if not os.path.exists(path):
        return []
    data = open(path, "rb").read()
    count, first, _ = struct.unpack_from("<III", data, 0)
    out, at = [], first - 4
    for _ in range(count):
        size = struct.unpack_from("<I", data, at)[0]
        name = data[at + 4:at + 16].split(b"\0")[0].decode("latin-1")
        out.append((name, data[at:at + size]))
        at += size
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    img = image()
    dpi180 = (4 << 27) | (180 << 14) | (180 << 1) | 1
    sizes = {
        "!Sprites,ff9": ((34, 17, 15, False), (17, 9, 15, False)),
        "!Sprites22,ff9": ((34, 34, 21, False), (17, 17, 21, False)),
        "!Sprites11,ff9": ((68, 68, dpi180, True), (34, 34, dpi180, True)),
    }
    for leaf, (big, small) in sizes.items():
        path = os.path.join(sys.argv[1], leaf)
        if not os.path.exists(path) and os.path.exists(path[:-4]):
            path = path[:-4]                # a file already typed on the machine
        kept = [s for n, s in read_area(path) if n not in ("file_a4d", "smfile_a4d")]
        new = [purepy._sprite("file_a4d", img, *big), purepy._sprite("smfile_a4d", img, *small)]
        with open(path, "wb") as f:
            f.write(area(kept + new))
        print("debicon: %s: file_a4d and smfile_a4d (%d sprites)" % (leaf, len(kept) + 2))


if __name__ == "__main__":
    main()
