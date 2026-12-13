#!/usr/bin/env python3
"""Mock-ups for Doc/Plans/InstallToDisc: drawn (not rendered from the
Templates), in the Configure pages' 5.30 look as the Users page shows it
(Backups/fus-phase6/classic-4-configure-users.png): cream title bar, grey
work area, titled group frames, 3D action buttons, white sunken lists.
One pixel = two OS units, as a 1920 x 1080 desktop shows them."""
import sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
F = "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"
FB = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
f15 = ImageFont.truetype(F, 15)
f13 = ImageFont.truetype(F, 13)
f15b = ImageFont.truetype(FB, 15)
f12 = ImageFont.truetype(F, 12)

GREY, WHITE, BLACK = "#DDDDDD", "#FFFFFF", "#000000"
MID, DARK, CREAM, RED = "#999999", "#777777", "#EEEEBB", "#DD0000"
BLUE, SHADE, BACK = "#004499", "#999999", "#8899AA"


def window(d, x, y, w, h, title):
    d.rectangle([x, y, x + w, y + h], fill=GREY, outline=BLACK)
    d.rectangle([x, y, x + w, y + 28], fill=CREAM, outline=BLACK)
    for bx in (x, x + 28):
        d.rectangle([bx, y, bx + 28, y + 28], fill=GREY, outline=BLACK)
    d.line([x + 34, y + 6, x + 50, y + 22], fill=BLACK, width=2)
    d.line([x + 50, y + 6, x + 34, y + 22], fill=BLACK, width=2)
    d.rectangle([x + w - 28, y, x + w, y + 28], fill=GREY, outline=BLACK)
    d.text((x + w / 2, y + 14), title, font=f15, fill=BLACK, anchor="mm")


def group(d, x, y, w, h, title):
    d.rectangle([x, y, x + w, y + h], outline=MID)
    d.line([x + 1, y + 1, x + w - 1, y + 1], fill=WHITE)
    tw = d.textlength(title, font=f13)
    d.rectangle([x + 8, y - 8, x + 20 + tw, y + 8], fill=GREY)
    d.text((x + 13, y), title, font=f13, fill=BLACK, anchor="lm")


def button(d, x, y, w, text, default=False, shaded=False, h=28):
    if default:
        d.rectangle([x - 4, y - 4, x + w + 4, y + h + 4], outline=BLUE, width=2)
    d.rectangle([x, y, x + w, y + h], fill=GREY, outline=DARK)
    d.line([x, y, x + w, y], fill=WHITE)
    d.line([x, y, x, y + h], fill=WHITE)
    d.text((x + w / 2, y + h / 2), text, font=f15, fill=SHADE if shaded else BLACK, anchor="mm")


def tick(d, x, y, on=True, text="", shaded=False):
    d.rectangle([x, y, x + 16, y + 16], fill=WHITE, outline=DARK)
    if on:
        d.line([x + 3, y + 8, x + 7, y + 12, x + 13, y + 3], fill=BLACK, width=2)
    d.text((x + 26, y + 8), text, font=f15, fill=SHADE if shaded else BLACK, anchor="lm")


def radio(d, x, y, on=True, text="", shaded=False):
    d.ellipse([x, y, x + 16, y + 16], fill=WHITE, outline=DARK)
    if on:
        d.ellipse([x + 5, y + 5, x + 11, y + 11], fill=BLACK)
    d.text((x + 26, y + 8), text, font=f15, fill=SHADE if shaded else BLACK, anchor="lm")


def t(d, x, y, s, font=f15, fill=BLACK, anchor="lm"):
    d.text((x, y), s, font=font, fill=fill, anchor=anchor)


def field(d, x, y, w, s, h=26):
    d.rectangle([x, y, x + w, y + h], fill=WHITE, outline=DARK)
    t(d, x + 6, y + h / 2, s)


def well(d, x, y, w, frac, h=18):
    d.rectangle([x, y, x + w, y + h], fill=WHITE, outline=DARK)
    if frac > 0:
        d.rectangle([x + 2, y + 2, x + 2 + int((w - 4) * frac), y + h - 2], fill="#00CC00")


def label(img, text):
    d = ImageDraw.Draw(img)
    tw = d.textlength(text, font=f15)
    d.rounded_rectangle([12, 10, 36 + tw, 40], 12, fill="#333344")
    d.text((24, 25), text, font=f15, fill=WHITE, anchor="lm")


# ------------------------------------------------------------------ 1: the group
def board_group():
    img = Image.new("RGB", (900, 760), BACK)
    d = ImageDraw.Draw(img)
    label(img, "Mock-up (drawn, not from the Templates): Board page, Pi 5, started from its SD card")
    X, Y, W = 40, 60, 820
    window(d, X, Y, W, 680, "Board")
    gx, gw = X + 24, W - 48
    # This computer, collapsed to its last rows for the picture
    group(d, gx, Y + 50, gw, 64, "This computer")
    t(d, gx + 120, Y + 70, "Storage", anchor="rm")
    t(d, gx + 132, Y + 70, "SD card SD0 32 GB (started from it); NVMe NVMe0 500 GB; USB USB0 32 GB")
    t(d, gx + 132, Y + 96, "(the board's other rows as now)", font=f13, fill=DARK)

    gy = Y + 140
    group(d, gx, gy, gw, 470, "Install to another disc")
    # target list
    t(d, gx + 16, gy + 24, "Disc to install to")
    lx, ly, lw = gx + 16, gy + 38, gw - 32
    d.rectangle([lx, ly, lx + lw, ly + 104], fill=WHITE, outline=DARK)
    cols = (lx + 8, lx + 80, lx + 310, lx + 400)
    for i, (cs, sel, sh) in enumerate((
            (("NVMe0", "Samsung SSD 980", "500 GB", "Can start it once NVMe is in the start-up order"), True, False),
            (("USB0", "SanDisk Ultra (USB stick)", "32 GB", "Can start this computer"), False, False),
            (("SD0", "SD card", "32 GB", "Not possible: running from it now"), False, True))):
        ry = ly + 4 + i * 32
        if sel:
            d.rectangle([lx + 2, ry, lx + lw - 2, ry + 30], fill=BLACK)
        for c, s in zip(cols, cs):
            t(d, c, ry + 15, s, fill=WHITE if sel else (SHADE if sh else BLACK))
    # what is on it
    t(d, gx + 16, gy + 162, "NVMe0 now holds: 1 NTFS \"Data\" 500 GB (not mounted)", font=f15)
    # what to install
    t(d, gx + 16, gy + 196, "What to install")
    radio(d, gx + 32, gy + 212, True, "This system as it is: Loader 64 MB and HardDisc, 5.2 GB used")
    radio(d, gx + 32, gy + 238, False, "A fresh system from an image file (drag one here)")
    radio(d, gx + 32, gy + 264, False, "HardDisc only, as a data disc (does not start the computer)")
    tick(d, gx + 32, gy + 296, True, "Grow HardDisc to fill the disc (500 GB)")
    # start-up
    t(d, gx + 16, gy + 336, "Start-up order now: SD card, then USB, then try again.  NVMe is not in it.")
    tick(d, gx + 32, gy + 352, True,
         "Add NVMe to the start-up order, before the SD card (asked again before it is written)")
    # state + buttons
    t(d, gx + 16, gy + 396, "Ready.  Install... erases NVMe0, copies this system to it and reads it back.",
      font=f13, fill=DARK)
    button(d, gx + 16, gy + 424, 190, "Start-up order...")
    button(d, gx + gw - 16 - 120 - 12 - 140, gy + 424, 140, "Install...")
    button(d, gx + gw - 16 - 120, gy + 424, 120, "Stop", shaded=True)
    button(d, X + W - 24 - 120, Y + 680 - 48, 120, "Close", default=True)
    img.save(OUT + "/1-board-group.png")


# ------------------------------------------------------------------ 2: confirm
def confirm():
    img = Image.new("RGB", (900, 700), BACK)
    d = ImageDraw.Draw(img)
    label(img, "Mock-up (drawn): the confirmation, as BoardOK with a start-up order group")
    X, Y, W, H = 40, 60, 820, 620
    window(d, X, Y, W, H, "Install to NVMe0")
    gx, gw = X + 24, W - 48
    group(d, gx, Y + 50, gw, 76, "The disc")
    t(d, gx + 16, Y + 74, "NVMe0: Samsung SSD 980 500 GB, serial S64DNX0R1234")
    t(d, gx + 16, Y + 100, "Now holds: 1 NTFS \"Data\" 500 GB")

    gy = Y + 152
    group(d, gx, gy, gw, 132, "What will happen")
    t(d, gx + 16, gy + 24, "Everything on NVMe0 will be erased: every partition and everything in them.",
      font=f15b, fill=RED)
    t(d, gx + 16, gy + 50, "This system is copied to it from SD0: the Loader and HardDisc, 5.2 GB in use.")
    t(d, gx + 16, gy + 76, "HardDisc is grown to fill NVMe0 the first time it is used.")
    t(d, gx + 16, gy + 102, "About 4 minutes; the desktop can be used meanwhile.")

    gy2 = gy + 158
    group(d, gx, gy2, gw, 186, "Start-up order")
    t(d, gx + 16, gy2 + 24, "Now:    SD card, USB, then try again")
    t(d, gx + 16, gy2 + 50, "After:  NVMe, SD card, USB, then try again", font=f15b)
    t(d, gx + 16, gy2 + 78, "The Raspberry Pi 5 keeps this in its start-up firmware.  It is rewritten at the next")
    t(d, gx + 16, gy2 + 100, "start: about 10 seconds; do not switch off until the desktop appears.  The old order")
    t(d, gx + 16, gy2 + 122, "is kept, and Board > Start-up order... puts it back.")
    tick(d, gx + 16, gy2 + 146, True, "Change the start-up order after the install is checked")

    ty = Y + H - 104
    t(d, gx + 400, ty + 13, "Type NVMe0 to go ahead", anchor="rm")
    field(d, gx + 412, ty, 180, "NVMe0")
    button(d, X + W - 24 - 200 - 12 - 120, Y + H - 52, 120, "Cancel")
    button(d, X + W - 24 - 200, Y + H - 52, 200, "Erase and install")
    img.save(OUT + "/2-confirm.png")


# ------------------------------------------------------------------ 3: progress and after
def progress():
    img = Image.new("RGB", (1760, 520), BACK)
    d = ImageDraw.Draw(img)
    label(img, "Mock-up (drawn): the group while installing (left) and afterwards (right)")
    for n, (X, done) in enumerate(((40, False), (920, True))):
        W, Y = 800, 60
        window(d, X, Y, W, 440, "Board")
        gx, gw = X + 24, W - 48
        group(d, gx, Y + 50, gw, 330, "Install to another disc")
        gy = Y + 50
        steps = ("Clearing NVMe0's start", "Copying the partitions", "Reading them back",
                 "Writing the boot loader and the table", "Reading those back", "Start-up order")
        state = (("Done",) * 6 if done else ("Done", "2.1 GB of 5.2 GB, 38 MB/s", "", "", "", "After the check"))
        for i, (s, st) in enumerate(zip(steps, state)):
            yy = gy + 26 + i * 26
            cur = not done and i == 1
            t(d, gx + 16, yy, s, font=f15b if cur else f15, fill=BLACK if (done or i <= 1) else SHADE)
            t(d, gx + 420, yy, st if not (done and i == 5) else "Set at the next start", fill=DARK)
        if done:
            well(d, gx + 16, gy + 190, gw - 32, 1.0)
            t(d, gx + 16, gy + 226, "Installed and checked: 5.2 GB in 3 min 41 s (40.1 MB/s).")
            t(d, gx + 16, gy + 252, "Start-up order from the next start: NVMe, SD card, USB.")
            t(d, gx + 16, gy + 278, "The old order is kept (12/12/2026 14:05).", font=f13, fill=DARK)
            button(d, gx + 16, gy + 296, 190, "Start-up order...")
            button(d, gx + gw - 16 - 140, gy + 296, 140, "Restart now")
        else:
            well(d, gx + 16, gy + 190, gw - 32, 0.42)
            t(d, gx + 16, gy + 226, "Copying: 2.1 GB of 5.2 GB at 38 MB/s, about 1 min 20 s left.")
            t(d, gx + 16, gy + 252, "The desktop can be used meanwhile; files saved to SD0 now are",
              font=f13, fill=DARK)
            t(d, gx + 16, gy + 270, "found by the check and the copy is stopped safely.", font=f13, fill=DARK)
            button(d, gx + gw - 16 - 120 - 12 - 140, gy + 296, 140, "Install...", shaded=True)
            button(d, gx + gw - 16 - 120, gy + 296, 120, "Stop")
        button(d, X + W - 24 - 120, Y + 440 - 48, 120, "Close", default=True)
    img.save(OUT + "/3-progress-and-after.png")


board_group()
confirm()
progress()
