#!/usr/bin/env python3
"""png2sprite.py <name> <image> <out dir> [<icon name>]: an application's icon, as a
freedesktop program ships it (a hicolor PNG), made into the three sprite
files a RISC OS 5.30 application carries, laid out as !Unix's are
(Sources.SystemRes.DesktopBoot.Unix.App.Themes):

  !Sprites,ff9    old mode 15 (two OS units a pixel across, four down):
                  <name> 34 by 17, sm<name> 17 by 9
  !Sprites22,ff9  old mode 21 (two OS units a pixel each way):
                  <name> 34 by 34, sm<name> 17 by 17
  !Sprites11,ff9  a new-format sprite at 180 dpi (one OS unit a pixel):
                  <name> 68 by 68, sm<name> 34 by 34

Each is eight bits a pixel with its own 256-colour palette (two words a
colour, &BBGGRR00), as !Unix's are and as Tools.pi.sprite2png reads them.
An old-mode sprite's mask is eight bits a pixel (&FF drawn, 0 not); a
new-format sprite's is one bit a pixel, each row whole words, the
leftmost pixel in the lowest bit (Programmer.HdrSrc hdr.Sprite).  Rows
are stored top first.  A pixel at least half opaque is drawn; partly
transparent edges are blended onto the Filer's background grey (&DDDDDD)
first, so they do not come out dark.

<name> is the sprite's name, the application directory's name in lower
case ("!mousepad").  The Filer looks an application's sprites up by the
first 12 characters of its name and "sm" with the first 10 (Desktop.Filer
c.dir), so the names are cut to those.
"""
import os
import struct
import sys

from PIL import Image

BACKGROUND = (0xDD, 0xDD, 0xDD)
PAPER_THEME = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Sources", "SystemRes",
                           "DesktopBoot", "Themes", "Modern")


def prepare(src, w, h):
    """The image at w by h: RGB quantised to a palette, and the mask."""
    img = src.resize((w, h), Image.LANCZOS)
    alpha = img.getchannel("A")
    flat = Image.new("RGB", (w, h), BACKGROUND)
    flat.paste(img.convert("RGB"), (0, 0), alpha)
    pal = flat.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE)
    colours = pal.getpalette()[:768]
    colours += [0] * (768 - len(colours))
    drawn = [a >= 128 for a in alpha.getdata()]
    return pal, colours, drawn


def sprite(name, src, w, h, mode, new_format):
    pal, colours, drawn = prepare(src, w, h)
    words = (w * 8 + 31) // 32
    last_bit = (w * 8 - 1) % 32
    pixels = list(pal.getdata())
    image = bytearray()
    for y in range(h):
        row = bytearray(pixels[y * w:(y + 1) * w])
        row += bytes(words * 4 - len(row))
        image += row
    mask = bytearray()
    if new_format:
        mwords = (w + 31) // 32
        for y in range(h):
            bits = 0
            for x in range(w):
                if drawn[y * w + x]:
                    bits |= 1 << x
            mask += bits.to_bytes(mwords * 4, "little")
    else:
        for y in range(h):
            row = bytearray(0xFF if drawn[y * w + x] else 0 for x in range(w))
            row += bytes(words * 4 - len(row))
            mask += row
    palette = bytearray()
    for i in range(256):
        r, g, b = colours[i * 3:i * 3 + 3]
        word = (b << 24) | (g << 16) | (r << 8)
        palette += struct.pack("<II", word, word)
    header = 44
    image_off = header + len(palette)
    mask_off = image_off + len(image)
    total = mask_off + len(mask)
    raw = name.encode("latin-1")
    if len(raw) > 12:
        sys.exit("png2sprite: sprite name %s is longer than 12 characters" % name)
    return struct.pack("<I12sIIIIIII", total, raw.ljust(12, b"\0"), words - 1, h - 1,
                       0, last_bit, image_off, mask_off, mode) + palette + image + mask


def area(sprites):
    """A sprite file: the area without its first word; offsets as if it
    were there."""
    body = b"".join(sprites)
    return struct.pack("<III", len(sprites), 16, 16 + len(body)) + body


def main():
    if len(sys.argv) not in (4, 5):
        sys.stderr.write(__doc__)
        sys.exit(2)
    name, path, out = sys.argv[1].lower()[:12], sys.argv[2], sys.argv[3]
    icon = sys.argv[4] if len(sys.argv) == 5 else None
    src = Image.open(path).convert("RGBA")
    # An image with nothing in it at least half opaque makes sprites that
    # draw nothing: an icon that takes its room on the icon bar and shows
    # nobody anything (Lite XL's, 22/11/2026, from an SVG ImageMagick
    # could not draw).  Refuse it rather than make it.
    if src.getchannel("A").getextrema()[1] < 128:
        sys.exit("png2sprite: %s has no pixel at least half opaque: its sprites would draw nothing" % path)
    small = "sm" + name[:10]
    dpi180 = (4 << 27) | (180 << 14) | (180 << 1) | 1
    files = {
        "!Sprites,ff9": [sprite(name, src, 34, 17, 15, False), sprite(small, src, 17, 9, 15, False)],
        "!Sprites22,ff9": [sprite(name, src, 34, 34, 21, False), sprite(small, src, 17, 17, 21, False)],
        "!Sprites11,ff9": [sprite(name, src, 68, 68, dpi180, True), sprite(small, src, 34, 34, dpi180, True)],
    }
    os.makedirs(out, exist_ok=True)
    for leaf, sprites in files.items():
        with open(os.path.join(out, leaf), "wb") as f:
            f.write(area(sprites))
    # The Modern theme's: the same icon as one of Paper's family (mkdebapp
    # purepy.paper_sprites; the application's !Boot gives these to
    # *IconSprites while Wimp$Theme is Modern).
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "mkdebapp"))
    import purepy
    rgba = src.convert("RGBA")
    img = (rgba.width, rgba.height, [list(rgba.getdata())[y * rgba.width:(y + 1) * rgba.width]
                                     for y in range(rgba.height)])
    purepy.paper_sprites(name, img, out, icon, PAPER_THEME if os.path.isdir(PAPER_THEME) else None)
    print("png2sprite: %s from %s -> %s (!Sprites, !Sprites22, !Sprites11, !SpritesP*)" % (name, path, out))


if __name__ == "__main__":
    main()
