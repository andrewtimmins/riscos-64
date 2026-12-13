#!/usr/bin/env python3
"""test_rd.py: the host test of rd's fast path (Doc.Plans.RemoteDebugFast),
against a fake RemoteDebug in this file that speaks the protocol of the old
module (no HELLO) or the new (HELLO, MKDIR, LIST, GETR, SHOTZ, extended PUT
and STAT).  No board and no QEMU.

  python3 Tools/pi/test_rd.py [<dir of lz4test's .lz4 and .raw files>]

The lz4 files come from "gmake -C Sources/Programmer/RemoteDebug hosttest"
(work/host/lz4): the C compressor's output, decoded here with rd's decoder.
"""
import glob
import hashlib
import hmac
import importlib.machinery
import importlib.util
import os
import socket
import socketserver
import struct
import sys
import tempfile
import threading
import unittest
import zlib

HERE = os.path.dirname(os.path.realpath(__file__))
_l = importlib.machinery.SourceFileLoader("rd", os.path.join(HERE, "rd"))
_s = importlib.util.spec_from_loader("rd", _l)
rd = importlib.util.module_from_spec(_s)
_l.exec_module(rd)

LZ4DIR = sys.argv.pop(1) if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.join(
    HERE, "..", "..", "Sources", "Programmer", "RemoteDebug", "work", "host", "lz4")


class Board:
    """The fake machine's files: RISC OS names "A.B.C" under a directory."""

    def __init__(self, root, new):
        self.root, self.new = root, new
        self.meta = {}                      # path -> [load, exec, attr]
        self.log = []
        os.makedirs(os.path.join(root, "Disc"), exist_ok=True)
        self.drop_after = None              # cut the next GET after this many bytes, once
        self.key = None                     # a key the machine asks for (*RemoteDebug Key)

    def path(self, name):
        return os.path.join(self.root, *[p.replace("/", ".") for p in name.split(".")])


def handler_for(board):
    class H(socketserver.StreamRequestHandler):
        def reply(self, text):
            self.wfile.write(text.encode("latin-1"))
            self.wfile.flush()

        def handle(self):
            if board.key is not None:
                # The machine's challenge (Programmer.RemoteDebug c.net, authenticate).
                nonce = os.urandom(16).hex()
                self.reply("RemoteDebug key %s\n" % nonce)
                want = hmac.new(board.key, nonce.encode(), hashlib.sha256).hexdigest()
                got = self.rfile.readline().decode("latin-1").rstrip("\r\n")
                if got != "AUTH " + want:
                    self.reply("ERR &4B6 RemoteDebug: the key was not given\n")
                    return
            self.reply("RemoteDebug ready\n")
            while True:
                line = self.rfile.readline()
                if not line:
                    return
                words = line.decode("latin-1").rstrip("\r\n").split(" ")
                verb = words[0].upper()
                board.log.append(verb)
                if verb == "QUIT":
                    self.reply("OK\n")
                    return
                if verb == "HELLO" and board.new:
                    self.reply("OK RDX 2 1048576 1\n")
                elif verb == "PUT":
                    name, typ, n = words[1], words[2], int(words[3])
                    data = self.rfile.read(n)
                    p = board.path(name)
                    try:
                        with open(p, "wb") as f:
                            f.write(data)
                    except OSError as e:
                        self.reply("ERR &4B0 %s\n" % e)
                        continue
                    opts = dict(w.split("=") for w in words[4:] if "=" in w)
                    if "load" in opts:
                        load, ex = int(opts["load"], 16), int(opts.get("exec", "0"), 16)
                    elif typ == "-":
                        load, ex = 0xFFFFFD00, 0
                    else:
                        load, ex = 0xFFF00000 | int(typ, 16) << 8, 0
                    board.meta[p] = [load, ex, int(opts.get("attr", "3"), 16)]
                    self.reply("OK %08X\n" % (zlib.crc32(data) & 0xFFFFFFFF))
                elif verb in ("GET", "GETR") and (verb == "GET" or board.new):
                    p = board.path(words[1])
                    if not os.path.isfile(p):
                        self.reply("ERR &D6 Not found\n")
                        continue
                    data = open(p, "rb").read()
                    off = int(words[2]) if verb == "GETR" else 0
                    body = data[off:]
                    self.reply("DATA %d\n" % len(body))
                    if board.drop_after is not None:
                        k, board.drop_after = board.drop_after, None
                        self.wfile.write(body[:k])
                        self.wfile.flush()
                        return                              # the connection goes
                    self.wfile.write(body)
                    self.reply("OK %08X\n" % (zlib.crc32(body) & 0xFFFFFFFF))
                elif verb == "STAT":
                    p = board.path(words[1])
                    if os.path.isdir(p):
                        self.reply("OK 2 0 000\n")
                    elif os.path.isfile(p):
                        l, e, a = board.meta.get(p, [0xFFFFFD00, 0, 3])
                        extra = " %08X %08X %X" % (l, e, a) if board.new else ""
                        self.reply("OK 1 %d %03X%s\n" % (os.path.getsize(p), (l >> 8) & 0xFFF, extra))
                    else:
                        self.reply("OK 0 0 000%s\n" % (" 0 0 0" if board.new else ""))
                elif verb == "MKDIR" and board.new:
                    os.makedirs(board.path(words[1]), exist_ok=True)
                    self.reply("OK\n")
                elif verb == "CMD" and words[1].lower() == "cdir":
                    os.makedirs(board.path(words[2]), exist_ok=True)
                    self.reply("DATA 0\nOK\n")
                elif verb == "LIST" and board.new:
                    d = board.path(words[1])
                    out = ""
                    for n in sorted(os.listdir(d)):
                        p = os.path.join(d, n)
                        n = n.replace(".", "/")
                        if os.path.isdir(p):
                            out += "2 0 00000000 00000000 3 --- %s\n" % n
                        else:
                            l, e, a = board.meta.get(p, [0xFFFFFD00, 0, 3])
                            t = "%03X" % ((l >> 8) & 0xFFF) if (l >> 20) == 0xFFF else "---"
                            out += "1 %d %08X %08X %X %s %s\n" % (os.path.getsize(p), l, e, a, t, n)
                    self.reply("DATA %d\n%sOK\n" % (len(out), out))
                else:
                    self.reply("ERR &4B0 Unknown request\n")
    return H


class Server:
    def __init__(self, new=True):
        self.dir = tempfile.TemporaryDirectory()
        self.board = Board(self.dir.name, new)
        socketserver.ThreadingTCPServer.allow_reuse_address = True
        self.srv = socketserver.ThreadingTCPServer(("127.0.0.1", 0), handler_for(self.board))
        self.srv.daemon_threads = True
        self.port = self.srv.server_address[1]
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        self.host = "127.0.0.1:%d" % self.port

    def close(self):
        self.srv.shutdown()
        self.srv.server_close()
        self.dir.cleanup()


class Lz4(unittest.TestCase):
    def test_c_output_decodes(self):
        files = glob.glob(os.path.join(LZ4DIR, "*.lz4"))
        if not files:
            self.skipTest("no lz4test output in %s (gmake hosttest in RemoteDebug)" % LZ4DIR)
        for f in files:
            raw = open(f[:-4] + ".raw", "rb").read()
            self.assertEqual(bytes(rd.lz4_block(open(f, "rb").read(), len(raw))), raw, f)


class Tree(unittest.TestCase):
    def make(self, new):
        self.srv = Server(new)
        self.addCleanup(self.srv.close)
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        return self.srv.host

    def local_tree(self):
        t = os.path.join(self.tmp.name, "src")
        os.makedirs(os.path.join(t, "a", "b"))
        files = {"top": b"x" * 10, "a/one,fff": b"one" * 1000, "a/b/two.c": os.urandom(300000),
                 "a/b/three,ffb": b"", "a/prog,1000": b"p" * 5,
                 "a/raw,deadbeef-cafef00d": b"r" * 7}
        files["a/tool"] = b"\x7fELF" + bytes(12) + b"\x02\x00" + bytes(20)
        for n, d in files.items():
            with open(os.path.join(t, n), "wb") as f:
                f.write(d)
        return t, files

    def check_roundtrip(self, new):
        host = self.make(new)
        t, files = self.local_tree()
        rd.putdir(rd.Conn(host), t, "Disc.Dest")
        b = self.srv.board
        self.assertEqual(open(b.path("Disc.Dest.top"), "rb").read(), files["top"])
        self.assertEqual(open(b.path("Disc.Dest.a.b.two/c"), "rb").read(), files["a/b/two.c"])
        meta = b.meta[b.path("Disc.Dest.a.one")]
        self.assertEqual(meta[0], 0xFFFFFF00)                       # ,fff
        self.assertEqual(b.meta[b.path("Disc.Dest.a.tool")][0], 0xFFFE1F00)  # an ELF is E1F
        self.assertEqual(b.meta[b.path("Disc.Dest.top")][0], 0xFFFFFD00)     # else FFD
        return host, t, files

    def test_putdir_new_module(self):
        host, t, files = self.check_roundtrip(True)
        b = self.srv.board
        self.assertEqual(b.meta[b.path("Disc.Dest.a.raw")][:2], [0xDEADBEEF, 0xCAFEF00D])
        self.assertNotIn("CMD", b.log)                              # MKDIR, not *CDir
        out = os.path.join(self.tmp.name, "back")
        rd.getdir(rd.Conn(host), "Disc.Dest", out)
        self.assertEqual(open(os.path.join(out, "a", "b", "two.c"), "rb").read(),
                         files["a/b/two.c"])                        # two.c -> two/c -> two.c, FFD
        self.assertEqual(open(os.path.join(out, "a", "one,fff"), "rb").read(), files["a/one,fff"])
        self.assertTrue(os.path.exists(os.path.join(out, "a", "raw,deadbeef-cafef00d")))
        self.assertEqual(open(os.path.join(out, "top"), "rb").read(), files["top"])

    def test_putdir_old_module(self):
        self.check_roundtrip(False)
        self.assertIn("CMD", self.srv.board.log)                    # *CDir through CMD

    def test_getdir_needs_the_new_module(self):
        host = self.make(False)
        with self.assertRaises(rd.Fail):
            rd.getdir(rd.Conn(host), "Disc", os.path.join(self.tmp.name, "o"))

    def test_attrs_round_trip(self):
        host = self.make(True)
        t, _ = self.local_tree()
        rd.putdir(rd.Conn(host), t, "Disc.D")
        b = self.srv.board
        b.meta[b.path("Disc.D.top")][2] = 0x0B                      # locked
        out = os.path.join(self.tmp.name, "o")
        rd.getdir(rd.Conn(host), "Disc.D", out)
        self.assertIn("B\ttop", open(os.path.join(out, ".rdattrs")).read())
        rd.putdir(rd.Conn(host), out, "Disc.E")
        self.assertEqual(b.meta[b.path("Disc.E.top")][2], 0x0B)

    def test_a_name_with_a_space_is_skipped_and_reported(self):
        host = self.make(True)
        t = os.path.join(self.tmp.name, "s")
        os.makedirs(t)
        open(os.path.join(t, "good"), "wb").write(b"1")
        open(os.path.join(t, "bad name"), "wb").write(b"2")
        with self.assertRaises(rd.Fail):
            rd.putdir(rd.Conn(host), t, "Disc.S")
        self.assertTrue(os.path.exists(self.srv.board.path("Disc.S.good")))


class Key(unittest.TestCase):
    """*RemoteDebug Key (Doc.Plans.Security 3.12): rd answers the challenge
    from RD_KEY_FILE, and a wrong key is refused."""

    def run_with(self, machine_key, file_key):
        srv = Server(True)
        self.addCleanup(srv.close)
        srv.board.key = machine_key
        tmp = tempfile.mkdtemp()
        kf = os.path.join(tmp, "rd.key")
        open(kf, "w").write(file_key.hex() + "\n")
        old = os.environ.get("RD_KEY_FILE")
        os.environ["RD_KEY_FILE"] = kf
        try:
            src = os.path.join(tmp, "f")
            open(src, "wb").write(b"key test")
            rd.put(rd.Conn(srv.host), src, "Disc.K", "FFD")
        finally:
            if old is None:
                del os.environ["RD_KEY_FILE"]
            else:
                os.environ["RD_KEY_FILE"] = old

    def test_right_key(self):
        k = os.urandom(32)
        self.run_with(k, k)

    def test_wrong_key(self):
        with self.assertRaises(rd.Fail):
            self.run_with(os.urandom(32), os.urandom(32))


class Single(unittest.TestCase):
    def test_put_get_and_old_module(self):
        for new in (True, False):
            srv = Server(new)
            self.addCleanup(srv.close)
            tmp = tempfile.mkdtemp()
            src = os.path.join(tmp, "f")
            data = os.urandom(3 << 20)
            open(src, "wb").write(data)
            rd.put(rd.Conn(srv.host), src, "Disc.F", "FFD")
            back = os.path.join(tmp, "g")
            rd.get(rd.Conn(srv.host), "Disc.F", back)
            self.assertEqual(open(back, "rb").read(), data)

    def test_get_goes_on_after_a_drop(self):
        srv = Server(True)
        self.addCleanup(srv.close)
        tmp = tempfile.mkdtemp()
        data = os.urandom(2 << 20)
        open(srv.board.path("Disc.F"), "wb").write(data)
        srv.board.meta[srv.board.path("Disc.F")] = [0xFFFFFD00, 0, 3]
        srv.board.drop_after = 700000
        back = os.path.join(tmp, "g")
        rd.retrying(srv.host, lambda c: rd.get(c, "Disc.F", back))
        self.assertEqual(open(back, "rb").read(), data)
        self.assertIn("GETR", srv.board.log)

    def test_old_rd_requests_still_work_on_the_new_module(self):
        srv = Server(True)
        self.addCleanup(srv.close)
        c = rd.Conn(srv.host)                   # no HELLO: what the old rd sends
        c.request("PUT Disc.X FFD 3")
        c.send(b"abc")
        self.assertEqual(c.result(), "OK %08X" % zlib.crc32(b"abc"))
        c.request("STAT Disc.X")
        r = c.result().split()
        self.assertEqual((int(r[1]), int(r[2]), r[3]), (1, 3, "FFD"))   # old rd reads three


if __name__ == "__main__":
    unittest.main()
