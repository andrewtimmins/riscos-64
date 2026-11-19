#!/usr/bin/env python3
"""vncshot: one picture of a RiscOS-64 VNC display, from the host.

  vncshot.py HOST[:PORT] PASSWD OUT.png [x y [buttons]]

PORT 5900 is VNCServer (the primary display), 5901 VNCDisplay (a display
of its own, Doc.Plans.Displays "The test driver").  PASSWD is the 8
obscured bytes of Choices:VNCServer.Passwd (vncpasswd format), as
vncbench.py takes it.  With x y, a PointerEvent is sent there first (the
viewer's pixels from the top left, buttons a mask, default 0), which on
VNCDisplay puts the desktop's pointer on that display.  A minimal RFB 3.8
client: VNC Authentication, 32 bpp true colour, Raw only, one
non-incremental request."""
import socket, struct, sys, time, warnings
warnings.filterwarnings("ignore")
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from PIL import Image

FIXED = bytes([23, 82, 107, 6, 35, 78, 88, 7])

def des(key, data, enc=True):
    c = Cipher(algorithms.TripleDES(key * 3), modes.ECB())
    x = c.encryptor() if enc else c.decryptor()
    return x.update(data) + x.finalize()

def rev(b):
    return int('{:08b}'.format(b)[::-1], 2)

def main():
    host, pwfile, out = sys.argv[1], sys.argv[2], sys.argv[3]
    port = 5900
    if ":" in host:
        host, port = host.split(":")[0], int(host.split(":")[1])
    pw = des(bytes(rev(b) for b in FIXED), open(pwfile, "rb").read()[:8], False).rstrip(b"\0")
    s = socket.create_connection((host, port), timeout=20)
    buf = b""
    def recv(n):
        nonlocal buf
        while len(buf) < n:
            d = s.recv(1 << 20)
            if not d:
                raise SystemExit("closed")
            buf += d
        r, buf = buf[:n], buf[n:]
        return r
    recv(12)
    s.sendall(b"RFB 003.008\n")
    types = recv(recv(1)[0])
    if 2 not in types:
        raise SystemExit("no VNC auth")
    s.sendall(b"\x02")
    key = bytes(rev(b) for b in pw.ljust(8, b"\0")[:8])
    s.sendall(des(key, recv(16)))
    if struct.unpack(">I", recv(4))[0]:
        raise SystemExit("auth failed")
    s.sendall(b"\x01")
    w, h = struct.unpack(">HH", recv(4))
    recv(16)
    name = recv(struct.unpack(">I", recv(4))[0])
    # 32 bpp, depth 24, little endian, true colour, red at 16, green 8, blue 0
    s.sendall(struct.pack(">B3xBBBBHHHBBB3x", 0, 32, 24, 0, 1, 255, 255, 255, 16, 8, 0))
    s.sendall(struct.pack(">BxHi", 2, 1, 0))     # Raw only
    if len(sys.argv) > 5:
        x, y = int(sys.argv[4]), int(sys.argv[5])
        b = int(sys.argv[6]) if len(sys.argv) > 6 else 0
        s.sendall(struct.pack(">BBHH", 5, b, x, y))
        time.sleep(0.5)
    s.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, w, h))
    img = Image.new("RGB", (w, h))
    got = 0
    while got < w * h:
        t = recv(1)[0]
        if t != 0:
            if t == 1:
                recv(5); n = struct.unpack(">H", recv(2))[0]; recv(6 * n)
            elif t == 2:
                pass
            continue
        recv(1)
        for _ in range(struct.unpack(">H", recv(2))[0]):
            rx, ry, rw, rh, enc = struct.unpack(">HHHHi", recv(12))
            if enc == -223:                      # DesktopSize
                w, h = rw, rh
                img = Image.new("RGB", (w, h)); got = 0
                s.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, w, h))
                continue
            if enc != 0:
                raise SystemExit("unexpected encoding %d" % enc)
            data = recv(rw * rh * 4)
            part = Image.frombytes("RGB", (rw, rh), data, "raw", "BGRX")
            img.paste(part, (rx, ry))
            got += rw * rh
    img.save(out)
    print("%s: %dx%d from %r" % (out, w, h, name))

main()
