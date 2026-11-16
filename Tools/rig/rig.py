#!/usr/bin/env python3
"""rig.py: the same scene on the board and on RISC OS 5.30 in RPCEmu, each
screen photographed and the two compared pixel for pixel (Doc.Plans.Compositor,
phase 2's test rig).

Two machines behind one interface (class Board, class Emu):

  cmd(line)              a * command, what it printed
  basic(text)            a BBC BASIC V listing; what it wrote to the file
                         named by OUT$ (set by its first line).  The program
                         finishes with PROCend, never END, so that the board
                         can tell it has finished (PROCend makes a marker
                         file there, then QUITs)
  shot()                 the whole screen as a PIL image (RGB)
  mouse_to(x, y)         the pointer to x, y in OS units (y up)
  hold(), release()      Select down, Select up
  mode()                 dict: XEig YEig Log2BPP W H (pixels), the current mode

The board is worked through RemoteDebug (Tools.pi.rd's protocol, one TCP
connection kept open); programs on it are started with *WimpTask, never by
running them in the listener.  RPCEmu is worked through its HostCmd socket
(the guest's CLI) and its VNC server (screen and pointer), the same
interfaces Desktop.RPCEmu.tools.mcp.rpcemu_mcp uses; a program on it runs
through HostCmd, which waits for it.

Geometry is RISC OS's own: window(x, y) moves the pointer to x, y, then
asks the Wimp which window is there (Wimp_GetPointerInfo) and for its
outline and visible area (Wimp_GetWindowOutline, Wimp_GetWindowState), in
OS units; crop() turns an OS-unit box into the pixels of that machine's
screen with its own eigen factors.  Nothing is found by guessing at pixels.
"""
import importlib.machinery
import importlib.util
import os
import socket
import struct
import subprocess
import sys
import tempfile
import time

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.realpath(__file__))
PI = os.path.join(HERE, "..", "pi")

BOARD_HOST = os.environ.get("RIG_BOARD", "192.168.0.76")
EMU_DIR = os.path.expanduser(os.environ.get("RIG_EMU_DIR", "~/RPCEmu/machines/OS-530"))
EMU_VNC = int(os.environ.get("RIG_EMU_VNC", "5971"))


def _load_rd():
    loader = importlib.machinery.SourceFileLoader("rd", os.path.join(PI, "rd"))
    spec = importlib.util.spec_from_loader("rd", loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


rd = _load_rd()
rd.rate = lambda *a: None          # no transfer rates on standard error


# ---------------------------------------------------------------- BASIC

MODE_PROG = """
F%=OPENOUT(OUT$)
FOR I%=0 TO 5
READ V%
SYS "OS_ReadModeVariable",-1,V% TO ,,R%
BPUT#F%,STR$(V%)+" "+STR$(R%)
NEXT
CLOSE#F%
PROCend
DATA 4,5,9,11,12,0
"""

# Which window is under the pointer, and its outline and visible area.
WINDOW_PROG = """
DIM B% 64
SYS "Wimp_GetPointerInfo",,B%
W%=B%!12
F%=OPENOUT(OUT$)
BPUT#F%,"pointer "+STR$(B%!0)+" "+STR$(B%!4)+" "+STR$(W%)+" "+STR$(B%!16)
IF W%>0 THEN PROCw
CLOSE#F%
PROCend
DEF PROCw
!B%=W%
SYS "Wimp_GetWindowOutline",,B%
BPUT#F%,"outline "+STR$(B%!4)+" "+STR$(B%!8)+" "+STR$(B%!12)+" "+STR$(B%!16)
!B%=W%
SYS "Wimp_GetWindowState",,B%
BPUT#F%,"visible "+STR$(B%!4)+" "+STR$(B%!8)+" "+STR$(B%!12)+" "+STR$(B%!16)
ENDPROC
"""


def numbered(src):
    """Line numbers on a listing: BASIC loads a text file without them only
    by renumbering it and saying so, and a task's "Program renumbered" lands
    on the desktop's screen (the board's top left corner)."""
    return "".join("%d %s\n" % (10 * (i + 1), l) for i, l in
                   enumerate(x for x in src.split("\n") if x.strip()))


class Machine:
    name = "?"
    _mode = None

    def mode(self, fresh=False):
        if self._mode is None or fresh:
            out = self.basic(MODE_PROG)
            v = dict(tuple(map(int, l.split())) for l in out.split("\n") if l.strip())
            self._mode = {"XEig": v[4], "YEig": v[5], "Log2BPP": v[9],
                          "W": v[11] + 1, "H": v[12] + 1, "Flags": v[0]}
        return self._mode

    def window(self, x, y):
        """The window at x, y (OS units): {'handle', 'outline', 'visible'}."""
        self.mouse_to(x, y)
        time.sleep(0.3)
        out = self.basic(WINDOW_PROG)
        w = {}
        for l in out.split("\n"):
            p = l.split()
            if not p:
                continue
            if p[0] == "pointer":
                w["pointer"] = (int(p[1]), int(p[2]))
                w["handle"] = int(p[3])
            else:
                w[p[0]] = tuple(int(t) for t in p[1:5])
        return w

    def crop_box(self, box):
        """An OS-unit box (x0, y0 inclusive, x1, y1 exclusive, y up) as a PIL
        box (left, top, right, bottom) on this machine's screen."""
        m = self.mode()
        x0, y0, x1, y1 = box
        xe, ye, h = m["XEig"], m["YEig"], m["H"]
        return (x0 >> xe, h - (y1 >> ye), x1 >> xe, h - (y0 >> ye))

    def crop(self, img, box):
        return img.crop(self.crop_box(box))

    def drag(self, points, during=None, step_s=0.05):
        """Select held from points[0] through each point to the last; during()
        is called while it is still held at the last point."""
        self.mouse_to(*points[0])
        time.sleep(0.2)
        self.hold()
        time.sleep(0.2)
        a = points[0]
        for b in points[1:]:
            for i in range(1, 9):
                self.mouse_to(a[0] + (b[0] - a[0]) * i // 8, a[1] + (b[1] - a[1]) * i // 8)
                time.sleep(step_s)
            a = b
        time.sleep(0.5)
        r = during() if during else None
        self.release()
        time.sleep(0.5)
        return r


class Board(Machine):
    name = "board"
    RIG = "RAM::RamDisc0.$.Rig"

    def __init__(self, host=BOARD_HOST):
        self.host = host
        self.c = rd.Conn(host)
        self.n = 0

    def _again(self, f, *a):
        try:
            return f(*a)
        except (OSError, rd.Fail) as e:
            if isinstance(e, rd.Fail) and "connection" not in str(e):
                raise
            self.c = rd.Conn(self.host)
            return f(*a)

    def cmd(self, line):
        if rd.starts_a_program(line):
            raise rd.Fail("refused: %r starts a program in the listener" % line)
        return self._again(lambda: rd.run(self.c, line, echo=False)).decode("latin-1").replace("\r", "")

    def _simple(self, line):
        self.c.request(line)
        head = self.c.line()
        if head.startswith("ERR"):
            raise rd.Fail(head[4:])
        self.c.exactly(int(head[5:]))
        self.c.result()

    def mouse_to(self, x, y):
        self._again(self._simple, "MOUSETO %d %d" % (x, y))

    def hold(self):
        self._again(self._simple, "CLICK Select Hold")

    def release(self):
        self._again(self._simple, "CLICK Select Release")

    def click(self, button="Select"):
        self._again(self._simple, "CLICK %s" % button)

    def put(self, local, remote, ftype="FFD"):
        rd.put(self.c, local, remote, ftype)

    def get(self, remote, local):
        rd.get(self.c, remote, local)

    def stat(self, remote):
        try:
            return rd.stat(self.c, remote)
        except rd.Fail:
            return (0, 0, "")

    def shot(self):
        with tempfile.TemporaryDirectory() as d:
            png = os.path.join(d, "s.png")
            self.c.request("SHOT")
            with open(png + ".ff9", "wb") as f:
                self.c.data(f)
            subprocess.check_call([sys.executable, os.path.join(PI, "sprite2png.py"),
                                   png + ".ff9", png], stdout=subprocess.DEVNULL)
            img = Image.open(png).convert("RGB")
        # Normalised: *ScreenShot copies the screen's words into a sprite of
        # type 6, which is &TBGR; a mode whose ModeFlags have bit 14 (RGB
        # order, Kernel hdr.VduExt) holds &xRGB, which is what the
        # firmware's display path is (reports/col-report.md) and what its
        # monitor shows right.  So the shot is turned into what the
        # monitor shows: red and blue swapped back.
        if self.mode().get("Flags", 0) & (1 << 14):
            r, g, b = img.split()
            img = Image.merge("RGB", (b, g, r))
        return img

    def basic(self, text, timeout=60, task=True):
        """Run as a task of its own (*WimpTask), as Tools.pi.rd requires."""
        self.n += 1
        prog, out, done = (self.RIG + ".Prog%d" % self.n, self.RIG + ".Out%d" % self.n,
                           self.RIG + ".Done%d" % self.n)
        src = 'OUT$="%s"\n%s\nDEF PROCend\nOSCLI "Create %s 0"\nQUIT\n' % (out, text.strip(), done)
        with tempfile.NamedTemporaryFile("w", delete=False) as f:
            f.write(numbered(src))
        self.put(f.name, prog, "FD1")
        os.remove(f.name)
        self.cmd("WimpTask BASIC -quit " + prog)
        t0 = time.time()
        while self.stat(done)[0] != 1:
            if time.time() - t0 > timeout:
                raise rd.Fail("BASIC program %s did not finish" % prog)
            time.sleep(0.2)
        r = ""
        if self.stat(out)[0] == 1:
            with tempfile.NamedTemporaryFile(delete=False) as f:
                pass
            self.get(out, f.name)
            r = open(f.name, "rb").read().decode("latin-1").replace("\r", "\n")
            os.remove(f.name)
        self.cmd("Delete %s" % prog)
        self.cmd("Delete %s" % done)
        if self.stat(out)[0] == 1:
            self.cmd("Delete %s" % out)
        return r


class Emu(Machine):
    """RPCEmu's OS-530 machine: HostCmd for the CLI, VNC for the screen and
    the pointer (mouse_following=1, so a VNC pointer event puts the guest's
    pointer on that pixel)."""
    name = "emu"
    RIG = "RAM::RamDisc0.$.Rig"
    HOSTFS = "HostFS::HostFS.$.Rig"

    def __init__(self, d=EMU_DIR, vnc=EMU_VNC):
        self.dir = d
        self.hostfs = os.path.join(d, "hostfs", "Rig")
        os.makedirs(self.hostfs, exist_ok=True)
        self.hc = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.hc.connect(os.path.join(d, "hostcmd.sock"))
        self.hc.settimeout(2)
        try:
            self._frame()            # the banner
        except (OSError, socket.timeout):
            pass
        self.vport = vnc
        self.v = None
        self.buttons = 0
        self.at = (0, 0)
        self.n = 0

    # HostCmd: a line out; frames back, [type][u32 BE length][payload],
    # 'O' output, 'X' notice, 'D' done with the return code.
    def _recv(self, n, s):
        b = b""
        while len(b) < n:
            c = s.recv(n - len(b))
            if not c:
                raise OSError("connection closed")
            b += c
        return b

    def _frame(self):
        h = self._recv(5, self.hc)
        n = struct.unpack(">I", h[1:])[0]
        return chr(h[0]), self._recv(n, self.hc) if n else b""

    def cmd(self, line, timeout=60):
        self.hc.settimeout(timeout)
        self.hc.sendall(line.encode("latin-1") + b"\n")
        out = b""
        while True:
            t, p = self._frame()
            if t == "O":
                out += p
            elif t == "X" and b"busy" in p.lower():
                raise OSError("RPCEmu busy: " + p.decode("latin-1"))
            elif t == "D":
                return out.decode("latin-1").replace("\r", "")

    def basic(self, text, timeout=60, task=False):
        """Run through HostCmd (not a task), or with task=True as a task of
        its own through *WimpTask, as the board always does."""
        self.n += 1
        host_out = os.path.join(self.hostfs, "Out%d" % self.n)
        for f in os.listdir(self.hostfs):
            if f.startswith("Out%d," % self.n) or f == "Out%d" % self.n:
                os.remove(os.path.join(self.hostfs, f))
        out = self.HOSTFS + ".Out%d" % self.n
        done = os.path.join(self.hostfs, "Done%d" % self.n)
        end = 'OSCLI "Create %s.Done%d 0"\n' % (self.HOSTFS, self.n) if task else ""
        src = 'OUT$="%s"\n%s\nDEF PROCend\n%sQUIT\n' % (out, text.strip(), end)
        path = os.path.join(self.hostfs, "Prog%d,fd1" % self.n)
        open(path, "w").write(numbered(src))
        if task:
            # HostCmd's context is not a task ("Window Manager is currently
            # in use"), so a program that must be one starts with *WimpTask.
            self.cmd("WimpTask BASIC -quit %s.Prog%d" % (self.HOSTFS, self.n), timeout)
            t0 = time.time()
            while not any(f == "Done%d" % self.n or f.startswith("Done%d," % self.n)
                          for f in os.listdir(self.hostfs)):
                if time.time() - t0 > timeout:
                    raise OSError("BASIC task %d did not finish" % self.n)
                time.sleep(0.2)
            for f in os.listdir(self.hostfs):
                if f == "Done%d" % self.n or f.startswith("Done%d," % self.n):
                    os.remove(os.path.join(self.hostfs, f))
        else:
            self.cmd("BASIC -quit %s.Prog%d" % (self.HOSTFS, self.n), timeout)
        os.remove(path)
        r = ""
        for f in os.listdir(self.hostfs):
            if f == "Out%d" % self.n or f.startswith("Out%d," % self.n):
                r = open(os.path.join(self.hostfs, f), "rb").read().decode("latin-1")
                os.remove(os.path.join(self.hostfs, f))
        return r.replace("\r", "\n")

    # VNC (RFB 3.3, no authentication, Raw encoding)
    def _vnc(self):
        s = socket.create_connection(("127.0.0.1", self.vport), timeout=15)
        self._recv(12, s)
        s.sendall(b"RFB 003.003\n")
        sec = struct.unpack(">I", self._recv(4, s))[0]
        if sec != 1:
            raise OSError("VNC security type %d" % sec)
        s.sendall(b"\x01")
        w, h = struct.unpack(">HH", self._recv(4, s))
        self._recv(16, s)
        self._recv(struct.unpack(">I", self._recv(4, s))[0], s)
        return s, w, h

    def shot(self):
        s, w, h = self._vnc()
        try:
            # 32 bits, little-endian, red at bit 0: each pixel R G B x.
            s.sendall(struct.pack(">BBBB", 0, 0, 0, 0) + struct.pack(">BBBB", 32, 24, 0, 1)
                      + struct.pack(">HHH", 255, 255, 255) + struct.pack(">BBB", 0, 8, 16)
                      + b"\0\0\0")
            s.sendall(struct.pack(">BBHi", 2, 0, 1, 0))
            s.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, w, h))
            fb = bytearray(w * h * 4)
            mt = self._recv(1, s)[0]
            while mt != 0:
                self._recv({1: 5, 3: 7}.get(mt, 0), s)
                mt = self._recv(1, s)[0]
            self._recv(1, s)
            for _ in range(struct.unpack(">H", self._recv(2, s))[0]):
                x, y, rw, rh, enc = struct.unpack(">HHHHi", self._recv(12, s))
                if enc != 0:
                    raise OSError("VNC encoding %d" % enc)
                data = self._recv(rw * rh * 4, s)
                for row in range(rh):
                    o = ((y + row) * w + x) * 4
                    fb[o:o + rw * 4] = data[row * rw * 4:(row + 1) * rw * 4]
        finally:
            s.close()
        return Image.frombuffer("RGBX", (w, h), bytes(fb), "raw", "RGBX", 0, 1).convert("RGB")

    def _pointer(self, px, py):
        if self.v is None:
            self.v = self._vnc()[0]
        self.v.sendall(struct.pack(">BBHH", 5, self.buttons, px, py))
        self.at = (px, py)

    def mouse_to(self, x, y):
        m = self.mode()
        # RPCEmu's VNC pointer lands one pixel row above the one asked for
        # (OS_Mouse reads back y + 2 for row H - 1 - y/2, measured
        # 06/11/2026), so the row is one lower than the arithmetic says.
        self._pointer(max(0, min(m["W"] - 1, x >> m["XEig"])),
                      max(0, min(m["H"] - 1, m["H"] - (y >> m["YEig"]))))

    def hold(self):
        self.buttons = 1
        self._pointer(*self.at)

    def release(self):
        self.buttons = 0
        self._pointer(*self.at)

    def click(self, button="Select"):
        self.buttons = {"Select": 1, "Menu": 2, "Adjust": 4}[button]
        self._pointer(*self.at)
        time.sleep(0.08)
        self.buttons = 0
        self._pointer(*self.at)


# ---------------------------------------------------------------- compare

def compare(a, b, out_png=None, labels=("RPCEmu 5.30", "board")):
    """Pixel for pixel: (differing pixels, compared pixels, bbox of the
    differences in a's coordinates, size note).  Images of different sizes
    are compared over their common top-left part and the size difference is
    reported.  out_png gets three panels: a, b, and the differences (red on
    a dimmed copy of a)."""
    w, h = min(a.width, b.width), min(a.height, b.height)
    note = "" if a.size == b.size else "sizes differ: %dx%d vs %dx%d" % (a.width, a.height,
                                                                        b.width, b.height)
    ac, bc = a.crop((0, 0, w, h)), b.crop((0, 0, w, h))
    d = ImageChops.difference(ac, bc).convert("L").point(lambda v: 255 if v else 0)
    n = d.histogram()[255]
    bbox = d.getbbox()
    if out_png:
        dim = Image.blend(ac, Image.new("RGB", ac.size, (255, 255, 255)), 0.7)
        red = Image.new("RGB", ac.size, (255, 0, 0))
        dim.paste(red, (0, 0), d)
        W = a.width + b.width + w + 16
        H = max(a.height, b.height)
        panel = Image.new("RGB", (W, H), (64, 64, 64))
        panel.paste(a, (0, 0))
        panel.paste(b, (a.width + 8, 0))
        panel.paste(dim, (a.width + b.width + 16, 0))
        panel.save(out_png)
    return n, w * h, bbox, note


def changed_bbox(before, after):
    """Where two shots of one machine differ (PIL box), or None."""
    d = ImageChops.difference(before, after).convert("L").point(lambda v: 255 if v else 0)
    return d.getbbox()


def count_diff(a, b):
    d = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v else 0)
    return d.histogram()[255]


def kinds(a, b):
    """Of the pixels that differ (common top left part): how many differ by
    more than 16 in some channel, and how many would be equal (within 16)
    if b's red and blue were swapped."""
    w, h = min(a.width, b.width), min(a.height, b.height)
    pa, pb = a.crop((0, 0, w, h)).getdata(), b.crop((0, 0, w, h)).getdata()
    big = swapped = 0
    for x, y in zip(pa, pb):
        if x == y:
            continue
        if max(abs(x[i] - y[i]) for i in range(3)) > 16:
            big += 1
            if (abs(x[0] - y[2]) <= 16 and abs(x[1] - y[1]) <= 16 and abs(x[2] - y[0]) <= 16):
                swapped += 1
    return big, swapped
