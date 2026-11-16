#!/usr/bin/env python3
"""sprite2png.py <sprite file> <png>: a RISC OS sprite file, as *ScreenShot
writes one (the RemoteDebug module, OS_SpriteOp 2), to a PNG.

A sprite file is a sprite area without its first word (Programmer.HdrSrc
hdr.Sprite, and Video.Render.VDU c.sprite, which writes them): the count,
the offset of the first sprite, the offset of the free space, then each
sprite.  A sprite is its own header of 44 bytes, the offset of the next
sprite, the name, the width in words less one, the height less one, the
first and last used bits of a word, where the image and the mask start,
and the mode word; then the image, and a mask if the mask offset differs
from the image's.  Eight bits a pixel with a palette (type 4) is read,
and 32 bits a pixel (mode word type 6, or
type 7 for 32 bits with eight-bit alpha): a pixel is a word with red in
its low byte, then green, then blue (&xxBBGGRR, hdr.Sprite), which is
the order the VDU writes.  A one-bit mask (the first sprite's, if there
is one) becomes the PNG's alpha.  The first sprite is the one converted.

  python3 sprite2png.py screen.ff9 screen.png
"""
import struct, sys

from PIL import Image

def main():
    if len(sys.argv) != 3:
        sys.stderr.write(__doc__)
        sys.exit(2)
    data = open(sys.argv[1], "rb").read()
    count, first, free = struct.unpack_from("<III", data, 0)
    if count < 1:
        sys.exit("sprite2png: no sprites in the file")
    # Offsets in the file are measured as if the area's first word were
    # there, so each is 4 less in the file.
    at = first - 4
    (next_off, name, width_w, height_1, first_bit, last_bit,
     image_off, mask_off, mode) = struct.unpack_from("<I12sIIIIIII", data, at)
    name = name.split(b"\0")[0].decode("latin-1")
    if (mode & 1) == 0:
        sys.exit("sprite2png: %s has an old mode number (%d), not 32 bits a pixel" % (name, mode))
    kind = (mode >> 27) & 15
    if kind not in (4, 6, 7):
        sys.exit("sprite2png: %s is sprite type %d; only 8 bits a pixel with a palette (4) "
                 "and 32 bits (6 or 7) are read" % (name, kind))
    words = width_w + 1
    height = height_1 + 1
    if kind == 4:
        # Eight bits a pixel: a byte a pixel, the leftmost lowest, and the
        # palette between the header and the image, two words a colour,
        # &BBGGRR00, the first of each pair the one shown (hdr.Sprite).
        width = (words * 32 - first_bit - (31 - last_bit)) // 8
        entries = (min(image_off, mask_off) - 44) // 8
        if entries < 256:
            sys.exit("sprite2png: %s has %d palette entries, not 256" % (name, entries))
        pal = []
        for i in range(256):
            word = struct.unpack_from("<I", data, at + 44 + i * 8)[0]
            pal += [(word >> 8) & 255, (word >> 16) & 255, (word >> 24) & 255]
        image = data[at + image_off: at + image_off + words * 4 * height]
        if len(image) < words * 4 * height:
            sys.exit("sprite2png: the file is shorter than the sprite it describes")
        img = Image.frombytes("P", (words * 4, height), bytes(image), "raw", "P", words * 4)
        img.putpalette(pal)
        img = img.convert("RGB").crop((0, 0, width, height))
        img.save(sys.argv[2])
        print("sprite2png: %s: %s, %d by %d at 8 bits a pixel -> %s" % (
            sys.argv[1], name, width, height, sys.argv[2]))
        return
    # At 32 bits a pixel every word of a row is a pixel, so the first and
    # last bits used (0 and 31) say nothing more than the width does.
    width = words
    image = data[at + image_off: at + image_off + words * 4 * height]
    if len(image) < words * 4 * height:
        sys.exit("sprite2png: the file is shorter than the sprite it describes")
    # The word is &xxBBGGRR, so as bytes in memory it is R, G, B, x: what
    # PIL calls RGBX.
    img = Image.frombytes("RGBX", (words, height), bytes(image), "raw", "RGBX", words * 4)
    img = img.convert("RGB")
    if mask_off != image_off:
        # One bit a pixel, each row padded to a whole number of words,
        # the pixel's bit set where it is drawn.
        row_bytes = ((words + 31) // 32) * 4
        mask = data[at + mask_off: at + mask_off + row_bytes * height]
        alpha = Image.new("L", (words, height))
        px = alpha.load()
        for y in range(height):
            row = int.from_bytes(mask[y * row_bytes:(y + 1) * row_bytes], "little")
            for x in range(words):
                px[x, y] = 255 if (row >> x) & 1 else 0
        img.putalpha(alpha)
    img = img.crop((0, 0, width, height))
    img.save(sys.argv[2])
    print("sprite2png: %s: %s, %d by %d, %s -> %s" % (
        sys.argv[1], name, width, height, "mask" if mask_off != image_off else "no mask", sys.argv[2]))

if __name__ == "__main__":
    main()
