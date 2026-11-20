#!/usr/bin/env python3
"""Mock-ups for Doc/Plans/DiscManager, in OS units (viewBox), drawn at
2 OS units a pixel, as a 1920 x 1080 desktop shows them.  Wimp colours
are the standard sixteen; furniture sizes from the 5.30 tool sprites
(title bar 44, scroll bars 40, back/close/toggle 44 square)."""
import os, sys

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)

W = ["#FFFFFF", "#DDDDDD", "#BBBBBB", "#999999", "#777777", "#555555", "#333333", "#000000",
     "#004499", "#EEEE00", "#00CC00", "#DD0000", "#EEEEBB", "#558800", "#FFBB00", "#00BBFF"]
FONT = "Homerton, 'Liberation Sans', Arial, sans-serif"
FS = {"G": (W[8], "ADFS G"), "FAT32": (W[10], "FAT32"), "exFAT": (W[15], "exFAT"),
      "NTFS": (W[14], "NTFS"), "E": (W[13], "ADFS E"), "free": (W[4], "Free space"),
      "RAM": (W[9], "RAM"), "tmpfs": (W[3], "tmpfs")}


class S:
    def __init__(self, w, h):
        self.w, self.h, self.o = w, h, []

    def add(self, s):
        self.o.append(s)

    def rect(self, x, y, w, h, fill, stroke=None, sw=2, extra=""):
        st = ' stroke="%s" stroke-width="%d"' % (stroke, sw) if stroke else ""
        self.add('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"%s %s/>' % (x, y, w, h, fill, st, extra))

    def line(self, x1, y1, x2, y2, c, sw=2):
        self.add('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="%d"/>' % (x1, y1, x2, y2, c, sw))

    def text(self, x, y, s, size=26, c="#000000", anchor="start", bold=False):
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        b = ' font-weight="bold"' if bold else ""
        self.add('<text x="%d" y="%d" font-family="%s" font-size="%d" fill="%s" text-anchor="%s"%s>%s</text>'
                 % (x, y, FONT, size, c, anchor, b, s))

    def save(self, name):
        with open(os.path.join(OUT, name), "w") as f:
            f.write('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">\n'
                    % (self.w // 2, self.h // 2, self.w, self.h))
            f.write('<rect width="100%" height="100%" fill="#777799"/>\n')
            f.write("\n".join(self.o))
            f.write("\n</svg>\n")


# ---------------------------------------------------------------- furniture
def slab(s, x, y, w, h, fill=W[1], out=True):
    """A 3D border: R5 (out, an action button) or R2 (in, a field)."""
    s.rect(x, y, w, h, fill)
    hi, lo = (W[0], W[4]) if out else (W[4], W[0])
    s.line(x, y + 1, x + w, y + 1, hi); s.line(x + 1, y, x + 1, y + h, hi)
    s.line(x, y + h - 1, x + w, y + h - 1, lo); s.line(x + w - 1, y, x + w - 1, y + h, lo)


def button(s, x, y, w, text, default=False, shaded=False, h=52):
    if default:
        slab(s, x - 8, y - 8, w + 16, h + 16, W[2], out=False)
    slab(s, x, y, w, h)
    s.text(x + w // 2, y + h // 2 + 9, text, c=W[3] if shaded else W[7], anchor="middle")


def field(s, x, y, w, text, h=52, c=W[7]):
    slab(s, x, y, w, h, W[0], out=False)
    s.text(x + 12, y + h // 2 + 9, text, c=c)


def label(s, x, y, text, h=52, anchor="end", c=W[7], bold=False):
    s.text(x, y + h // 2 + 9, text, anchor=anchor, c=c, bold=bold)


def group(s, x, y, w, h, title):
    s.line(x, y, x + w, y, W[4]); s.line(x, y + 2, x + w, y + 2, W[0])
    s.line(x, y + h, x + w, y + h, W[4]); s.line(x, y + h + 2, x + w, y + h + 2, W[0])
    s.line(x, y, x, y + h, W[4]); s.line(x + 2, y, x + 2, y + h, W[0])
    s.line(x + w, y, x + w, y + h, W[4]); s.line(x + w + 2, y, x + w + 2, y + h + 2, W[0])
    tw = len(title) * 14 + 20
    s.rect(x + 20, y - 14, tw, 28, W[1])
    s.text(x + 30, y + 9, title)


def radio(s, x, y, text, on=False, square=False, shaded=False):
    cy = y + 22
    if square:
        slab(s, x, cy - 14, 28, 28, W[0], out=False)
        if on:
            s.add('<path d="M%d %d l8 9 l14 -18" stroke="#000" stroke-width="5" fill="none"/>' % (x + 4, cy))
    else:
        s.add('<circle cx="%d" cy="%d" r="14" fill="#FFF" stroke="#555" stroke-width="3"/>' % (x + 14, cy))
        if on:
            s.add('<circle cx="%d" cy="%d" r="7" fill="#000"/>' % (x + 14, cy))
    s.text(x + 44, cy + 9, text, c=W[3] if shaded else W[7])


def window(s, x, y, w, h, title, vscroll=False, hscroll=False, focus=True, vtop=0):
    """Outline, title bar (back, close, title, toggle size) and scroll bars;
    returns the work area's box."""
    s.rect(x, y, w, h, W[1], W[7], 2)
    s.rect(x, y, w, 44, W[12] if focus else W[2], W[7], 2)
    for bx, glyph in ((x, "back"), (x + 44, "close"), (x + w - 44, "toggle")):
        slab(s, bx, y, 44, 44, W[1])
        if glyph == "close":
            s.line(bx + 12, y + 12, bx + 32, y + 32, W[7], 4); s.line(bx + 32, y + 12, bx + 12, y + 32, W[7], 4)
        elif glyph == "back":
            s.rect(bx + 10, y + 10, 18, 18, W[1], W[7], 2); s.rect(bx + 18, y + 18, 18, 18, W[0], W[7], 2)
        else:
            s.rect(bx + 10, y + 10, 24, 24, W[0], W[7], 2); s.rect(bx + 10, y + 10, 12, 12, W[2], W[7], 2)
    s.text(x + w // 2, y + 31, title, anchor="middle")
    wx, wy, ww, wh = x, y + 44, w, h - 44
    if vscroll:
        s.rect(x + w - 40, y + 44 + vtop, 40, h - 44 - vtop - (40 if hscroll else 0), W[2], W[7], 2)
        s.rect(x + w - 36, y + 84 + vtop, 32, (h - 44) // 2, W[1], W[5], 2)
        ww -= 40
    if hscroll:
        s.rect(x, y + h - 40, w - 40, 40, W[2], W[7], 2)
        wh -= 40
    if vscroll or hscroll:
        slab(s, x + w - 40, y + h - 40, 40, 40, W[1])
    return wx, wy, ww, wh


def sprite_disc(s, x, y, kind, big=False):
    """Stand-ins for the disc sprites (the real ones are the Filer's)."""
    z = 2 if big else 1
    if kind == "sd":
        s.add('<path d="M%d %d h%d l%d %d v%d h-%d z" fill="#335" stroke="#000" stroke-width="2"/>'
              % (x, y, 24 * z, 8 * z, 8 * z, 26 * z, 32 * z))
        s.rect(x + 4 * z, y + 4 * z, 20 * z, 8 * z, W[12])
    elif kind == "usb":
        s.rect(x + 4 * z, y + 2 * z, 26 * z, 26 * z, W[5], W[7], 2)
        s.rect(x + 10 * z, y + 28 * z, 14 * z, 6 * z, W[3], W[7], 2)
    elif kind == "hd":
        s.rect(x, y + 6 * z, 34 * z, 22 * z, W[3], W[7], 2)
        s.add('<circle cx="%d" cy="%d" r="%d" fill="#0C0"/>' % (x + 28 * z, y + 22 * z, 3 * z))
    elif kind == "image":
        s.rect(x + 2 * z, y, 30 * z, 34 * z, W[0], W[7], 2)
        s.rect(x + 8 * z, y + 4 * z, 18 * z, 10 * z, W[3])
    elif kind == "ram":
        s.rect(x, y + 8 * z, 34 * z, 16 * z, W[13], W[7], 2)
        for i in range(4):
            s.rect(x + (4 + 8 * i) * z, y + 11 * z, 5 * z, 10 * z, W[7])


def human(b):
    for u in ("B", "KB", "MB", "GB", "TB"):
        if b < 1024 or u == "TB":
            return ("%.1f %s" % (b, u)) if u != "B" else "%d B" % b
        b /= 1024.0


def segments(parts, width, minw=280):
    total = sum(p["size"] for p in parts)
    n = len(parts)
    rest = width - minw * n
    xs = []
    for p in parts:
        xs.append(minw + int(rest * p["size"] / total))
    xs[-1] += width - sum(xs)
    return xs


def device_band(s, x, y, w, dev, selected=None):
    """One device: its label block and its bar of volumes."""
    h = 120
    sprite_disc(s, x + 12, y + 18, dev["sprite"], big=True)
    s.text(x + 90, y + 34, dev["title"], bold=True)
    s.text(x + 90, y + 66, dev["line2"], size=22)
    s.text(x + 90, y + 94, dev["line3"], size=22, c=W[5])
    bx, bw = x + 380, w - 380 - 16
    xs = segments(dev["parts"], bw)
    px = bx
    for p, pw in zip(dev["parts"], xs):
        colour, fsname = FS[p["fs"]]
        sel = selected == p.get("name")
        fill = W[12] if sel else (W[2] if p["fs"] == "free" else W[0])
        s.rect(px, y + 8, pw - 6, 104, fill, W[7] if sel else W[5], 4 if sel else 2)
        s.rect(px + 2, y + 10, pw - 10, 14, colour)
        if p["fs"] == "free":
            s.text(px + 12, y + 56, "Unallocated", size=22, bold=True)
            s.text(px + 12, y + 84, human(p["size"]), size=22)
        else:
            s.text(px + 12, y + 52, p["name"], size=24, bold=True)
            if p.get("locked"):
                lx = px + pw - 40
                s.rect(lx, y + 36, 22, 18, W[14], W[7], 2)
                s.add('<path d="M%d %d v-8 a7 7 0 0 1 14 0 v8" stroke="#000" stroke-width="3" fill="none"/>' % (lx + 4, y + 36))
            s.text(px + 12, y + 78, "%s, %s" % (fsname, human(p["size"])), size=22)
            if "used" in p:
                s.text(px + 12, y + 102, "%s free%s" % (human(p["size"] - p["used"]), p.get("tag", "")),
                       size=20, c=W[5])
                uw = pw - 20
                s.rect(px + 8, y + 104 - 0, uw, 4, W[2])
                s.rect(px + 8, y + 104, int(uw * p["used"] / p["size"]), 4, W[5])
            elif "tag" in p:
                s.text(px + 12, y + 102, p["tag"].lstrip(", "), size=20, c=W[5])
        px += pw
    return h


GB, MB, KB = 1 << 30, 1 << 20, 1 << 10
DEVICES = [
    dict(sprite="sd", title="SD card", line2="SD0, 14.8 GB, MBR", line3="SC16G, boot device",
         parts=[dict(name="Loader", fs="FAT32", size=256 * MB, used=58 * MB, locked=True, tag=", firmware"),
                dict(name="HardDisc", fs="G", size=int(14.6 * GB), used=int(5.5 * GB), tag=", boot disc")]),
    dict(sprite="usb", title="USB stick", line2="USB0, 29.3 GB, MBR", line3="SanDisk Ultra, removable",
         parts=[dict(name="STICK", fs="exFAT", size=int(29.3 * GB), used=int(17.3 * GB))]),
    dict(sprite="hd", title="USB disc", line2="USB1, 931.5 GB, GPT", line3="WD Elements 25A2",
         parts=[dict(name="Windows", fs="NTFS", size=500 * GB, used=212 * GB, tag=", read only"),
                dict(name="Archive", fs="G", size=300 * GB, used=41 * GB),
                dict(name="", fs="free", size=int(131.5 * GB))]),
    dict(sprite="image", title="Image file", line2="Loop0, 800 KB", line3="$.Images.Games/adf",
         parts=[dict(name="Games", fs="E", size=800 * KB, used=612 * KB)]),
    dict(sprite="ram", title="Memory", line2="RAM discs and tmpfs", line3="Configure: RAM discs",
         parts=[dict(name="RamDisc0", fs="RAM", size=4 * MB, used=int(1.2 * MB), tag=" of limit"),
                dict(name="tmpfs", fs="tmpfs", size=8 * MB, tag=", Unix only, 3.1 MB in use")]),
]


# ---------------------------------------------------------- 1: main window
def main_window():
    s = S(1760, 1340)
    X, Y, WW, HH = 40, 30, 1680, 1280
    wx, wy, ww, wh = window(s, X, Y, WW, HH, "Disc manager", vscroll=True, vtop=76)
    # toolbar pane (attached to the top, as NetSurf's and Paint's are)
    s.rect(wx, wy, ww + 40, 76, W[1]); s.line(wx, wy + 76, wx + ww + 40, wy + 76, W[7])
    bx = wx + 12
    for t, wdt, sh in (("Open", 116, False), ("Dismount", 156, False), ("Eject", 116, True),
                       ("Name...", 136, False), ("Check...", 144, False), ("Format...", 156, True),
                       ("Partitions...", 196, False), ("Image...", 140, False), ("Info...", 120, False)):
        button(s, bx, wy + 12, wdt, t, shaded=sh)
        bx += wdt + 10
    s.text(wx + ww - 16, wy + 50, "Selected: HardDisc", anchor="end", size=22, c=W[5])
    # map
    y = wy + 92
    s.text(wx + 16, y + 20, "Devices", bold=True)
    y += 36
    for d in DEVICES:
        device_band(s, wx + 8, y, ww - 8, d, selected="HardDisc")
        y += 126
    # key
    kx = wx + 388
    for k in ("G", "E", "FAT32", "exFAT", "NTFS", "RAM", "free"):
        c, n = FS[k]
        s.rect(kx, y + 4, 26, 16, c, W[7], 1)
        s.text(kx + 34, y + 20, n, size=20)
        kx += 34 + len(n) * 12 + 36
    y += 40
    # volume list: a pane with a heading row
    s.text(wx + 16, y + 20, "Volumes", bold=True)
    y += 34
    cols = [("", 50), ("Name", 200), ("Filing system", 190), ("Device", 150), ("Size", 150),
            ("Free", 150), ("Free %", 110), ("State", 600)]
    s.rect(wx + 8, y, ww - 16, 40, W[2], W[5], 2)
    cx = wx + 8
    for c, cw in cols:
        s.text(cx + 8, y + 28, c, size=22, bold=True)
        cx += cw
    y += 40
    rows = [("sd", "Loader", "FatFS (FAT32)", "SD0/1", "256.0 MB", "198.0 MB", "77", "Mounted at $.!Boot.Loader, firmware"),
            ("sd", "HardDisc", "ADFS (G)", "SD0/2", "14.6 GB", "9.1 GB", "62", "Mounted, boot disc, 41 files open"),
            ("usb", "STICK", "FatFS (exFAT)", "USB0/1", "29.3 GB", "12.0 GB", "41", "Mounted, removable"),
            ("hd", "Windows", "NTFS", "USB1/1", "500.0 GB", "288.0 GB", "58", "Mounted, read only"),
            ("hd", "Archive", "ADFS (G)", "USB1/2", "300.0 GB", "259.0 GB", "86", "Not mounted"),
            ("image", "Games", "ADFS (E)", "Loop0", "800.0 KB", "188.0 KB", "24", "Mounted, image file"),
            ("ram", "RamDisc0", "RAM", "memory", "4.0 MB", "2.8 MB", "70", "Mounted, limit 4 MB")]
    for i, r in enumerate(rows):
        sel = r[1] == "HardDisc"
        s.rect(wx + 8, y, ww - 16, 44, W[7] if sel else W[0])
        cx = wx + 8
        for j, (c, cw) in enumerate(cols):
            if j == 0:
                sprite_disc(s, cx + 10, y + 5, r[0])
            else:
                s.text(cx + 8, y + 31, r[j], size=22, c=W[0] if sel else W[7])
            cx += cw
        y += 44
    s.rect(wx + 8, y - 44 * len(rows) - 40, ww - 16, 44 * len(rows) + 40, "none", W[5], 2)
    s.save("main.svg")
    return y


# ------------------------------------------------- 2: format dialogue
def format_dialogue():
    s = S(976, 880)
    X, Y, WW, HH = 40, 30, 896, 820
    wx, wy, ww, wh = window(s, X, Y, WW, HH, "Format STICK")
    gx, gw = wx + 20, ww - 40
    y = wy + 30
    group(s, gx, y, gw, 140, "Disc")
    label(s, gx + 32, y + 30, "STICK, on the USB stick USB0 (SanDisk Ultra), partition 1", anchor="start")
    label(s, gx + 32, y + 74, "29.3 GB, exFAT, 17.3 GB used by 2,140 objects", anchor="start")
    y += 160
    group(s, gx, y, gw, 330, "New format")
    radio(s, gx + 32, y + 36, "ADFS G: RISC OS and Unix files (this computer)", on=True)
    radio(s, gx + 32, y + 84, "FAT32: other computers, files up to 4 GB")
    radio(s, gx + 32, y + 132, "exFAT: other computers, large files")
    label(s, gx + 232, y + 186, "Disc name")
    field(s, gx + 252, y + 186, 300, "STICK")
    label(s, gx + 572, y + 186, "up to 10 characters", anchor="start", c=W[5])
    radio(s, gx + 32, y + 260, "Read every sector back afterwards (slow)", square=True)
    y += 350
    group(s, gx, y, gw, 190, "What will be lost")
    s.text(gx + 32, y + 52, "Everything on STICK: 2,140 objects, 17.3 GB.", c=W[11], bold=True)
    s.text(gx + 32, y + 92, "Nothing on it is open now.  It will be dismounted first,", size=24)
    s.text(gx + 32, y + 124, "and its icon goes from the icon bar until the format", size=24)
    s.text(gx + 32, y + 156, "is finished.  There is no way to undo this.", size=24)
    y += 210
    button(s, wx + ww - 20 - 184 - 16 - 168, y + 20, 168, "Cancel")
    button(s, wx + ww - 20 - 184, y + 20, 184, "Format")
    s.text(gx, y + 54, "Return does nothing here", size=20, c=W[5])
    s.save("format.svg")


# ------------------------------------------- 3: partitions and apply
def partition_window():
    s = S(1660, 1240)
    X, Y, WW, HH = 40, 30, 1580, 760
    wx, wy, ww, wh = window(s, X, Y, WW, HH, "Partitions on USB1 (WD Elements 25A2, 931.5 GB)")
    y = wy + 24
    dev = dict(DEVICES[2]); dev["parts"] = [dict(name="Windows", fs="NTFS", size=500 * GB, used=212 * GB, tag=", read only"),
                                           dict(name="Archive", fs="G", size=300 * GB, used=41 * GB),
                                           dict(name="Photos  (new)", fs="G", size=int(131.5 * GB), tag=", to be made")]
    device_band(s, wx + 8, y, ww - 8, dev, selected="Photos  (new)")
    y += 140
    cols = [("#", 60), ("Name", 230), ("Type", 300), ("Start", 220), ("Size", 200), ("State", 500)]
    s.rect(wx + 20, y, ww - 40, 40, W[2], W[5], 2)
    cx = wx + 20
    for c, cw in cols:
        s.text(cx + 8, y + 28, c, size=22, bold=True); cx += cw
    y += 40
    rows = [("1", "Windows", "Microsoft basic data", "1 MB", "500.0 GB", "Mounted, read only"),
            ("2", "Archive", "RISC OS ADFS G", "500.0 GB", "300.0 GB", "Not mounted"),
            ("3", "Photos", "RISC OS ADFS G", "800.0 GB", "131.5 GB", "New: to be made and formatted")]
    for r in rows:
        sel = r[0] == "3"
        s.rect(wx + 20, y, ww - 40, 44, W[7] if sel else W[0])
        cx = wx + 20
        for j, (c, cw) in enumerate(cols):
            s.text(cx + 8, y + 31, r[j], size=22, c=W[0] if sel else W[7]); cx += cw
        y += 44
    s.rect(wx + 20, y - 172, ww - 40, 172, "none", W[5], 2)
    y += 24
    button(s, wx + 20, y, 150, "New..."); button(s, wx + 180, y, 150, "Delete", shaded=True)
    button(s, wx + 340, y, 150, "Resize..."); button(s, wx + 500, y, 230, "Partition table...")
    y += 80
    group(s, wx + 20, y, ww - 40, 100, "Changes waiting (nothing is written until Apply)")
    s.text(wx + 52, y + 64, "1. Make partition 3, 131.5 GB from 800.0 GB, type ADFS G, and format it as ADFS G, named Photos.", size=22)
    y += 120
    button(s, wx + ww - 20 - 184 - 16 - 168 - 16 - 168, y, 168, "Undo")
    button(s, wx + ww - 20 - 184 - 16 - 168, y, 168, "Cancel")
    button(s, wx + ww - 20 - 184, y, 184, "Apply...")
    # the confirmation, for the boot device's case
    X2, Y2, W2, H2 = 420, 700, 896, 520
    wx, wy, ww, wh = window(s, X2, Y2, W2, H2, "Change the boot device's partitions?")
    gx = wx + 20
    s.text(gx + 12, wy + 50, "SD0 is the card this computer started from.", bold=True)
    s.text(gx + 12, wy + 90, "Changes: 1. Delete partition 3 (Scratch, FAT32, 2.0 GB).", size=24)
    s.text(gx + 12, wy + 124, "Lost: everything on Scratch, 84 objects, 310 MB.", size=24, c=W[11])
    s.text(gx + 12, wy + 158, "Loader (partition 1) and HardDisc (partition 2) are not", size=24)
    s.text(gx + 12, wy + 190, "touched.  If the computer loses power while the table", size=24)
    s.text(gx + 12, wy + 222, "is written it may not start; keep a card image.", size=24)
    label(s, gx + 12, wy + 262, "Type the device's name, SD0, to go on:", anchor="start")
    field(s, gx + 560, wy + 262, 200, "")
    button(s, wx + ww - 20 - 184 - 16 - 168, wy + 360, 168, "Cancel")
    button(s, wx + ww - 20 - 184, wy + 360, 184, "Apply", shaded=True)
    s.text(gx + 12, wy + 400, "Apply is shaded until SD0 is typed", size=20, c=W[5])
    s.save("partitions.svg")


# ------------------------------------------------------ 4: device info
def info_window():
    s = S(976, 920)
    X, Y, WW, HH = 40, 30, 896, 860
    wx, wy, ww, wh = window(s, X, Y, WW, HH, "SD card SD0")
    gx, gw = wx + 20, ww - 40
    y = wy + 30
    rows1 = [("Maker", "SanDisk (&03)"), ("Product", "SC16G, revision 8.0"), ("Serial number", "&1A2B3C4D"),
             ("Made", "06/2025"), ("Capacity", "14.8 GB, 31,116,288 sectors of 512 bytes"),
             ("Speed", "class 10, UHS 1, A1"), ("Bus", "4 bits, 50 MHz high speed, SDHOST with DMA")]
    group(s, gx, y, gw, 40 + 52 * len(rows1), "Card")
    yy = y + 30
    for k, v in rows1:
        label(s, gx + 252, yy, k); slab(s, gx + 272, yy, gw - 292, 52, W[1], out=False); s.text(gx + 284, yy + 35, v); yy += 52
    y += 60 + 52 * len(rows1)
    rows2 = [("Table", "MBR, signature &52534F36, 2 partitions"), ("Read", "3.2 GB since start-up"),
             ("Written", "418 MB since start-up, no failed writes")]
    group(s, gx, y, gw, 40 + 52 * len(rows2), "Use")
    yy = y + 30
    for k, v in rows2:
        label(s, gx + 252, yy, k); slab(s, gx + 272, yy, gw - 292, 52, W[1], out=False); s.text(gx + 284, yy + 35, v); yy += 52
    y += 60 + 52 * len(rows2)
    s.text(gx + 12, y + 30, "SD cards do not report wear.  Benchmark measures speed.", size=22, c=W[5])
    y += 60
    button(s, gx, y, 200, "Benchmark...")
    button(s, wx + ww - 20 - 184, y, 184, "Close")
    s.save("info.svg")


# ---------------------------------------------------- 5: RAM discs page
def ram_page():
    s = S(976, 940)
    X, Y, WW, HH = 40, 30, 896, 880
    wx, wy, ww, wh = window(s, X, Y, WW, HH, "RAM discs")
    gx, gw = wx + 20, ww - 40
    y = wy + 16 + 14
    group(s, gx, y, gw, 340, "RAM discs")
    ly = y + 40
    cols = [("", 50), ("Name", 260), ("In use", 170), ("Limit", 170), ("At start-up", 150)]
    s.rect(gx + 32, ly, gw - 64, 40, W[2], W[5], 2)
    cx = gx + 32
    for c, cw in cols:
        s.text(cx + 8, ly + 28, c, size=22, bold=True); cx += cw
    ly += 40
    rows = [("RamDisc0", "1.2 MB", "4.0 MB", "Yes"), ("Build", "212.0 MB", "512.0 MB", "Yes"),
            ("Scratch", "0 B", "No limit", "No")]
    for i, r in enumerate(rows):
        sel = i == 1
        s.rect(gx + 32, ly, gw - 64, 44, W[7] if sel else W[0])
        cx = gx + 32
        sprite_disc(s, cx + 10, ly + 5, "ram")
        cx += 50
        for j, v in enumerate(r):
            s.text(cx + 8, ly + 31, v, size=22, c=W[0] if sel else W[7]); cx += cols[j + 1][1]
        ly += 44
    s.rect(gx + 32, ly, gw - 64, 44, W[0]); ly += 44
    s.rect(gx + 32, y + 40, gw - 64, 40 + 44 * 4, "none", W[5], 2)
    button(s, gx + 32, ly + 16, 168, "Add...")
    button(s, gx + 216, ly + 16, 168, "Remove...")
    y += 340 + 12 + 14
    group(s, gx, y, gw, 252, "Build")
    yy = y + 40
    label(s, gx + 252, yy, "Name"); field(s, gx + 272, yy, 300, "Build")
    yy += 60
    radio(s, gx + 32, yy + 4, "Limit", on=True, square=True)
    field(s, gx + 272, yy, 140, "512")
    for k, a in enumerate(("up", "down")):
        slab(s, gx + 420 + k * 52, yy + 4, 44, 44)
        s.add('<path d="M%d %d l12 %d l12 %d z" fill="#000"/>' % (gx + 430 + k * 52, yy + (34 if a == "up" else 16),
                                                              -18 if a == "up" else 18, 18 if a == "up" else -18))
    label(s, gx + 532, yy, "megabytes", anchor="start")
    yy += 60
    radio(s, gx + 32, yy + 4, "Make it when the computer starts", on=True, square=True)
    yy += 52
    s.text(gx + 32, yy + 30, "212.0 MB in use.  612.0 MB of the computer's memory is free.", size=22, c=W[5])
    y += 252 + 12 + 14
    s.text(gx, y + 30, "Unix's /dev/shm and /tmp are tmpfs (3.1 MB in use), not a RAM disc.", size=22, c=W[5])
    s.text(gx, y + 62, "A RAM disc's files are lost when the computer is switched off.", size=22, c=W[5])
    y += 90
    button(s, gx, y + 8, 168, "Default")
    button(s, wx + ww - 20 - 184 - 16 - 168, y + 8, 168, "Cancel")
    button(s, wx + ww - 20 - 184, y, 184, "Set", default=True, h=68)
    s.save("ramdiscs.svg")


main_window(); format_dialogue(); partition_window(); info_window(); ram_page()
print("written to", OUT)
