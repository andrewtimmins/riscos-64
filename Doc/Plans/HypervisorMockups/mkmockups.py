#!/usr/bin/env python3
"""Mock-ups for Doc/Plans/Hypervisor.md, in the Paper style of the real desktop
(Doc/Testing/FreshMachine, Doc/Plans/PinboardPage): light window furniture, white
cards, the blue default button, the segmented controls and section lists of the
Configure pages, and the first-run wizard's card.  Drawn at 2x and reduced.

  python3 mkmockups.py OUTDIR
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
os.makedirs(OUT, exist_ok=True)
K = 2
R = "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"
B = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
_f = {}


def font(sz, bold=False):
    k = (sz, bold)
    if k not in _f:
        _f[k] = ImageFont.truetype(B if bold else R, int(sz * K))
    return _f[k]


BLUE, BLUE_L = (42, 111, 219), (220, 232, 250)
BG, CARD, LINE = (242, 242, 245), (255, 255, 255), (216, 216, 222)
INK, MUTE, SHADE = (38, 40, 52), (110, 116, 134), (170, 170, 178)
GREEN, AMBER, RED = (46, 160, 90), (222, 150, 20), (210, 60, 60)


class Canvas:
    def __init__(self, w, h, bg="desk"):
        self.w, self.h = w, h
        self.im = Image.new("RGB", (w * K, h * K), BG)
        self.d = ImageDraw.Draw(self.im)
        if bg == "desk":
            self.desk()

    def desk(self):
        top, bot = (232, 238, 244), (110, 170, 190)
        for y in range(self.h):
            t = (y / self.h) ** 1.6
            c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3))
            self.d.rectangle([0, y * K, self.w * K, (y + 1) * K], fill=c)

    def rr(self, x, y, w, h, r=8, fill=CARD, line=None, lw=1):
        self.d.rounded_rectangle([x * K, y * K, (x + w) * K, (y + h) * K], r * K, fill=fill,
                                 outline=line, width=lw * K if line else 0)

    def shadow(self, x, y, w, h, r=12, blur=14, off=6, a=70):
        sh = Image.new("RGBA", (self.w * K, self.h * K), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle([x * K, (y + off) * K, (x + w) * K, (y + h + off) * K],
                                             r * K, fill=(0, 0, 0, a))
        sh = sh.filter(ImageFilter.GaussianBlur(blur * K / 2))
        self.im.paste(sh, (0, 0), sh)
        self.d = ImageDraw.Draw(self.im)

    def t(self, x, y, s, sz=13, c=INK, bold=False, anchor="la"):
        self.d.text((x * K, y * K), s, font=font(sz, bold), fill=c, anchor=anchor)

    def tw(self, s, sz=13, bold=False):
        return font(sz, bold).getlength(s) / K

    def line(self, x1, y1, x2, y2, c=LINE, w=1):
        self.d.line([x1 * K, y1 * K, x2 * K, y2 * K], fill=c, width=w * K)

    def circ(self, cx, cy, r, fill, line=None):
        self.d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=fill, outline=line)

    # ---- widgets
    def button(self, x, y, w, s, kind="plain", h=30, enabled=True):
        if kind == "default":
            self.rr(x, y, w, h, 7, BLUE)
            self.t(x + w / 2, y + h / 2, s, 13, (255, 255, 255), True, "mm")
        else:
            self.rr(x, y, w, h, 7, CARD, LINE)
            self.t(x + w / 2, y + h / 2, s, 13, INK if enabled else SHADE, False, "mm")

    def field(self, x, y, w, s, h=30, c=INK, menu=False):
        self.rr(x, y, w, h, 6, CARD, LINE)
        self.t(x + 10, y + h / 2, s, 13, c, False, "lm")
        if menu:
            self.t(x + w - 18, y + h / 2, "v", 11, MUTE, False, "mm")

    def check(self, x, y, s, on=True):
        self.rr(x, y, 18, 18, 4, BLUE if on else CARD, None if on else LINE)
        if on:
            self.d.line([(x + 4) * K, (y + 9) * K, (x + 8) * K, (y + 13) * K, (x + 14) * K, (y + 5) * K],
                        fill=(255, 255, 255), width=2 * K)
        self.t(x + 28, y + 9, s, 13, INK, False, "lm")

    def radio(self, x, y, s, on=True):
        self.circ(x + 9, y + 9, 9, CARD, LINE)
        if on:
            self.circ(x + 9, y + 9, 9, BLUE)
            self.circ(x + 9, y + 9, 4, (255, 255, 255))
        self.t(x + 28, y + 9, s, 13, INK, False, "lm")

    def seg(self, x, y, items, sel, w=None):
        iw = w or max(self.tw(i) for i in items) + 30
        tot = iw * len(items)
        self.rr(x, y, tot, 30, 7, (233, 233, 238))
        for i, it in enumerate(items):
            if i == sel:
                self.rr(x + i * iw + 2, y + 2, iw - 4, 26, 6, CARD, LINE)
            self.t(x + i * iw + iw / 2, y + 15, it, 13, INK, i == sel, "mm")
        return tot

    def card(self, x, y, w, h):
        self.rr(x, y, w, h, 10, CARD, (226, 226, 232))

    def slider(self, x, y, w, frac, label):
        self.rr(x, y + 6, w, 6, 3, (214, 216, 224))
        self.rr(x, y + 6, w * frac, 6, 3, BLUE)
        self.circ(x + w * frac, y + 9, 9, CARD, (160, 168, 190))
        self.t(x + w + 16, y + 9, label, 13, INK, False, "lm")

    def window(self, x, y, w, h, title, focus=True, tabs=None, sel=0):
        self.shadow(x, y, w, h)
        self.rr(x, y, w, h, 10, BG, (200, 200, 208))
        self.d.rounded_rectangle([x * K, y * K, (x + w) * K, (y + 36) * K], 10 * K, fill=(236, 236, 241))
        self.d.rectangle([x * K, (y + 20) * K, (x + w) * K, (y + 36) * K], fill=(236, 236, 241))
        self.line(x, y + 36, x + w, y + 36, (210, 210, 218))
        self.t(x + 18, y + 18, "x", 13, MUTE, False, "mm")
        self.t(x + 40, y + 18, "[]", 11, MUTE, False, "mm")
        self.t(x + w / 2, y + 18, title, 13, INK if focus else SHADE, True, "mm")
        self.t(x + w - 44, y + 18, "-", 14, MUTE, False, "mm")
        self.t(x + w - 20, y + 18, "o", 11, MUTE, False, "mm")
        return (x, y + 37, w, h - 37)

    def icon(self, x, y, kind, s=28):
        """Stand-in icons (the real ones come with the app)."""
        if kind == "vm":
            self.rr(x, y + 2, s, s - 8, 4, (60, 80, 120))
            self.rr(x + 3, y + 5, s - 6, s - 14, 2, (130, 190, 230))
            self.rr(x + s / 2 - 5, y + s - 5, 10, 3, 1, (90, 90, 100))
        elif kind == "tux":
            self.circ(x + s / 2, y + s / 2, s / 2, (40, 40, 48))
            self.circ(x + s / 2, y + s * 0.62, s * 0.3, (250, 250, 250))
            self.circ(x + s / 2, y + s * 0.8, s * 0.12, (240, 190, 40))
        elif kind == "ro":
            self.rr(x, y, s, s, 6, (200, 50, 50))
            self.t(x + s / 2, y + s / 2, "5", 16, (255, 255, 255), True, "mm")
        elif kind == "old":
            self.rr(x, y + 4, s, s - 10, 3, (214, 206, 180))
            self.rr(x + 4, y + 8, s - 8, 8, 1, (60, 60, 60))
        elif kind == "ro64":
            self.rr(x, y, s, s, 6, (40, 100, 200))
            self.t(x + s / 2, y + s / 2, "64", 12, (255, 255, 255), True, "mm")

    def bar(self, items, popup=None, active=None):
        """The Paper icon bar along the bottom."""
        bw, bh = self.w - 24, 62
        x, y = 12, self.h - bh - 8
        self.shadow(x, y, bw, bh, 14, 10, 3, 50)
        self.rr(x, y, bw, bh, 14, (226, 236, 242), (205, 218, 226))
        cx = x + 20
        for lab, kind in items:
            if kind == "tray":
                self.t(x + bw - 130, y + bh / 2, "  wifi   vol    14:32", 12, MUTE, False, "lm")
                continue
            self.icon(cx, y + 8, kind, 30)
            self.t(cx + 15, y + 50, lab, 10, INK, False, "mm")
            cx += 76
        return x, y

    def save(self, name):
        im = self.im.resize((self.w, self.h), Image.LANCZOS)
        im.save(os.path.join(OUT, name))


def vm_row(c, x, y, w, icon, name, sub, state, cpu, mem, sel=False):
    if sel:
        c.rr(x + 6, y, w - 12, 50, 7, BLUE_L)
    c.icon(x + 16, y + 11, icon, 28)
    c.t(x + 58, y + 9, name, 13, INK, True)
    c.t(x + 58, y + 28, sub, 11, MUTE)
    col = {"Running": GREEN, "Paused": AMBER, "Stopped": SHADE, "Saved": AMBER}[state]
    c.circ(x + 336, y + 25, 5, col)
    c.t(x + 348, y + 25, state, 13, INK, False, "lm")
    c.t(x + 450, y + 25, cpu, 13, INK, False, "lm")
    c.t(x + 520, y + 25, mem, 13, INK, False, "lm")


# ------------------------------------------------------------------ 1 manager
def manager():
    c = Canvas(1120, 760)
    x, y, w, h = 60, 40, 920, 560
    c.window(x, y, w, h, "Virtual machines")
    # toolbar, attached below the title bar as the Disc manager's is
    ty = y + 46
    bx = x + 14
    for s, kw, k in (("New VM...", 96, "default"), ("Start", 70, "plain"), ("Pause", 70, "plain"),
                     ("Stop", 62, "plain"), ("Snapshots...", 110, "plain"), ("Settings...", 100, "plain"),
                     ("Delete", 72, "plain")):
        c.button(bx, ty, kw, s, k, enabled=(s not in ("Pause",)))
        bx += kw + 8
    c.line(x, ty + 42, x + w, ty + 42)
    ly = ty + 56
    c.card(x + 14, ly, w - 28, 318)
    hy = ly + 8
    for s, dx in (("Name", 58), ("State", 336), ("CPUs", 450), ("Memory", 520), ("Disc", 610), ("Display", 740)):
        c.t(x + 14 + dx, hy + 6, s, 11, MUTE, True)
    c.line(x + 28, hy + 26, x + w - 28, hy + 26)
    rows = [("tux", "Debian 13", "Linux arm64, started 14:02", "Running", "2", "2 GB", True),
            ("ro64", "RiscOS-64 test", "RiscOS-64, a copy of this machine", "Running", "4", "1 GB", False),
            ("ro", "RISC OS 5 (32-bit)", "RISC OS 5.30, ROM from the Old machines folder", "Stopped", "1", "512 MB", False),
            ("old", "A5000, ROM 3.10", "Archimedes (26-bit), through the translator", "Saved", "1", "4 MB", False),
            ("tux", "Alpine (Docker host)", "Linux arm64", "Stopped", "2", "1 GB", False)]
    ry = hy + 34
    discs = ["debian13.qcow2", "ro64test.img", "RISC_OS_5.img", "A5000.adf", "alpine.qcow2"]
    disp = ["Window", "Window", "Window", "Window", "None (console)"]
    for (ic, n, sub, st, cp, mem, sel), dsc, dp in zip(rows, discs, disp):
        vm_row(c, x + 14, ry, w - 28, ic, n, sub, st, cp, mem, sel)
        c.t(x + 14 + 610, ry + 25, dsc, 12, MUTE, False, "lm")
        c.t(x + 14 + 740, ry + 25, dp, 12, MUTE, False, "lm")
        ry += 54
    # details strip for the selected machine
    dy = ly + 330
    c.card(x + 14, dy, w - 28, 96)
    c.icon(x + 32, dy + 14, "tux", 40)
    c.t(x + 88, dy + 12, "Debian 13", 15, INK, True)
    c.t(x + 88, dy + 36, "Running for 38 minutes.  2 CPUs, 2 GB (412 MB in use).  Network: NAT, 10.0.2.15.", 12, MUTE)
    c.t(x + 88, dy + 56, "Disc: debian13.qcow2 (8 GB, 3.1 GB used).  Shared folder: $.Home.Public as /mnt/riscos.", 12, MUTE)
    c.t(x + 88, dy + 74, "Last snapshot: before apt upgrade, 09/12/2026 21:40.", 12, MUTE)
    c.button(x + w - 196, dy + 32, 80, "Show", "default")
    c.button(x + w - 106, dy + 32, 80, "Console")
    # the icon bar with its menu
    c.bar([("HardDisc", "old"), ("Apps", "vm"), ("Virtual machines", "vm"), ("", "tray")])
    mx, my = 360, 520
    c.shadow(mx, my - 150, 230, 150, 10, 10, 4, 60)
    c.rr(mx, my - 150, 230, 150, 10, CARD, (200, 200, 208))
    c.t(mx + 14, my - 140, "Virtual machines", 12, MUTE, True)
    for i, s in enumerate(("Debian 13   (running)", "RiscOS-64 test   (running)", "RISC OS 5 (32-bit)", "A5000, ROM 3.10")):
        c.t(mx + 14, my - 112 + i * 20, s, 12, INK)
    c.line(mx + 8, my - 30, mx + 222, my - 30)
    c.t(mx + 14, my - 18, "New VM...    Info    Quit", 12, INK)
    c.save("vms-manager.png")


# ------------------------------------------------------------------ 2 wizard
def wizard():
    c = Canvas(1024, 720)
    x, y, w, h = 80, 36, 864, 600
    c.shadow(x, y, w, h, 18, 16, 8, 90)
    c.rr(x, y, w, h, 18, CARD)
    for i in range(7):
        c.circ(x + w / 2 - 72 + i * 24, y + 34, 4, BLUE if i < 3 else (205, 205, 210))
    c.t(x + 54, y + 74, "What do you want to run?", 28, INK, True)
    c.t(x + 54, y + 120, "Choose the kind of machine.  You can add discs and change its settings afterwards.", 14, MUTE)
    opts = [("ro64", "RiscOS-64", "A second copy of this operating system, with its own desktop.", True),
            ("tux", "Linux (arm64)", "Debian, Ubuntu, Alpine or any arm64 Linux, from an installer image.", False),
            ("ro", "RISC OS 5 (32-bit)", "The 32-bit RISC OS 5 on its own virtual machine, from a ROM image.", False),
            ("old", "An old Acorn machine", "Archimedes or RiscPC (26-bit), from a ROM image, through the translator.", False)]
    oy = y + 160
    for ic, t1, t2, sel in opts:
        c.rr(x + 54, oy, w - 108, 66, 10, BLUE_L if sel else (250, 250, 252), BLUE if sel else LINE, 2 if sel else 1)
        c.icon(x + 76, oy + 18, ic, 30)
        c.t(x + 124, oy + 14, t1, 16, INK, True)
        c.t(x + 124, oy + 38, t2, 13, MUTE)
        c.radio(x + w - 90, oy + 24, "", sel)
        oy += 76
    c.t(x + 54, oy + 8, "Drop an installer image (iso, img, adf, rom) on this window to choose it.", 13, MUTE)
    c.button(x + 54, y + h - 70, 100, "Back")
    c.button(x + w - 54 - 100 - 120, y + h - 70, 100, "Skip")
    c.button(x + w - 54 - 100, y + h - 70, 100, "Continue", "default")
    c.t(x + w / 2, y + h + 38, "Step 3 of 7: kind, name, memory and CPUs, disc, network, shared folder, summary.", 12, (255, 255, 255), False, "mm")
    c.save("vms-new-vm-wizard.png")


# ------------------------------------------------------------------ 3 settings
def settings():
    c = Canvas(980, 700)
    x, y, w, h = 70, 30, 840, 620
    c.window(x, y, w, h, "Debian 13: settings")
    c.seg(x + 16, y + 50, ["General", "Hardware", "Discs", "Network", "Folders", "Display"], 1)
    cy = y + 96
    c.t(x + 18, cy, "Processor and memory", 12, MUTE, True)
    c.card(x + 14, cy + 20, w - 28, 118)
    c.t(x + 34, cy + 44, "CPUs", 13, INK, False, "lm")
    c.slider(x + 170, cy + 36, 300, 0.25, "2 of 4")
    c.t(x + 34, cy + 84, "Memory", 13, INK, False, "lm")
    c.slider(x + 170, cy + 76, 300, 0.45, "2 GB")
    c.t(x + 34, cy + 116, "At most 2.8 GB can be given to virtual machines in all (Configure: Resources).", 11, MUTE, False, "lm")
    cy += 156
    c.t(x + 18, cy, "Discs", 12, MUTE, True)
    c.card(x + 14, cy + 20, w - 28, 138)
    for i, (n, s, k) in enumerate((("debian13.qcow2", "8 GB, 3.1 GB used (a copy-on-write image)", "Disc"),
                                   ("debian-13-arm64-netinst.iso", "Installer, 676 MB, read only", "CD"))):
        yy = cy + 30 + i * 36
        c.icon(x + 30, yy + 2, "old", 24)
        c.t(x + 66, yy + 3, n, 13, INK, True)
        c.t(x + 66, yy + 20, s, 11, MUTE)
        c.t(x + w - 130, yy + 14, k, 12, MUTE, False, "lm")
    c.button(x + 30, cy + 108, 80, "Add...")
    c.button(x + 118, cy + 108, 90, "Remove", enabled=False)
    c.t(x + 232, cy + 123, "Drag a disc image on to this window to add it.", 12, MUTE, False, "lm")
    cy += 176
    c.t(x + 18, cy, "Boot", 12, MUTE, True)
    c.card(x + 14, cy + 20, w - 28, 108)
    c.t(x + 34, cy + 44, "Start from", 13, INK, False, "lm")
    c.field(x + 170, cy + 30, 300, "The first disc", menu=True)
    c.check(x + 34, cy + 66, "Start this machine when the desktop starts", False)
    c.check(x + 34, cy + 94, "Stop it by a clean shut-down when the desktop shuts down", True)
    c.line(x, y + h - 56, x + w, y + h - 56, (210, 210, 218))
    c.button(x + 14, y + h - 44, 80, "Default")
    c.t(x + 108, y + h - 29, "Changes are used when you click Set.  The machine must be stopped for some.", 12, MUTE, False, "lm")
    c.button(x + w - 200, y + h - 44, 80, "Cancel")
    c.button(x + w - 104, y + h - 44, 90, "Set", "default")
    c.save("vms-settings.png")


# ------------------------------------------------------------------ 4 running VM
def running():
    c = Canvas(1100, 760)
    x, y, w, h = 90, 30, 920, 640
    c.window(x, y, w, h, "Debian 13   (captured)")
    ty = y + 44
    c.seg(x + 14, ty, ["Display", "Console"], 0)
    bx = x + 220
    for s, kw in (("Pause", 70), ("Snapshot", 90), ("Send keys", 94), ("Reset", 66), ("Stop", 62)):
        c.button(bx, ty, kw, s)
        bx += kw + 8
    c.t(x + w - 16, ty + 15, "Release: Ctrl+Alt (right)", 12, MUTE, False, "rm")
    # the guest's screen: a Linux desktop
    gx, gy, gw, gh = x + 14, ty + 42, w - 28, h - 37 - 42 - 44 - 36
    c.d.rectangle([gx * K, gy * K, (gx + gw) * K, (gy + gh) * K], fill=(52, 62, 90))
    for i in range(gh):
        t = i / gh
        c.d.rectangle([gx * K, (gy + i) * K, (gx + gw) * K, (gy + i + 1) * K],
                      fill=(int(60 + 60 * t), int(40 + 20 * t), int(110 + 30 * t)))
    c.d.rectangle([gx * K, gy * K, (gx + gw) * K, (gy + 24) * K], fill=(30, 30, 36))
    c.t(gx + 12, gy + 12, "Activities", 12, (230, 230, 235), False, "lm")
    c.t(gx + gw / 2, gy + 12, "Wed 14:36", 12, (230, 230, 235), False, "mm")
    # a terminal in the guest
    tx, ty2 = gx + 70, gy + 60
    c.rr(tx, ty2, 520, 300, 8, (28, 28, 34), (90, 90, 100))
    c.d.rounded_rectangle([tx * K, ty2 * K, (tx + 520) * K, (ty2 + 28) * K], 8 * K, fill=(60, 60, 68))
    c.t(tx + 260, ty2 + 14, "andy@debian: ~", 12, (230, 230, 235), False, "mm")
    for i, ln in enumerate(("andy@debian:~$ uname -srm", "Linux 6.12.48-arm64 aarch64", "andy@debian:~$ docker run hello-world",
                            "Hello from Docker!", "This message shows that your installation works.",
                            "andy@debian:~$ ls /mnt/riscos", "Public  Scratch  Home", "andy@debian:~$ _")):
        c.t(tx + 14, ty2 + 44 + i * 22, ln, 12, (200, 230, 200), False, "lm")
    # the drop hint
    c.rr(gx + gw - 330, gy + gh - 90, 310, 70, 10, (255, 255, 255), BLUE, 2)
    c.t(gx + gw - 175, gy + gh - 66, "Drop a disc image here", 14, BLUE, True, "mm")
    c.t(gx + gw - 175, gy + gh - 44, "to attach it as a CD or a disc", 12, MUTE, False, "mm")
    # status line
    sy = y + h - 36
    c.line(x, sy, x + w, sy, (210, 210, 218))
    c.circ(x + 24, sy + 18, 5, GREEN)
    c.t(x + 38, sy + 18, "Running 38 min    2 CPUs 14%    412 MB of 2 GB    NAT 10.0.2.15    1280 x 800    Shared: /mnt/riscos",
        12, MUTE, False, "lm")
    c.bar([("HardDisc", "old"), ("Apps", "vm"), ("Debian 13", "tux"), ("Virtual machines", "vm"), ("", "tray")])
    c.save("vms-running-vm.png")


# ------------------------------------------------------------------ 5 configure
def configure():
    c = Canvas(980, 700)
    x, y, w, h = 70, 30, 840, 620
    c.window(x, y, w, h, "Configure: Virtual machines")
    sx, sw = x + 14, 190
    sy = y + 52
    c.card(sx, sy, sw, 280)
    for i, s in enumerate(("General", "Resources", "Networking", "Old machines", "Linux VM", "Status")):
        yy = sy + 10 + i * 40
        if i == 0:
            c.rr(sx + 8, yy, sw - 16, 34, 7, BLUE_L)
        c.t(sx + 22, yy + 17, s, 13, INK, i == 0, "lm")
    px = sx + sw + 14
    pw = w - 28 - sw - 14
    c.t(px + 4, sy + 4, "General", 18, INK, True)
    c.t(px + 4, sy + 34, "Administrators only.  Everything here can be changed back.", 12, MUTE)
    c.card(px, sy + 58, pw, 130)
    c.check(px + 18, sy + 74, "Allow virtual machines on this computer", True)
    c.t(px + 46, sy + 100, "When this is off, no virtual machine can be started and !VMs is not on the icon bar.", 11, MUTE, False, "lm")
    c.t(px + 18, sy + 138, "Who may run them", 13, INK, False, "lm")
    c.seg(px + 180, sy + 124, ["Administrators", "These users", "Everyone"], 1)
    c.t(px + 18, sy + 172, "Users: andy, sarah, test", 12, MUTE, False, "lm")
    c.button(px + pw - 110, sy + 158, 92, "Choose...")
    c.card(px, sy + 200, pw, 92)
    c.t(px + 18, sy + 226, "Default VM folder", 13, INK, False, "lm")
    c.field(px + 180, sy + 212, pw - 200, "ADFS::HardDisc.$.VirtualMachines", menu=False)
    c.t(px + 18, sy + 262, "Each machine's discs and snapshots live in a folder here, so it is one thing to back up.", 11, MUTE, False, "lm")
    # a peek at Resources below, as the Network page shows its second section
    c.t(px + 4, sy + 312, "Resources", 12, MUTE, True)
    c.card(px, sy + 332, pw, 120)
    c.t(px + 18, sy + 360, "All virtual machines together may use", 13, INK, False, "lm")
    c.slider(px + 18, sy + 380, 300, 0.5, "2 GB of 3.7 GB")
    c.t(px + 18, sy + 420, "and at most", 13, INK, False, "lm")
    c.slider(px + 120, sy + 411, 220, 0.75, "3 of 4 CPUs")
    c.line(x, y + h - 56, x + w, y + h - 56, (210, 210, 218))
    c.button(x + 14, y + h - 44, 80, "Default")
    c.t(x + 108, y + h - 29, "Changes are used when you click Set.", 12, MUTE, False, "lm")
    c.button(x + w - 200, y + h - 44, 80, "Cancel")
    c.button(x + w - 104, y + h - 44, 90, "Set", "default")
    c.save("vms-configure.png")


# ------------------------------------------------------------------ 6 Linux VM
def linuxvm():
    c = Canvas(1180, 760)
    # native Filer window
    fx, fy, fw, fh = 40, 40, 380, 260
    c.window(fx, fy, fw, fh, "Public")
    for i, n in enumerate(("Report", "Photos", "Budget", "Notes")):
        c.icon(fx + 30 + i * 84, fy + 70, "old", 36)
        c.t(fx + 48 + i * 84, fy + 124, n, 11, INK, False, "mm")
    c.t(fx + 16, fy + fh - 26, "4 objects, ADFS::HardDisc.$.Public", 11, MUTE)
    # the Linux app (a CSD GTK app drawn by the guest, forwarded as a window)
    gx, gy, gw, gh = 300, 120, 480, 330
    c.shadow(gx, gy, gw, gh)
    c.rr(gx, gy, gw, gh, 10, (250, 250, 250), (190, 190, 196))
    c.d.rounded_rectangle([gx * K, gy * K, (gx + gw) * K, (gy + 44) * K], 10 * K, fill=(238, 236, 232))
    c.d.rectangle([gx * K, (gy + 30) * K, (gx + gw) * K, (gy + 44) * K], fill=(238, 236, 232))
    c.t(gx + 16, gy + 22, "Files", 13, INK, True, "lm")
    c.t(gx + gw / 2, gy + 22, "Docker Desktop", 13, INK, True, "mm")
    c.t(gx + gw - 20, gy + 22, "x", 13, MUTE, False, "mm")
    for i, (n, st) in enumerate((("hello-world", "Exited"), ("postgres:16", "Running"), ("nginx", "Running"))):
        yy = gy + 60 + i * 52
        c.rr(gx + 16, yy, gw - 32, 44, 8, CARD, LINE)
        c.circ(gx + 36, yy + 22, 5, GREEN if st == "Running" else SHADE)
        c.t(gx + 52, yy + 22, n, 13, INK, True, "lm")
        c.t(gx + gw - 50, yy + 22, st, 12, MUTE, False, "rm")
    c.t(gx + 16, gy + gh - 28, "Running in the Linux VM: shares files with RISC OS (/mnt/riscos)", 11, MUTE, False, "lm")
    # the badge the desktop puts on a guest window
    c.rr(gx + gw - 150, gy - 14, 130, 22, 11, BLUE)
    c.t(gx + gw - 85, gy - 3, "In the Linux VM", 11, (255, 255, 255), True, "mm")
    # a native app window (Edit)
    ex, ey, ew, eh = 780, 60, 340, 200
    c.window(ex, ey, ew, eh, "Notes: Edit")
    for i, ln in enumerate(("Meeting 11/12/2026", "", "Containers need Docker,", "which runs in the Linux VM.")):
        c.t(ex + 16, ey + 56 + i * 22, ln, 13, INK)
    # the App Store listing
    ax, ay, aw, ah = 620, 290, 520, 400
    c.window(ax, ay, aw, ah, "App Store")
    c.card(ax + 14, ay + 50, aw - 28, 120)
    c.icon(ax + 30, ay + 68, "tux", 56)
    c.t(ax + 104, ay + 66, "Docker", 18, INK, True)
    c.t(ax + 104, ay + 92, "Containers.  Needs a Linux kernel feature RISC OS does not have.", 12, MUTE)
    c.rr(ax + 104, ay + 114, 130, 22, 11, BLUE_L)
    c.t(ax + 169, ay + 125, "In the Linux VM", 11, BLUE, True, "mm")
    c.t(ax + 244, ay + 125, "starts the VM when opened", 11, MUTE, False, "lm")
    c.button(ax + aw - 130, ay + 124, 90, "Install", "default")
    for i, (n, t) in enumerate((("Mousepad", "Native"), ("Docker", "In the Linux VM"), ("Firefox", "Native"), ("Flatpak apps", "In the Linux VM"))):
        yy = ay + 190 + i * 42
        c.rr(ax + 14, yy, aw - 28, 36, 8, CARD, LINE)
        c.t(ax + 34, yy + 18, n, 13, INK, True, "lm")
        c.rr(ax + aw - 170, yy + 8, 130, 20, 10, BLUE_L if "VM" in t else (232, 244, 236))
        c.t(ax + aw - 105, yy + 18, t, 11, BLUE if "VM" in t else GREEN, True, "mm")
    c.bar([("HardDisc", "old"), ("Apps", "vm"), ("Linux VM", "tux"), ("", "tray")])
    c.save("vms-linux-vm.png")


for f in (manager, wizard, settings, running, configure, linuxvm):
    f()
print("done")
