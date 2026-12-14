#!/usr/bin/env python3
"""Mock-ups for the reshaped Discs page (14/12/2026, tdiscui), in the
Network page's pattern: section buttons along the top, the discs as
bands, and below them the chosen thing's own panel with what can be done
to it, in place.  Pixels at 1920 x 1080, as the Pi 5 shows the page.
python3 mkmockups.py OUTDIR"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
F = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
FB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
f13 = ImageFont.truetype(F, 13); f12 = ImageFont.truetype(F, 12); f13b = ImageFont.truetype(FB, 13)
BG, LINE, WHITE, SEL, BLUE = "#E3E3E3", "#BDBDBD", "#FFFFFF", "#C9DBF6", "#2D74DA"
GREY, DARK, RED = "#777777", "#000000", "#C62828"
COL = {"ADFS": "#1E3F99", "FAT32": "#2E9E4E", "free": "#A0A0A0", "RAM": "#E8B820"}


def button(d, x, y, w, text, default=False, shaded=False):
    if default:
        d.rounded_rectangle((x, y, x + w, y + 30), 4, fill=BLUE)
        d.text((x + w // 2, y + 15), text, fill=WHITE, font=f13, anchor="mm")
    else:
        d.rounded_rectangle((x, y, x + w, y + 26), 3, fill=WHITE, outline=LINE)
        d.text((x + w // 2, y + 13), text, fill=GREY if shaded else DARK, font=f13, anchor="mm")


def field(d, x, y, w, text):
    d.rectangle((x, y, x + w, y + 24), fill=WHITE, outline=LINE)
    d.text((x + 6, y + 12), text, fill=DARK, font=f13, anchor="lm")


def radio(d, x, y, text, on=False, shaded=False):
    d.ellipse((x, y, x + 14, y + 14), fill=WHITE, outline=BLUE if on else GREY)
    if on:
        d.ellipse((x + 3, y + 3, x + 11, y + 11), fill=BLUE)
    d.text((x + 22, y + 7), text, fill=GREY if shaded else DARK, font=f13, anchor="lm")


def tick(d, x, y, text, on=True):
    d.rounded_rectangle((x, y, x + 14, y + 14), 2, fill=BLUE if on else WHITE, outline=BLUE if on else GREY)
    if on:
        d.line((x + 3, y + 7, x + 6, y + 11, x + 11, y + 3), fill=WHITE, width=2)
    d.text((x + 22, y + 7), text, fill=DARK, font=f13, anchor="lm")


def group(d, x, y, w, h, title):
    d.rounded_rectangle((x, y + 8, x + w, y + h), 4, fill=WHITE, outline=LINE)
    d.text((x + 4, y), title, fill=DARK, font=f13, anchor="lm")


def segment(d, x, y, w, h, kind, l1, l2, l3, sel=False):
    d.rectangle((x, y, x + w, y + h), fill=SEL if sel else "#EDEDED", outline=LINE)
    d.rectangle((x + 1, y + 1, x + w - 1, y + 5), fill=COL[kind])
    d.text((x + 8, y + 18), l1, fill=DARK, font=f13, anchor="lm")
    d.text((x + 8, y + 35), l2, fill=DARK, font=f13, anchor="lm")
    d.text((x + 8, y + 52), l3, fill=GREY, font=f13, anchor="lm")


def device(d, y, icon, l1, l2, l3, segs):
    d.rounded_rectangle((16, y + 16, 44, y + 44), 4, fill=icon)
    d.text((56, y + 12), l1, fill=DARK, font=f13, anchor="lm")
    d.text((56, y + 30), l2, fill=DARK, font=f13, anchor="lm")
    d.text((56, y + 48), l3, fill=GREY, font=f13, anchor="lm")
    x = 200
    for w, kind, a, b, c, sel in segs:
        segment(d, x, y, w, 62, kind, a, b, c, sel)
        x += w + 6


def page(name, selected, panel):
    W, H = 860, 980
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W, 28), fill="#D2D2D6")
    d.text((W // 2, 14), "Discs", fill=DARK, font=f13b, anchor="mm")
    x = 8
    for t, on in (("Discs", True), ("RAM discs", False), ("Images", False), ("Speed test", False)):
        w = d.textlength(t, font=f13) + 26
        d.rounded_rectangle((x, 38, x + w, 64), 3, fill="#E6E6EA" if on else WHITE, outline=LINE)
        d.text((x + w / 2, 51), t, fill=DARK, font=f13, anchor="mm")
        x += w + 6
    d.text((W - 10, 51), "Selected: " + selected, fill=DARK, font=f13, anchor="rm")
    d.text((12, 84), "Discs", fill=DARK, font=f13, anchor="lm")
    device(d, 98, "#9AA7B5", "SD card", "SD0, 57.6 GB, MBR", "started from it",
           [(126, "FAT32", "Loader", "FAT32, 134 MB", "25 MB free", False),
            (520, "FAT32", "HardDisc", "FAT32, 57.5 GB", "53.7 GB free", False)])
    nv = [(652, "free", "Free space", "128.0 GB, not used", "Choose it to make a disc here", name == "free")]
    if name != "free":
        nv = [(652, "ADFS", "Storage", "ADFS G, 128.0 GB", "127.9 GB free, mounted", True)]
    device(d, 172, "#9AA7B5", "NVMe drive", "NVMe0, 128.0 GB" + (", MBR" if name != "free" else ", blank"),
           "EDILOCA EN680E", nv)
    device(d, 246, COL["RAM"], "Memory", "RAM discs", "the RAM discs page",
           [(200, "RAM", "RamDisc0", "RAM, 64 MB", "64 MB free", False)])
    x = 200
    for k, t in (("ADFS", "ADFS G"), ("FAT32", "FAT32"), ("free", "Free space"), ("RAM", "RAM")):
        d.rectangle((x, 324, x + 10, 334), fill=COL[k]); d.text((x + 16, 329), t, fill=DARK, font=f12, anchor="lm")
        x += d.textlength(t, font=f12) + 40
    d.line((8, 346, W - 8, 346), fill=LINE)
    panel(d, W)
    im.save(os.path.join(OUT, name + ".png"))


def free_panel(d, W):
    d.text((12, 364), "Free space on NVMe0: 128.0 GB.  The drive is blank: an MBR is made with the disc.",
           fill=DARK, font=f13, anchor="lm")
    group(d, 8, 384, W - 16, 236, "Make a disc here")
    d.text((120, 420), "Size", fill=DARK, font=f13, anchor="rm")
    field(d, 130, 408, 120, "128.0"); d.text((258, 420), "GB of 128.0 GB (all of it)", fill=DARK, font=f13, anchor="lm")
    d.text((120, 452), "Format", fill=DARK, font=f13, anchor="rm")
    radio(d, 130, 445, "ADFS G (RISC OS)", True); radio(d, 330, 445, "FAT32 (any computer)")
    radio(d, 530, 445, "exFAT (large files)"); radio(d, 130, 471, "ext4 (Linux)")
    radio(d, 330, 471, "Btrfs (Linux)"); radio(d, 530, 471, "UFS2 (BSD)")
    radio(d, 130, 497, "None: leave the space for later")
    d.text((120, 536), "Name", fill=DARK, font=f13, anchor="rm")
    field(d, 130, 524, 200, "Storage")
    tick(d, 350, 529, "Encrypt it (asks for a passphrase)", on=False)
    d.text((130, 574), "Nothing on NVMe0 is lost.  It is mounted as ADFS::Storage when made.", fill=GREY,
           font=f13, anchor="lm")
    button(d, W - 150, 566, 130, "Make the disc", default=True)
    group(d, 8, 640, W - 16, 96, "Progress")
    d.rectangle((24, 664, W - 24, 680), fill=WHITE, outline=LINE)
    d.rectangle((25, 665, 25 + int((W - 50) * 0.62), 679), fill="#2E9E4E")
    d.text((24, 704), "Step 3 of 3: formatting ADFS G, 62% (the desktop can be used meanwhile)", fill=DARK,
           font=f13, anchor="lm")
    d.text((24, 768), "Steps, each said when it is done: 1 MBR written   2 partition made (type &DA)   "
           "3 formatted and mounted", fill=GREY, font=f12, anchor="lm")
    button(d, W - 100, 930, 84, "Close", default=True)


def disc_panel(d, W):
    d.text((12, 364), "Storage: ADFS G on NVMe0/1, 128.0 GB, 127.9 GB free.  Mounted.", fill=DARK, font=f13,
           anchor="lm")
    group(d, 8, 384, W - 16, 132, "This disc")
    d.text((120, 420), "Name", fill=DARK, font=f13, anchor="rm")
    field(d, 130, 408, 200, "Storage"); button(d, 340, 407, 80, "Rename")
    x = 130
    for t in ("Open", "Dismount", "Eject", "Check...", "Encrypt...", "Info..."):
        w = d.textlength(t, font=f13) + 28
        button(d, x, 446, w, t); x += w + 8
    d.text((130, 496), "Eject dismounts every disc on NVMe0 so it can be taken out.", fill=GREY, font=f13,
           anchor="lm")
    group(d, 8, 536, W - 16, 236, "Change it (an administrator's)")
    d.text((120, 572), "Size", fill=DARK, font=f13, anchor="rm")
    field(d, 130, 560, 120, "128.0"); d.text((258, 572), "GB: up to 128.0 GB here", fill=DARK, font=f13,
                                           anchor="lm")
    button(d, W - 150, 559, 130, "Resize", shaded=True)
    d.text((130, 600), "ADFS G cannot be resized in place; free space after it can be added.", fill=GREY,
           font=f12, anchor="lm")
    d.text((120, 636), "Format as", fill=DARK, font=f13, anchor="rm")
    d.rectangle((130, 624, 330, 648), fill=WHITE, outline=LINE)
    d.text((136, 636), "ADFS G (RISC OS)", fill=DARK, font=f13, anchor="lm"); d.text((320, 636), "v", fill=GREY,
                                                                                    font=f13, anchor="rm")
    button(d, W - 150, 623, 130, "Erase and format")
    d.text((120, 690), "Type", fill=DARK, font=f13, anchor="rm")
    field(d, 130, 678, 120, "")
    d.text((260, 690), "Storage to erase it or delete it: everything on it (8 KB) is lost.", fill=RED,
           font=f13, anchor="lm")
    button(d, W - 150, 721, 130, "Delete partition")
    group(d, 8, 792, W - 16, 96, "Progress")
    d.rectangle((24, 816, W - 24, 832), fill=WHITE, outline=LINE)
    d.text((24, 856), "Nothing under way.", fill=GREY, font=f13, anchor="lm")
    button(d, W - 100, 930, 84, "Close", default=True)


page("free", "NVMe0, free space", free_panel)
page("disc", "Storage (NVMe0/1)", disc_panel)
