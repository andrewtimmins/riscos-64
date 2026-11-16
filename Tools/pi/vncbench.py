#!/usr/bin/env python3
"""vncbench: time VNCServer on the board from the host (read-only apart from
the Filer windows it opens and closes over rd).

  vncbench.py HOST PASSWD latency N [DIR]   N Filer_OpenDir/CloseDir of DIR over rd,
        each timed from the rd command's return to the first FramebufferUpdate
        with rectangles, and to the end of the burst (no update for 300 ms)
  vncbench.py HOST PASSWD soak SECONDS [DIR] open/close continuously, *Profile around
        it; updates/s, bytes/s, latency of each
  vncbench.py HOST PASSWD fps SECONDS       whole-screen (non-incremental) requests back to
        back: frames/s, and each CPU's share busy over it from *PerfTest Usage (PerfTest
        must be loaded)
  vncbench.py HOST PASSWD dump X Y W H FILE  one non-incremental request for that box; the
        FramebufferUpdate's bytes as they came, into FILE, to compare two servers' output
PASSWD: the 8 obscured bytes of Choices:VNCServer.Passwd (vncpasswd format).
A minimal RFB 3.8 client: VNC Authentication, the server's pixel format,
encodings ZRLE then Raw, Cursor, DesktopSize; an incremental request is
always outstanding, as a real viewer keeps one."""
import importlib.machinery, importlib.util, socket, struct, sys, threading, time, warnings
warnings.filterwarnings("ignore")
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

def des(key, data):
    e = Cipher(algorithms.TripleDES(key * 3), modes.ECB()).encryptor()
    return e.update(data) + e.finalize()

def undes(key, data):
    d = Cipher(algorithms.TripleDES(key * 3), modes.ECB()).decryptor()
    return d.update(data) + d.finalize()

def rev(b):
    return int('{:08b}'.format(b)[::-1], 2)

FIXED = bytes([23, 82, 107, 6, 35, 78, 88, 7])

class RFB:
    def __init__(self, host, pw):
        self.s = socket.create_connection((host, 5900), timeout=20)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.buf = b""
        self.bytes = 0
        v = self.recv(12)
        self.s.sendall(b"RFB 003.008\n")
        n = self.recv(1)[0]
        types = self.recv(n)
        if 2 not in types:
            raise SystemExit("no VNC auth: %r" % types)
        self.s.sendall(b"\x02")
        ch = self.recv(16)
        key = bytes(rev(b) for b in pw.ljust(8, b"\0")[:8])
        self.s.sendall(des(key, ch))
        r = struct.unpack(">I", self.recv(4))[0]
        if r:
            raise SystemExit("auth failed")
        self.s.sendall(b"\x01")
        w, h = struct.unpack(">HH", self.recv(4))
        pf = self.recv(16)
        nl = struct.unpack(">I", self.recv(4))[0]
        self.name = self.recv(nl)
        self.w, self.h, self.bpp = w, h, pf[0]
        encs = [16, 0, -239, -223]
        self.s.sendall(struct.pack(">BxH", 2, len(encs)) + b"".join(struct.pack(">i", e) for e in encs))
        self.events = []          # (t_end, nrects_real, area, bytes)
        self.lock = threading.Lock()
        self.cond = threading.Condition(self.lock)
        self.s.settimeout(None)

    def recv(self, n):
        while len(self.buf) < n:
            d = self.s.recv(1 << 20)
            if not d:
                raise EOFError
            self.bytes += len(d)
            self.buf += d
        r, self.buf = self.buf[:n], self.buf[n:]
        return r

    def request(self, inc):
        self.s.sendall(struct.pack(">BBHHHH", 3, inc, 0, 0, self.w, self.h))

    def loop(self):
        bpp = self.bpp // 8
        self.request(0)
        while True:
            t = self.recv(1)[0]
            if t == 0:
                self.recv(1)
                n = struct.unpack(">H", self.recv(2))[0]
                real = 0
                area = 0
                for _ in range(n):
                    x, y, w, h, e = struct.unpack(">HHHHi", self.recv(12))
                    if e == 16:
                        l = struct.unpack(">I", self.recv(4))[0]; self.recv(l); real += 1; area += w * h
                    elif e == 0:
                        self.recv(w * h * bpp); real += 1; area += w * h
                    elif e == -239:
                        self.recv(w * h * bpp + ((w + 7) // 8) * h)
                    elif e == -223:
                        self.w, self.h = w, h
                    else:
                        raise SystemExit("encoding %d" % e)
                now = time.monotonic()
                self.request(1)
                with self.cond:
                    self.events.append((now, real, area, self.bytes))
                    self.cond.notify_all()
            elif t == 1:
                self.recv(3); n = struct.unpack(">H", self.recv(2))[0]; self.recv(6 * n)
            elif t == 2:
                pass
            elif t == 3:
                self.recv(3); l = struct.unpack(">I", self.recv(4))[0]; self.recv(l)
            else:
                raise SystemExit("message %d" % t)

def rd_module():
    here = __import__("os").path.dirname(__import__("os").path.abspath(__file__))
    sys.path.insert(0, here)
    loader = importlib.machinery.SourceFileLoader("rdmod", here + "/rd")
    spec = importlib.util.spec_from_loader("rdmod", loader)
    m = importlib.util.module_from_spec(spec); loader.exec_module(m)
    return m

def wait_burst(c, since, quiet=0.3, most=5.0):
    """First update with rectangles after since, and the last before quiet."""
    first = last = None
    area = 0
    end = time.monotonic() + most
    i = 0
    while time.monotonic() < end:
        with c.cond:
            ev = [e for e in c.events if e[0] > since and e[1] > 0]
        if ev:
            first = first or ev[0][0]
            last = ev[-1][0]
            area = sum(e[2] for e in ev)
            if time.monotonic() - last > quiet:
                break
        time.sleep(0.005)
    return first, last, area

def usage(cmd):
    """*PerfTest Usage: (now, {cpu: busy})."""
    now = 0; busy = {}
    for line in cmd("PerfTest Usage").splitlines():
        w = line.split()
        if len(w) >= 4 and w[2] == "now":
            now = int(w[3])
        elif len(w) >= 8 and w[2] == "CPU":
            busy[int(w[3])] = int(w[5])
    return now, busy

class Raw:
    """A connection that keeps the bytes of each FramebufferUpdate whole."""
    def __init__(self, host, pw):
        self.c = RFB(host, pw)

    def update(self, x, y, w, h, inc=0):
        c = self.c
        c.s.sendall(struct.pack(">BBHHHH", 3, inc, x, y, w, h))
        bpp = c.bpp // 8
        while True:
            t = c.recv(1)[0]
            if t == 0:
                out = bytearray([0]) + c.recv(1)
                nb = c.recv(2); out += nb
                n = struct.unpack(">H", nb)[0]
                real = 0
                for _ in range(n):
                    hd = c.recv(12); out += hd
                    rx, ry, rw, rh, e = struct.unpack(">HHHHi", hd)
                    if e == 16:
                        lb = c.recv(4); out += lb; out += c.recv(struct.unpack(">I", lb)[0]); real += 1
                    elif e == 0:
                        out += c.recv(rw * rh * bpp); real += 1
                    elif e == -239:
                        out += c.recv(rw * rh * bpp + ((rw + 7) // 8) * rh)
                    elif e == -223:
                        c.w, c.h = rw, rh
                    else:
                        raise SystemExit("encoding %d" % e)
                if real:
                    return bytes(out)
            elif t == 1:
                c.recv(3); n = struct.unpack(">H", c.recv(2))[0]; c.recv(6 * n)
            elif t == 2:
                pass
            elif t == 3:
                c.recv(3); l = struct.unpack(">I", c.recv(4))[0]; c.recv(l)

def main():
    host, pwfile, mode, arg = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
    if mode in ("fps", "dump"):
        pw = undes(bytes(rev(b) for b in FIXED), open(pwfile, "rb").read()[:8]).rstrip(b"\0")
        r = Raw(host, pw)
        c = r.c
        print("connected %dx%d %d bpp %r" % (c.w, c.h, c.bpp, c.name))
        if mode == "dump":
            x, y, w, h = int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
            r.update(0, 0, c.w, c.h)                  # the cursor and first whole screen out of the way
            data = r.update(x, y, w, h)
            open(sys.argv[8], "wb").write(data)
            print("%d bytes for %d,%d %dx%d into %s" % (len(data), x, y, w, h, sys.argv[8]))
            return
        rd = rd_module()
        rc = rd.Conn(host)
        def cmd(x):
            return rd.run(rc, x, echo=False).decode("latin-1")
        r.update(0, 0, c.w, c.h)
        n0, u0 = usage(cmd)
        t0 = time.monotonic(); b0 = c.bytes; frames = 0
        while time.monotonic() - t0 < arg:
            r.update(0, 0, c.w, c.h)
            frames += 1
        t1 = time.monotonic(); b1 = c.bytes
        n1, u1 = usage(cmd)
        span = max(n1 - n0, 1)
        print("frames %d in %.1f s = %.2f/s; %.0f KB/s" % (frames, t1 - t0, frames / (t1 - t0), (b1 - b0) / (t1 - t0) / 1024))
        print("busy over it: " + ", ".join("CPU %d %.1f%%" % (k, 100.0 * (u1[k] - u0.get(k, 0)) / span) for k in sorted(u1)))
        return
    d = sys.argv[5] if len(sys.argv) > 5 else "Resources:$.Apps"
    pw = undes(bytes(rev(b) for b in FIXED), open(pwfile, "rb").read()[:8]).rstrip(b"\0")
    c = RFB(host, pw)
    print("connected %dx%d %d bpp %r" % (c.w, c.h, c.bpp, c.name))
    threading.Thread(target=c.loop, daemon=True).start()
    time.sleep(2.0)                                   # the first whole screen
    rd = rd_module()
    r = rd.Conn(host)
    def cmd(x):
        return rd.run(r, x, echo=False).decode("latin-1")
    lat = []; burst = []
    t0 = time.monotonic(); b0 = c.bytes
    with c.cond: n0 = len(c.events)
    if mode == "soak":
        cmd("Profile Start 1000")
    count = int(arg) if mode == "latency" else 10 ** 9
    stop = time.monotonic() + (arg if mode == "soak" else 1e9)
    i = 0
    while i < count and time.monotonic() < stop:
        for what in ("Filer_OpenDir " + d + " 300 1000 900 500", "Filer_CloseDir " + d):
            cmd(what)
            ts = time.monotonic()
            f, l, a = wait_burst(c, ts, quiet=0.3 if mode == "latency" else 0.15)
            if f:
                lat.append((f - ts) * 1000); burst.append((l - ts) * 1000)
        i += 1
    t1 = time.monotonic(); b1 = c.bytes
    with c.cond: n1 = len(c.events)
    if mode == "soak":
        cmd("Profile Stop")
    lat.sort(); burst.sort()
    def st(v):
        return "n %d median %.1f mean %.1f min %.1f max %.1f ms" % (len(v), v[len(v)//2], sum(v)/len(v), v[0], v[-1]) if v else "none"
    print("first update after the command: " + st(lat))
    print("end of the burst:               " + st(burst))
    print("updates %d in %.1f s = %.1f/s; bytes %d = %.0f KB/s" % (n1 - n0, t1 - t0, (n1 - n0) / (t1 - t0), b1 - b0, (b1 - b0) / (t1 - t0) / 1024))

main()
