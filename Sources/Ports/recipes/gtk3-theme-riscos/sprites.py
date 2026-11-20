#!/usr/bin/env python3
"""sprites.py <Tools sprite file> <Sprites22 sprite file> <out dir>: the
RISC OS GTK theme's images (recipes/gtk3-theme-riscos), made from the
Wimp's own tool sprites and its window tile, so that GTK draws scroll
bars and backgrounds with exactly the pixels the Wimp does.  The square-
pixel ("22") set, which is the one the Wimp uses on a screen of ninety
dots an inch each way (Wimp_Extend 13).  Written: each arrow, plain and
pressed (uicon22 and the rest, as up.png, up-pressed.png ...); the
vertical and horizontal wells and sliders stacked from their pieces in
the order the Wimp plots them (vwelltcap22, vwellt22, vwellb22,
vwellbcap22; vbart22, vbarmid22, vbarb22; and across), each with the end
cap sizes the CSS slices by, and their middles alone (vwell-mid.png and
the rest: GTK 3 does not draw a border image's middle); and tile.png, the tile_1 the Wimp tiles a
window's and a menu's background with at 32 bits a pixel (tile_1-16,
c.tiling find_all_depths).

A sprite file is a sprite area without its first word (Programmer.HdrSrc
hdr.Sprite): the count, the offset of the first sprite, the offset of the
free space, then each sprite: the offset of the next, the name (12
bytes), the width in words less one, the height less one, the first and
last bits used of a row, where the image and the mask start, and the mode
word.  Read here: old-format modes of 4 and 8 bits a pixel and new-format
sprites of 4, 8, 16 and 32 bits.  A sprite of 4 bits with no palette of
its own is drawn through the Wimp's palette (Desktop.Wimp s.!Palette,
the sixteen colours as &BBGGRR00; s.Wimp04 cachespritepixtable: map4bpp
is the identity), which is how the Wimp plots its tool sprites; one with
a palette uses it.  A mask (the mask offset differs from the image's)
becomes alpha: an old-format mask has the image's depth, a pixel 0 being
transparent.
"""
import os, struct, sys

from PIL import Image

# Desktop.Wimp s.!Palette, &BBGGRR00 each.
WIMP = [0xFFFFFF00, 0xDDDDDD00, 0xBBBBBB00, 0x99999900, 0x77777700, 0x55555500,
        0x33333300, 0x00000000, 0x99440000, 0x00EEEE00, 0x00CC0000, 0x0000DD00,
        0xBBEEEE00, 0x00885500, 0x00BBFF00, 0xFFBB0000]

def bgr(word):
    return ((word >> 8) & 255, (word >> 16) & 255, (word >> 24) & 255)

# Old-format modes' depths (log2 bpp): the modes the Wimp's sprites use.
OLD_MODES = {0: 0, 1: 1, 8: 1, 9: 2, 12: 2, 13: 3, 15: 3, 18: 0, 19: 1, 20: 2, 21: 3,
             24: 3, 25: 0, 26: 1, 27: 2, 28: 3}

def depth(mode):
    if mode < 256:
        return 1 << OLD_MODES[mode]
    kind = (mode >> 27) & 31
    return {1: 1, 2: 2, 3: 4, 4: 8, 5: 16, 6: 32}[kind]

def sprites(data):
    count, first, _ = struct.unpack_from("<III", data, 0)
    off = first - 4
    for _ in range(count):
        nxt, = struct.unpack_from("<I", data, off)
        name = data[off + 4:off + 16].split(b"\0")[0].decode("latin-1")
        yield name, off
        off += nxt

def convert(data, off):
    w, h, fb, lb, img, msk, mode = struct.unpack_from("<7I", data, off + 16)
    bpp = depth(mode)
    row = (w + 1) * 4
    if mode >= 256:
        fb = 0                                # new format: no left-hand wastage
    width = ((w * 32) + lb - fb + 1) // bpp
    height = h + 1
    palette = None
    if img > 44 and bpp <= 8:
        n = (img - 44) // 8
        palette = [bgr(struct.unpack_from("<I", data, off + 44 + 8 * i)[0]) for i in range(n)]
    elif bpp == 4:
        palette = [bgr(c) for c in WIMP]
    elif bpp == 8:
        # The default 256-colour palette (VIDC20's): bits 1-0 the tint,
        # 2 and 4 red, 5 and 6 green, 3 and 7 blue, each nibble times 17.
        palette = []
        for v in range(256):
            t = v & 3
            palette.append(((((v >> 4) & 1) << 3 | ((v >> 2) & 1) << 2 | t) * 17,
                            (((v >> 6) & 1) << 3 | ((v >> 5) & 1) << 2 | t) * 17,
                            (((v >> 7) & 1) << 3 | ((v >> 3) & 1) << 2 | t) * 17))
    elif bpp < 4:
        palette = [bgr(WIMP[i]) for i in ([0, 7] if bpp == 1 else [0, 2, 5, 7])]
    out = Image.new("RGBA", (width, height))
    px = out.load()
    for y in range(height):
        base = off + img + y * row
        for x in range(width):
            bit = fb + x * bpp
            if bpp >= 8:
                v = int.from_bytes(data[base + bit // 8:base + bit // 8 + bpp // 8], "little")
            else:
                v = (data[base + bit // 8] >> (bit % 8)) & ((1 << bpp) - 1)
            if bpp == 16:
                rgb = ((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31)
            elif bpp == 32:
                rgb = (v & 255, (v >> 8) & 255, (v >> 16) & 255)
            else:
                rgb = palette[v] if v < len(palette) else (0, 0, 0)
            a = 255
            if msk != img:
                mbase = off + msk + y * row
                if bpp >= 8:
                    m = data[mbase + bit // 8]
                else:
                    m = (data[mbase + bit // 8] >> (bit % 8)) & ((1 << bpp) - 1)
                a = 255 if m else 0
            px[x, y] = rgb + (a,)
    return out

def stack(parts, vertical):
    w = max(p.size[0] for p in parts) if vertical else sum(p.size[0] for p in parts)
    h = sum(p.size[1] for p in parts) if vertical else max(p.size[1] for p in parts)
    out = Image.new("RGBA", (w, h))
    at = 0
    for p in parts:
        out.paste(p, (0, at) if vertical else (at, 0))
        at += p.size[1] if vertical else p.size[0]
    return out

def main():
    if len(sys.argv) != 4:
        sys.stderr.write(__doc__)
        sys.exit(2)
    tools = open(sys.argv[1], "rb").read()
    tiles = open(sys.argv[2], "rb").read()
    out = sys.argv[3]
    t = dict(sprites(tools))
    def get(data, found, name):
        if name not in found:
            sys.exit("sprites.py: no sprite %s" % name)
        return convert(data, found[name])
    def tool(name):
        return get(tools, t, name + "22")
    for arrow, name in (("up", "u"), ("down", "d"), ("left", "l"), ("right", "r")):
        tool(name + "icon").save(os.path.join(out, arrow + ".png"))
        tool("p" + name + "icon").save(os.path.join(out, arrow + "-pressed.png"))
    stack([tool("vwelltcap"), tool("vwellt"), tool("vwellb"), tool("vwellbcap")],
          True).save(os.path.join(out, "vwell.png"))
    stack([tool("vbart"), tool("vbarmid"), tool("vbarb")], True).save(os.path.join(out, "vbar.png"))
    stack([tool("hwelllcap"), tool("hwelll"), tool("hwellr"), tool("hwellrcap")],
          False).save(os.path.join(out, "hwell.png"))
    stack([tool("hbarl"), tool("hbarmid"), tool("hbarr")], False).save(os.path.join(out, "hbar.png"))
    # The middles alone, for the background under the caps: GTK 3 draws a
    # border image's edges but not its middle.
    stack([tool("vwellt"), tool("vwellb")], True).save(os.path.join(out, "vwell-mid.png"))
    tool("vbarmid").save(os.path.join(out, "vbar-mid.png"))
    stack([tool("hwelll"), tool("hwellr")], False).save(os.path.join(out, "hwell-mid.png"))
    tool("hbarmid").save(os.path.join(out, "hbar-mid.png"))
    get(tiles, dict(sprites(tiles)), "tile_1-16").save(os.path.join(out, "tile.png"))

main()
