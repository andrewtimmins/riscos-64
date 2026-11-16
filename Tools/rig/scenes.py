#!/usr/bin/env python3
"""scenes.py: the compositor check list (Doc.Plans.Compositor, section 6,
phase 2) as scripted scenes, each run on one machine and photographed.

  python3 scenes.py <board|emu> <outdir> [<scene> ...]

Scenes (in this order when none are named):

  setup      RAM::RamDisc0.$.RigW made afresh with !Blocks (the Diversions
             one, the same files on both), Text (300 numbered lines) and
             eight empty Data files
  filer      Filer_OpenDir of RigW at 1200,1200 560x500 (large icons, by
             name), dragged there if it opened elsewhere: the window, which
             shows !Blocks' old-mode icon
  title      the title bar dragged by +200,-300 OS units: mid-drag, after,
             and what the window left behind compared with the shot before
  size       the size icon dragged by +200,-200: mid-drag and after
  rubber     a Select drag on empty work area (the Filer's rubber box):
             mid-drag, and after (the box gone, the icons selected)
  sprite     !Blocks' icon dragged +300,-250 (DragASprite): mid-drag, after
  shrink     the size icon dragged back; the window as at 'filer'
  edit       Text run (Edit): the window, then 12 clicks on the down arrow
             (Edit scrolls with Wimp_BlockCopy)
  direct     a program writing a 64x64 pattern straight into screen memory
             at pixel 760,60 (from the top left): 1 s and 3 s after
  palette    Wimp colour 7 set to red (Wimp_SetPalette), the Filer window,
             the palette put back
  mode       *WimpMode X800 Y600 C16M, the Filer window, the mode put back
  netsurf    NetSurf started (*Filer_Run), its icon bar icon clicked (the
             home page, about:welcome), its window after 20 s
  clock      run by clock.py (both machines photographed at the same moment)

Each scene saves <outdir>/<machine>/<scene>-<what>.png (crops) and
<scene>-full-<what>.png (whole screens), and adds its geometry and
self-checks to <outdir>/<machine>/result.json.
"""
import json
import os
import sys
import time

from PIL import Image, ImageChops, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import rig  # noqa: E402

PARK = (1000, 200)         # the pointer out of every crop (above the icon bar)
DIR = "RAM::RamDisc0.$.RigW"
TEXT = "".join("Line %03d: the quick brown fox jumps over the lazy dog %d\n" % (i, i * i)
               for i in range(1, 301))
APPS = {"board": "FATFS::HardDisc.$.Apps", "emu": "HostFS::HostFS.$.Diversions"}
MODES = {"board": "X1920 Y1080 C16M", "emu": "X1024 Y768 C16M"}   # as each boots
NETSURF = {"board": "FATFS::HardDisc.$.Apps.!NetSurf", "emu": "HostFS::HostFS.$.Apps.!NetSurf"}

BY_HANDLE = """
DIM B% 64
F%=OPENOUT(OUT$)
!B%=HANDLE
SYS "Wimp_GetWindowOutline",,B%
BPUT#F%,"outline "+STR$(B%!4)+" "+STR$(B%!8)+" "+STR$(B%!12)+" "+STR$(B%!16)
!B%=HANDLE
SYS "Wimp_GetWindowState",,B%
BPUT#F%,"visible "+STR$(B%!4)+" "+STR$(B%!8)+" "+STR$(B%!12)+" "+STR$(B%!16)
CLOSE#F%
PROCend
"""

PALETTE_READ = """
DIM P% 80
SYS "Wimp_ReadPalette",,P%
F%=OPENOUT(OUT$)
FOR I%=0 TO 19
BPUT#F%,STR$(P%!(I%*4))
NEXT
CLOSE#F%
PROCend
"""

PALETTE_SET = """
DIM P% 80
FOR I%=0 TO 19
READ P%!(I%*4)
NEXT
SYS "Wimp_SetPalette",,P%
PROCend
DATA VALUES
"""

DIRECT = """
DIM V% 16
V%!0=148
V%!4=-1
SYS "OS_ReadVduVariables",V%,V%
SYS "OS_ReadModeVariable",-1,6 TO ,,L%
SYS "OS_ReadModeVariable",-1,9 TO ,,B%
F%=OPENOUT(OUT$)
BPUT#F%,"base "+STR$~(!V%)+" line "+STR$(L%)+" log2bpp "+STR$(B%)
CLOSE#F%
IF B%=5 THEN PROCdraw
PROCend
DEF PROCdraw
FOR Y%=0 TO 63
A%=!V%+(60+Y%)*L%+760*4
FOR X%=0 TO 63
A%!(X%*4)=X%*4+(Y%*4<<8)+((X%+Y%)*2<<16)
NEXT
NEXT
ENDPROC
"""

# Message_Quit to every task of a name (TaskManager_EnumerateTasks), from a
# task of our own, as the Task Manager's Quit does.
QUIT_TASK = """
DIM B% 256,M% 64
SYS "Wimp_Initialise",310,&4B534154,"RigQuit",0 TO ,T%
F%=OPENOUT(OUT$)
N%=0
REPEAT
SYS "TaskManager_EnumerateTasks",N%,B%,16 TO N%,E%
IF E%>B% THEN PROCone
UNTIL N%<0
CLOSE#F%
SYS "Wimp_CloseDown",T%,&4B534154
PROCend
DEF PROCone
SYS "XOS_GenerateError",B%!4 TO N$
IF N$="NAME" THEN M%!0=20:M%!12=0:M%!16=0:SYS "Wimp_SendMessage",17,M%,!B%:BPUT#F%,"quit "+STR$~(!B%)
ENDPROC
"""

FORCE = """
SYS "Wimp_ForceRedraw",-1,BOX
PROCend
"""


class Run:
    def __init__(self, m, outdir):
        self.m = m
        self.out = os.path.join(outdir, m.name)
        os.makedirs(self.out, exist_ok=True)
        self.jpath = os.path.join(self.out, "result.json")
        self.res = json.load(open(self.jpath)) if os.path.exists(self.jpath) else {}

    def save(self):
        json.dump(self.res, open(self.jpath, "w"), indent=1, sort_keys=True)

    def note(self, scene, **kw):
        self.res.setdefault(scene, {}).update(kw)
        self.save()
        print("%s %s: %s" % (self.m.name, scene, kw), flush=True)

    def shot(self, park=True):
        if park:
            self.m.mouse_to(*PARK)
            time.sleep(0.6)
        return self.m.shot()

    def keep(self, scene, what, img, box=None):
        """Save img (cropped to OS box if given) as scene-what.png."""
        if box is not None:
            img = self.m.crop(img, box)
        img.save(os.path.join(self.out, "%s-%s.png" % (scene, what)))
        return img

    def keep_full(self, scene, what, img):
        img.save(os.path.join(self.out, "%s-full-%s.png" % (scene, what)))

    def geometry(self, handle):
        out = self.m.basic(BY_HANDLE.replace("HANDLE", str(handle)))
        g = {"handle": handle}
        for l in out.split("\n"):
            p = l.split()
            if p:
                g[p[0]] = tuple(int(t) for t in p[1:5])
        return g

    def filer_window(self):
        return self.geometry(self.res["filer"]["handle"])

    @staticmethod
    def size_icon(o, v):
        """The size icon: bottom of the right-hand bar, in the corner the
        horizontal scroll bar makes if there is one."""
        y = (o[1] + v[1]) // 2 if v[1] - o[1] > 8 else v[1] + 20
        return ((v[2] + o[2]) // 2, y)

    @staticmethod
    def down_arrow(o, v):
        """The vertical scroll bar's down arrow: just above the size icon."""
        y = v[1] + 20 if v[1] - o[1] > 8 else v[1] + 60
        return ((v[2] + o[2]) // 2, y)

    def window_at_change(self, before, after, exclude=()):
        """The window that appeared between two shots: the one the Wimp
        names (Wimp_GetPointerInfo) most often at points that changed,
        above the icon bar (a task's new icon there is not its window),
        never the backdrop or a window in exclude."""
        m = self.m.mode()
        top = (0, 0, before.width, before.height - (134 >> m["YEig"]))
        d = ImageChops.difference(before.crop(top), after.crop(top)).convert("L")
        d = d.point(lambda v: 255 if v else 0)
        bb = d.getbbox()
        if bb is None:
            return None
        pts = []
        for j in range(1, 8):
            for i in range(1, 8):
                x = bb[0] + (bb[2] - bb[0]) * i // 8
                y = bb[1] + (bb[3] - bb[1]) * j // 8
                if d.getpixel((x, y)):
                    pts.append((x, y))
        pts = pts[::max(1, len(pts) // 8)][:8]
        votes, wins = {}, {}
        for px, py in pts:
            w = self.m.window(px << m["XEig"], (m["H"] - 1 - py) << m["YEig"])
            o = w.get("outline")
            if (w.get("handle", 0) > 0 and o and (o[2] - o[0]) >> m["XEig"] < m["W"]
                    and w["handle"] not in exclude):
                votes[w["handle"]] = votes.get(w["handle"], 0) + 1
                wins[w["handle"]] = w
        if not votes:
            return None
        return wins[max(votes, key=votes.get)]

    def residue(self, before, after, old, new):
        """Pixels inside the old outline but not the new one that differ
        between a shot from before the window was opened and one after it
        moved (a window that moved must leave what was under it exactly as
        it was)."""
        d = ImageChops.difference(before, after).convert("L").point(lambda v: 255 if v else 0)
        mask = Image.new("L", before.size, 0)
        dr = ImageDraw.Draw(mask)
        ob, nb = self.m.crop_box(old), self.m.crop_box(new)
        dr.rectangle((ob[0], ob[1], ob[2] - 1, ob[3] - 1), fill=255)
        dr.rectangle((nb[0], nb[1], nb[2] - 1, nb[3] - 1), fill=0)
        return ImageChops.multiply(d, mask).histogram()[255]

    # ------------------------------------------------------------ scenes

    def setup(self):
        m = self.m
        m.cmd("Filer_CloseDir %s" % DIR)
        if isinstance(m, rig.Board):
            if m.stat(DIR)[0]:
                m.cmd("Wipe %s ~CFR~V" % DIR)
            if not m.stat(m.RIG)[0]:
                m.cmd("CDir %s" % m.RIG)
            m.cmd("CDir %s" % DIR)
            local = os.path.join(self.out, "Text")
            open(local, "w").write(TEXT)
            m.put(local, DIR + ".Text", "FFF")
            os.remove(local)
        else:
            if "RAM::RamDisc0" not in m.cmd("Cat RAM::RamDisc0.$"):
                m.basic('SYS "OS_ChangeDynamicArea",5,2*1024*1024\nPROCend')
            m.cmd("Wipe %s ~CFR~V" % DIR)
            m.cmd("CDir %s" % DIR)
            open(os.path.join(m.hostfs, "Text,fff"), "w").write(TEXT)
            m.cmd("Copy %s.Text %s.Text ~CF~V" % (m.HOSTFS, DIR))
        m.cmd("Copy %s.!Blocks %s.!Blocks R~CF~V" % (APPS[m.name], DIR))
        # Eight more leaves, so that the window has rows to reflow and empty
        # work area for the drags.
        for i in range(1, 9):
            m.cmd("Create %s.Data%d 0" % (DIR, i))
        self.note("setup", mode=m.mode(fresh=True), dir=m.cmd("Cat %s" % DIR).strip().split("\n")[-1])

    def filer(self):
        m = self.m
        m.cmd("Filer_CloseDir %s" % DIR)
        time.sleep(1)
        bare = self.shot()
        self.keep_full("filer", "bare", bare)
        m.cmd("Filer_OpenDir %s 1200 1200 560 500 -li -sn" % DIR)
        time.sleep(2.5)
        img = self.shot()
        # Found where it opened, not where it was asked to open: the board's
        # Filer does not yet place it at the position given.
        w = self.window_at_change(bare, img)
        asked = (w["outline"], w["visible"])
        # Normalised: the board's Filer does not yet honour *Filer_OpenDir's
        # position and size, so the window is given them with its own size
        # icon and title bar, through the Wimp as a user would (5.30 needs
        # neither drag: it opens there).
        o, v = w["outline"], w["visible"]
        dw, dh = 560 - (v[2] - v[0]), 500 - (v[3] - v[1])
        if dw or dh:
            p0 = self.size_icon(o, v)
            m.drag([p0, (p0[0] + dw, p0[1] - dh)])
            w = self.geometry(w["handle"])
            o, v = w["outline"], w["visible"]
        dx, dy = 1200 - v[0], 1200 - v[3]
        if dx or dy:
            p0 = ((v[0] + v[2]) // 2, (v[3] + o[3]) // 2)
            m.drag([p0, (p0[0] + dx, p0[1] + dy)])
            w = self.geometry(w["handle"])
        img = self.shot()
        self.keep_full("filer", "open", img)
        self.keep("filer", "window", img, w["outline"])
        self.note("filer", handle=w["handle"], outline=w["outline"], visible=w["visible"],
                  opened_at=asked)

    def title(self):
        m, w = self.m, self.filer_window()
        o, v = w["outline"], w["visible"]
        p0 = ((v[0] + v[2]) // 2, (v[3] + o[3]) // 2)
        dx, dy = 200, -300
        p1 = (p0[0] + dx, p0[1] + dy)
        before = self.shot()
        mid = m.drag([p0, p1], during=m.shot)
        after = self.shot()
        w2 = self.filer_window()
        moved = (o[0] + dx, o[1] + dy, o[2] + dx, o[3] + dy)
        self.keep_full("title", "mid", mid)
        self.keep("title", "mid", mid, moved)
        self.keep("title", "after", after, w2["outline"])
        self.keep_full("title", "before", before)
        self.keep_full("title", "after", after)
        bare = Image.open(os.path.join(self.out, "filer-full-bare.png")).convert("RGB")
        res = self.residue(bare, after, o, w2["outline"])
        m.drag([p1, p0])
        w3 = self.filer_window()
        self.note("title", outline_after=w2["outline"], expected=moved, residue_px=res,
                  outline_back=w3["outline"])

    def size(self):
        m, w = self.m, self.filer_window()
        o, v = w["outline"], w["visible"]
        p0 = self.size_icon(o, v)
        dx, dy = 200, -200
        mid = m.drag([p0, (p0[0] + dx, p0[1] + dy)], during=m.shot)
        after = self.shot()
        w2 = self.filer_window()
        grown = (o[0], o[1] + dy, o[2] + dx, o[3])
        self.keep("size", "mid", mid, grown)
        self.keep("size", "after", after, w2["outline"])
        self.note("size", outline_after=w2["outline"], expected=grown)

    def rubber(self):
        m, w = self.m, self.filer_window()
        o, v = w["outline"], w["visible"]
        a, b = (v[2] - 40, v[1] + 40), (v[0] + 40, v[3] - 20)
        mid = m.drag([a, b], during=m.shot)
        after = self.shot()
        self.keep("rubber", "mid", mid, o)
        self.keep("rubber", "after", after, o)
        m.mouse_to(*a)
        time.sleep(0.3)
        m.click()
        time.sleep(0.5)
        clear = self.shot()
        self.keep("rubber", "cleared", clear, o)
        self.note("rubber", start=a, end=b)

    def sprite(self):
        m, w = self.m, self.filer_window()
        o, v = w["outline"], w["visible"]
        a = (v[0] + 96, v[3] - 50)
        b = (min(a[0] + 300, v[2] - 60), max(a[1] - 250, v[1] + 60))
        mid = m.drag([a, b], during=m.shot)
        after = self.shot()
        self.keep("sprite", "mid", mid, o)
        self.keep("sprite", "after", after, o)
        self.note("sprite", start=a, end=b)

    def shrink(self):
        m, w = self.m, self.filer_window()
        o, v = w["outline"], w["visible"]
        p0 = self.size_icon(o, v)
        m.drag([p0, (p0[0] - 200, p0[1] + 200)])
        img = self.shot()
        w2 = self.filer_window()
        self.keep("shrink", "window", img, w2["outline"])
        self.note("shrink", outline=w2["outline"])

    def edit(self):
        m = self.m
        before = self.shot()
        m.cmd("Filer_Run %s.Text" % DIR)
        time.sleep(8)
        after = self.shot()
        w = self.window_at_change(before, after, exclude=(self.res["filer"]["handle"],))
        if not w or w.get("handle", 0) <= 0:
            self.note("edit", error="no window appeared")
            return
        o, v = w["outline"], w["visible"]
        img = self.shot()
        self.keep_full("edit", "open", img)
        self.keep("edit", "open", img, o)
        arrow = self.down_arrow(o, v)
        m.mouse_to(*arrow)
        time.sleep(0.3)
        for _ in range(12):
            m.click()
            time.sleep(0.35)
        img = self.shot()
        self.keep("edit", "scrolled", img, o)
        self.note("edit", handle=w["handle"], outline=o, visible=v, arrow=arrow)
        m.mouse_to(o[0] + 56, (v[3] + o[3]) // 2)
        time.sleep(0.3)
        m.click()
        time.sleep(1)
        self.note("edit", quit=quit_task(m, "Edit"))

    def direct(self):
        m = self.m
        mo = m.mode()
        info = m.basic(DIRECT)
        time.sleep(1)
        one = self.shot()
        time.sleep(2)
        three = self.shot()
        box = (760, 60, 824, 124)
        one.crop(box).save(os.path.join(self.out, "direct-1s.png"))
        three.crop(box).save(os.path.join(self.out, "direct-3s.png"))
        self.keep_full("direct", "1s", one)
        h = mo["H"]
        m.basic(FORCE.replace("BOX", "%d,%d,%d,%d" % (760 << mo["XEig"], (h - 124) << mo["YEig"],
                                                       824 << mo["XEig"], (h - 60) << mo["YEig"])))
        time.sleep(1)
        self.note("direct", info=info.strip())

    def palette(self):
        m = self.m
        old = [int(x) for x in m.basic(PALETTE_READ).split()]
        new = list(old)
        new[7] = 0x0000FF00                      # &BBGGRR00: red
        m.basic(PALETTE_SET.replace("VALUES", ",".join(str(x) for x in new)))
        time.sleep(2.5)
        img = self.shot()
        w = self.filer_window()
        self.keep_full("palette", "red7", img)
        self.keep("palette", "window", img, w["outline"])
        m.basic(PALETTE_SET.replace("VALUES", ",".join(str(x) for x in old)))
        time.sleep(2.5)
        back = [int(x) for x in m.basic(PALETTE_READ).split()]
        self.note("palette", old=["%08X" % (x & 0xFFFFFFFF) for x in old], restored=(back == old))

    def mode(self):
        m = self.m
        first = self.shot()
        m.cmd("WimpMode X800 Y600 C16M")
        try:
            time.sleep(5)
            mo = m.mode(fresh=True)
            img = self.shot()
            w = self.filer_window()
            self.keep_full("mode", "800x600", img)
            self.keep("mode", "window", img, w["outline"])
        finally:
            # Always put the mode back, whatever failed.
            m.cmd("WimpMode %s" % MODES[m.name])
            time.sleep(5)
            back = m.mode(fresh=True)
        m.cmd("Filer_CloseDir %s" % DIR)
        time.sleep(1)
        base = self.shot()
        m.cmd("Filer_OpenDir %s 1200 1200 560 500 -li -sn" % DIR)
        time.sleep(2.5)
        again = self.shot()
        self.res["filer"]["handle"] = self.window_at_change(base, again)["handle"]
        again = self.shot()
        self.keep_full("mode", "back", again)
        # The screen put back: count what differs from before the change,
        # outside the Filer window (which was reopened).
        w2 = self.filer_window()
        diff = rig.count_diff(first, again) if first.size == again.size else -1
        self.note("mode", mode_800=mo, mode_back=back, outline_800=w["outline"],
                  differs_from_before_px=diff, outline_back=w2["outline"])

    def netsurf(self):
        m = self.m
        self.note("netsurf", quit_before=quit_task(m, "NetSurf"))
        time.sleep(3)
        before = self.shot()
        m.cmd("Filer_Run %s" % NETSURF[m.name])
        time.sleep(15)
        loaded = self.shot()
        # Its icon on the icon bar: what changed in the bar's rows.
        mo = m.mode()
        h = mo["H"]
        bar = (0, h - 64, mo["W"], h)
        bb = rig.changed_bbox(before.crop(bar), loaded.crop(bar))
        if bb is None:
            self.keep_full("netsurf", "loaded", loaded)
            self.note("netsurf", error="no icon bar icon appeared")
            return
        # A new icon on the right of the bar goes in at the left of that
        # group and pushes nothing to its left, so it is the change's left end.
        px, py = bb[0] + 16, h - 64 + (bb[1] + bb[3]) // 2
        m.mouse_to(px << mo["XEig"], (h - 1 - py) << mo["YEig"])
        time.sleep(0.3)
        m.click()
        time.sleep(20)
        after = self.shot()
        w = self.window_at_change(loaded, after)
        if not w or w.get("handle", 0) <= 0:
            self.keep_full("netsurf", "after", after)
            self.note("netsurf", error="no window appeared")
            return
        img = self.shot()
        self.keep_full("netsurf", "open", img)
        self.keep("netsurf", "window", img, w["outline"])
        self.note("netsurf", handle=w["handle"], outline=w["outline"], visible=w["visible"])
        self.note("netsurf", quit_after=quit_task(m, "NetSurf"))


def quit_task(m, name):
    return m.basic(QUIT_TASK.replace("NAME", name), task=True).strip()


ORDER = ["setup", "filer", "title", "size", "rubber", "sprite", "shrink", "edit", "direct",
         "palette", "mode", "netsurf"]


def main(argv):
    if len(argv) < 3 or argv[1] not in ("board", "emu"):
        sys.stderr.write(__doc__)
        return 2
    m = rig.Board() if argv[1] == "board" else rig.Emu()
    r = Run(m, argv[2])
    for s in argv[3:] or ORDER:
        t0 = time.time()
        r.res.pop(s, None)
        try:
            getattr(r, s)()
        except Exception as e:          # one scene failing must not stop the rest
            r.note(s, error="%s: %s" % (type(e).__name__, e))
        print("%s %s: %.1f s" % (m.name, s, time.time() - t0), flush=True)
    m.mouse_to(*PARK)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
