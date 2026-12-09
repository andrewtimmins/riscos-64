"""The Wimp's template format and 5.30's Configure grid, for the scripts
that make native windows: SystemRes.DesktopBoot.Configure.mkres,
Networking.WiFi.mkapp and HWSupport.Bluetooth.Desktop.mkres.

  sys.path.insert(0, <Tools/mk>); from wimpgrid import *

Window writes one window definition as the Wimp's own Templates have it
(Desktop.Demo mkexample's format); Page lays a window out on the grid
measured from 5.30's own Configure plug-ins (the grid, below);
templates() writes the file.
"""
import os, struct, sys

HEADER = 16
INDEX = 24
WF_DIALOGUE = 0x84000052
IF_TEXT, IF_SPRITE, IF_BORDER, IF_HCENTRED, IF_VCENTRED, IF_FILLED = 1, 2, 4, 8, 16, 32
IF_INDIRECTED, IF_RJUSTIFIED = 1 << 8, 1 << 9
def colours(fg, bg): return (fg << 24) | (bg << 28)
def button(n): return n << 12
BT_CLICK, BT_WRITABLE = 3, 15

class Window:
    def __init__(self, visible, extent, flags=WF_DIALOGUE, work_bg=1):
        self.icons = []; self.pool = bytearray(); self.work_bg = work_bg
        self.visible = visible; self.extent = extent; self.flags = flags
    def text(self, s, room=None):
        at = len(self.pool)
        b = s.encode("latin-1") + b"\0"
        if room is not None:
            b = b + bytes(room - len(b))
        self.pool += b
        return at, len(b)
    def icon(self, box, flags, data):
        self.icons.append((box, flags, data))
    def label(self, box, s):
        at, n = self.text(s, room=len(s) + 1)
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_VCENTRED | IF_RJUSTIFIED | colours(7, 1),
                  [(at, True), (0xFFFFFFFF, False), (n, False)])
    def value(self, box, s, room=80):
        at, n = self.text(s, room=max(len(s) + 1, room))
        v, _ = self.text("R2")
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_BORDER | IF_FILLED | IF_VCENTRED |
                  colours(7, 1), [(at, True), (v, True), (n, False)])
    def writable(self, box, s, room, validation="Pptr_write"):
        at, n = self.text(s, room=room)
        v, _ = self.text(validation)
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_BORDER | IF_FILLED | IF_VCENTRED |
                  button(BT_WRITABLE) | colours(7, 0), [(at, True), (v, True), (n, False)])
    def action(self, box, s, validation):
        at, n = self.text(s, room=len(s) + 1)
        v, _ = self.text(validation)
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_BORDER | IF_FILLED | IF_HCENTRED |
                  IF_VCENTRED | button(BT_CLICK) | colours(7, 1),
                  [(at, True), (v, True), (n, False)])
    def option(self, box, s, esg=0, radio=False):
        """An option button (Soptoff,opton, button type 11, ESG 0, so Select
        toggles it) or, with radio, a radio button (Sradiooff,radioon, ESG
        esg, so the Wimp keeps one of the group on), its label in the same
        icon, filled in the window's grey (Networking.WiFi mkapp, option)."""
        at, n = self.text(s, room=len(s) + 1)
        v, _ = self.text("Sradiooff,radioon" if radio else "Soptoff,opton")
        self.icon(box, IF_TEXT | IF_SPRITE | IF_INDIRECTED | IF_VCENTRED | IF_FILLED |
                  button(11) | (esg << 16) | colours(7, 1), [(at, True), (v, True), (n, False)])
    def popup(self, box):
        """A pop-up menu button: the Toolbox's style (R5;Sgright,pgright),
        click."""
        at, n = self.text("", room=1)
        v, _ = self.text("R5;Sgright,pgright")
        self.icon(box, IF_TEXT | IF_SPRITE | IF_INDIRECTED | IF_HCENTRED | IF_VCENTRED |
                  button(BT_CLICK) | colours(7, 1), [(at, True), (v, True), (n, False)])
    def adjuster(self, box, up):
        """An adjuster arrow (R5;Sup,pup or Sdown,pdown), auto-repeat.
        Placed as 5.30's Toolbox places a NumberRange's (Toolbox.Window
        gadgets c.numrange, calculate_bboxes): side by side to the right of
        the field, each 32 wide and the field's full height, the down one
        8 after the field and the up one beside it."""
        at, n = self.text("", room=1)
        v, _ = self.text("R5;Sup,pup" if up else "R5;Sdown,pdown")
        self.icon(box, IF_TEXT | IF_SPRITE | IF_INDIRECTED | IF_HCENTRED | IF_VCENTRED |
                  button(2) | colours(7, 1), [(at, True), (v, True), (n, False)])
    def frame(self, box):
        """A sunken frame (R2), white, behind a list pane."""
        at, n = self.text("", room=1)
        v, _ = self.text("R2")
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_BORDER | IF_FILLED | colours(7, 0),
                  [(at, True), (v, True), (n, False)])
    def group(self, box):
        """A labelled box's channel (R4, never clicked), as Toolbox.Window
        gadgets c.labelbox makes one: from 16 below the box's top.  It must
        be numbered below everything in it, as the Wimp gives a click to
        the highest numbered icon under the pointer."""
        at, n = self.text("", room=1)
        v, _ = self.text("R4")
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_BORDER | colours(7, 1),
                  [(at, True), (v, True), (n, False)])
    def title(self, box, s):
        """A labelled box's label, over its channel: 36 high at the box's
        top, its text 26 in (c.labelbox), filled in the window's grey so
        that the channel stops either side of it.  Made after the
        channels, so drawn over them."""
        at, n = self.text(s, room=len(s) + 1)
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_VCENTRED | IF_FILLED | colours(7, 1),
                  [(at, True), (0xFFFFFFFF, False), (n, False)])
    def line(self, box, s, room=100):
        at, n = self.text(s, room=max(len(s) + 1, room))
        self.icon(box, IF_TEXT | IF_INDIRECTED | IF_VCENTRED | colours(7, 1),
                  [(at, True), (0xFFFFFFFF, False), (n, False)])
    def build(self, title, room=40, title_flags=None, work=0):
        title_at, title_len = self.text(title, room=max(len(title) + 1, room))
        base = 88 + 32 * len(self.icons)
        out = bytearray()
        out += struct.pack("<4i", *self.visible)
        out += struct.pack("<2i", 0, 0)
        out += struct.pack("<i", -1)
        out += struct.pack("<I", self.flags)
        out += bytes([7, 2, 7, self.work_bg])
        out += bytes([3, 1, 12, 0])
        out += struct.pack("<4i", *self.extent)
        out += struct.pack("<I", title_flags if title_flags is not None else
                           IF_TEXT | IF_INDIRECTED | IF_HCENTRED | IF_VCENTRED | IF_FILLED)
        out += struct.pack("<I", work)               # the work area's flags: its button type
        out += struct.pack("<I", 1)
        out += struct.pack("<2h", 0, 0)
        out += struct.pack("<3I", title_at + base, 0xFFFFFFFF, title_len)
        out += struct.pack("<I", len(self.icons))
        for (box, flags, data) in self.icons:
            out += struct.pack("<4i", *box)
            out += struct.pack("<I", flags)
            out += struct.pack("<3I", *[d + base if r else d for (d, r) in data])
        out += self.pool
        return bytes(out)

def templates(path, entries):
    data_at = HEADER + INDEX * (len(entries) + 1)
    index = bytearray(); data = bytearray()
    for (name, body) in entries:
        index += struct.pack("<3I", data_at + len(data), len(body), 1)
        # the name ends at a Return, as 5.30's own files' do, unless it
        # fills the twelve
        index += (name + b"\r" + bytes(12))[:12]
        data += body
    index += struct.pack("<3I", 0, 0, 0) + bytes(12)
    # the header's first word is where the font table is, -1 for none
    # (0 was written here until 08/12/2026: this Wimp took it, but !WinEd
    # would not load the file)
    open(path, "wb").write(struct.pack("<4I", 0xFFFFFFFF, 0, 0, 0) + index + data)

# ------------------------------------------------------------------ the grid
# 5.30's own Configure plug-ins' layout, measured from their Res files
# (HardDisc4 RO500Hook.Res.Configure: !WindSetup, !MousSetup, !ScrnSetup,
# !FilrSetup, !KbdSetup, !LockSetup), which every page here keeps to:
#   the window 896 wide (Windows'), all 20 in from its sides;
#   groups in labelled boxes, the first 16 below the window's top, 12
#   between them and 12 above the button row;
#   a group's first row 40 below its top when it is a 52 high field, 48
#   when it is a 44 high option row; 8 between two field rows, 12
#   otherwise; 24 below the last;
#   fields 52 high, option and radio buttons 44; a label right-justified,
#   as high as its field and ending 8 before it; units 8 after it; a
#   pop-up 44 square, 8 after its field; fields end 20 inside the group;
#   option rows with no label 32 in from the group's side, on columns
#   200 apart (Windows: 52, 452);
#   Default 168 x 52 at the left, Cancel 168 x 52 16 to the left of Set,
#   Set (the default, R6) 184 x 68 at the right, 20 above the bottom.
WIDTH, SIDE, FX = 896, 20, 272
OPT_X, OPT_STEP = SIDE + 32, 200

# Homerton.Medium's widths in thousandths of an em, " " to "~"
# (FontManager Resources Homerton.Medium.IntMetric0), for the labels'
# room; the desktop font is 12 point, 30 OS units to the em.
_WIDTHS = [278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278,
           556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
           1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
           667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
           333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556,
           556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584]
def text_width(s):
    return sum(_WIDTHS[ord(c) - 32] if 32 <= ord(c) < 127 else 556 for c in s) * 30 // 1000

class Page(Window):
    """A window laid out on the grid.  Its rows are worked out top down
    first (row, begin, end, buttons); the icons are then made in their
    numbered order, from those."""
    def __init__(self, width=WIDTH, fx=FX, top=-16, flags=WF_DIALOGUE):
        Window.__init__(self, (0, 0, width, 0), (0, 0, width, 0), flags)
        self.width = width; self.fx = fx; self.fr = width - 2 * SIDE
        self.y = top; self.state = "top"; self.lasth = 0; self.groups = []
    def begin(self, title):
        self.gtop = self.y; self.gtitle = title; self.state = "group"
    def row(self, h=52):
        """The next row's top."""
        if self.state == "group":
            top = self.gtop - (48 if h == 44 else 40)
        elif self.state == "top":
            top = self.y
        else:
            top = self.y - (8 if h != 44 and self.lasth != 44 else 12)
        self.state = "row"; self.lasth = h; self.y = top - h
        return top
    def gap(self, n=12):
        """Space after rows outside a group, before the next group."""
        self.y -= n; self.state = "between"
    def end(self):
        """The group's channel."""
        bottom = self.y - 24
        box = (SIDE, bottom, self.width - SIDE, self.gtop - 16)
        self.groups.append((box, self.gtitle, self.gtop))
        self.y = bottom - 12; self.state = "between"
        return box
    def area(self, h):
        """A sunken area outside the groups, the window's width."""
        top = self.y
        self.y = top - h - 12; self.state = "between"
        return (SIDE, top - h, self.width - SIDE, top)
    def buttons(self, gap=None):
        """The button row's top (Set's), and so the window's height."""
        top = self.y if gap is None else self.y - gap
        self.height = 20 + 68 - top
        return top
    # The boxes on a row whose top is t.
    def lab(self, t, s, x0=SIDE + 12):
        self.label((x0, t - 52, self.fx - 8, t), s)
    def field(self, t, x0=None, x1=None):
        return (self.fx if x0 is None else x0, t - 52, self.fr if x1 is None else x1, t)
    def menufield(self, t):
        return (self.fx, t - 52, self.fr - 52, t)
    def menubutton(self, t):
        return (self.fr - 44, t - 48, self.fr, t - 4)
    def opt(self, t, x0, x1=None, h=52):
        """An option or radio button, 44 high, on a row h high."""
        i = (h - 44) // 2
        return (x0, t - h + i, self.fr if x1 is None else x1, t - i)
    def number(self, t, x, width, units, room=4, valid="Pptr_write;A0-9", s=""):
        """A number field, its arrows as Toolbox.Window c.numrange places
        them (down 8 after it, up beside, 32 wide, its full height) and its
        units 8 after them."""
        self.writable((x, t - 52, x + width, t), s, room, valid)
        self.adjuster((x + width + 40, t - 52, x + width + 72, t), True)
        self.adjuster((x + width + 8, t - 52, x + width + 40, t), False)
        if units is not None:
            self.line((x + width + 80, t - 52, x + width + 88 + text_width(units) + 12, t), units)
    def cancel(self, t, s="Cancel"):
        x1 = self.width - SIDE - 184 - 16
        self.action((x1 - 168, t - 60, x1, t - 8), s, "R5,3")
    def setbutton(self, t, s="Set"):
        self.action((self.width - SIDE - 184, t - 68, self.width - SIDE, t), s, "R6,3")
    def default(self, t, s="Default"):
        self.action((SIDE, t - 60, SIDE + 168, t - 8), s, "R5,3")
    def titles(self):
        for (box, s, gtop) in self.groups:
            self.title((box[0] + 20, gtop - 36, box[0] + 20 + text_width(s) + 16, gtop), s)
    def place(self, x0, y1):
        self.visible = (x0, y1 - self.height, x0 + self.width, y1)
        self.extent = (0, -self.height, self.width, 0)

