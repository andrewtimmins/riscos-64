# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""Host tests for Debian package files (Doc.Plans.DebFiles): mkdebapp's
debfile (the ar archive, control.tar and data.tar in each compression,
the control fields, architecture and damage refusals, Debian version order,
dependencies against an archive), and !AppStore's inspect and installdeb.

  python3 -I test_deb.py [download dir]

The packages are made here.  With a download dir holding Debian 13's
galculator_2.1.4-2_arm64.deb, hello_2.10-5_arm64.deb and
hello_2.10-5_amd64.deb (deb.debian.org's pool), those are read too, and,
when the ports cache has Debian's index, galculator is made into an
application from the file and installed into a scratch Apps.Linux.  Nothing
from a package is run.
"""
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import unittest

HERE = os.path.dirname(os.path.realpath(__file__))
STORE = os.path.join(HERE, "..")
MK = os.path.join(HERE, "..", "..", "mkdebapp")
sys.path.insert(0, MK)
import debfile  # noqa: E402

DL = sys.argv.pop(1) if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else None
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "..", "Tools", "build"))
import r64home  # noqa: E402
CACHE = os.environ.get("MKDEBAPP_CACHE") or os.path.join(r64home.ports_cache(), "debian-trixie-arm64")

CONTROL = """Package: tinyapp
Version: 1:2.0~rc1-3
Architecture: arm64
Maintainer: Nobody <nobody@example.org>
Installed-Size: 42
Depends: libc6 (>= 2.38), libgtk-3-0t64 | libgtk-3-0, libfoo2 (>= 1.5)
Section: utils
Description: a tiny test application
 It does nothing at all.
 .
 Really nothing.
"""


def tar_bytes(files, comp):
    """A tar of {name: bytes} (a name ending / a directory), compressed."""
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w") as t:
        for name, data in files.items():
            ti = tarfile.TarInfo("./" + name.rstrip("/"))
            if name.endswith("/"):
                ti.type = tarfile.DIRTYPE
                ti.mode = 0o755
                t.addfile(ti)
            else:
                ti.size = len(data)
                ti.mode = 0o644
                t.addfile(ti, io.BytesIO(data))
    b = raw.getvalue()
    if comp == "gz":
        import gzip
        return gzip.compress(b)
    if comp == "xz":
        import lzma
        return lzma.compress(b)
    if comp == "bz2":
        import bz2
        return bz2.compress(b)
    if comp == "zst":
        from compression import zstd
        return zstd.compress(b)
    return b


def ar_bytes(members):
    out = b"!<arch>\n"
    for name, data in members:
        h = "%-16s%-12d%-6d%-6d%-8s%-10d`\n" % (name, int(time.time()), 0, 0, "100644", len(data))
        out += h.encode() + data + (b"\n" if len(data) & 1 else b"")
    return out


def make_deb(path, control=CONTROL, ccomp="xz", dcomp="xz", desktop=True, scripts=("postinst",),
             members=None):
    cfiles = {"control": control.encode()}
    for s in scripts:
        cfiles[s] = b"#!/bin/sh\nexit 0\n"
    dfiles = {"usr/": b"", "usr/bin/": b"", "usr/bin/tinyapp": b"\x7fELF not really"}
    if desktop:
        dfiles["usr/share/applications/tinyapp.desktop"] = b"[Desktop Entry]\nType=Application\nExec=tinyapp\n"
    cname = "control.tar" + ("." + ccomp if ccomp else "")
    dname = "data.tar" + ("." + dcomp if dcomp else "")
    ms = members or [("debian-binary", b"2.0\n"), (cname, tar_bytes(cfiles, ccomp)), (dname, tar_bytes(dfiles, dcomp))]
    with open(path, "wb") as f:
        f.write(ar_bytes(ms))
    return path


def have_zstd():
    try:
        from compression import zstd  # noqa: F401
        return True
    except ImportError:
        return False


class FakeArchive:
    """The parts of debcore.Archive that debfile uses."""

    def __init__(self):
        self.pk = {"libfoo2": {"Package": "libfoo2", "Version": "1.6-1", "Size": "1000", "Installed-Size": "5"},
                   "libold1": {"Package": "libold1", "Version": "0.9-1"},
                   "libgtk-3-0t64": {"Package": "libgtk-3-0t64", "Version": "3.24.49-3"},
                   "tinyapp": {"Package": "tinyapp", "Version": "1:1.0-1", "SHA256": "0" * 64}}
        self.base = {}
        self.prov = {"libgtk-3-0": ["libgtk-3-0t64"], "virtual-thing": ["libfoo2"]}


class T(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(prefix="test_deb-")

    def tearDown(self):
        shutil.rmtree(self.d, ignore_errors=True)

    def p(self, name):
        return os.path.join(self.d, name)

    # ---- reading ----------------------------------------------------------

    def test_compressions(self):
        combos = [("gz", "gz"), ("xz", "xz"), ("gz", "xz"), ("", ""), ("xz", "bz2")]
        for cc, dc in combos:
            info = debfile.read(make_deb(self.p("a.deb"), ccomp=cc, dcomp=dc))
            self.assertEqual((info["package"], info["version"], info["arch"]), ("tinyapp", "1:2.0~rc1-3", "arm64"))
            self.assertEqual(info["summary"], "a tiny test application")
            self.assertEqual(info["description"], "It does nothing at all.\n\nReally nothing.")
            self.assertEqual(info["desktop"], ["tinyapp.desktop"])
            self.assertEqual(info["scripts"], ["postinst"])
            self.assertEqual(info["installed_kb"], 42)
            self.assertEqual(info["size"], os.path.getsize(self.p("a.deb")))

    def test_zstd(self):
        if have_zstd():
            info = debfile.read(make_deb(self.p("z.deb"), ccomp="zst", dcomp="zst"))
            self.assertEqual(info["package"], "tinyapp")
        else:
            # Without Python's zstd (the host's 3.12; maybe the machine's),
            # a plain refusal naming Zstandard, never a traceback.
            members = [("debian-binary", b"2.0\n"), ("control.tar.zst", b"\x28\xb5\x2f\xfd junk"),
                       ("data.tar.zst", b"\x28\xb5\x2f\xfd junk")]
            with self.assertRaisesRegex(debfile.DebError, "Zstandard"):
                debfile.read(make_deb(self.p("z.deb"), members=members))

    def test_no_desktop_entry(self):
        info = debfile.read(make_deb(self.p("c.deb"), desktop=False, scripts=()))
        self.assertEqual(info["desktop"], [])
        self.assertEqual(info["scripts"], [])

    def test_architecture(self):
        info = debfile.read(make_deb(self.p("x.deb"), control=CONTROL.replace("arm64", "amd64")))
        self.assertIn("64-bit PCs (amd64)", debfile.check_arch(info))
        self.assertIn("arm64", debfile.check_arch(info))
        info = debfile.read(make_deb(self.p("x.deb"), control=CONTROL.replace("arm64", "armhf")))
        self.assertIn("32-bit Arm", debfile.check_arch(info))
        for ok in ("arm64", "all"):
            info = debfile.read(make_deb(self.p("x.deb"), control=CONTROL.replace("arm64", ok)))
            self.assertIsNone(debfile.check_arch(info))

    def test_malformed(self):
        def refused(data, pattern):
            with open(self.p("m.deb"), "wb") as f:
                f.write(data)
            with self.assertRaisesRegex(debfile.DebError, pattern):
                debfile.read(self.p("m.deb"))
        good = open(make_deb(self.p("g.deb")), "rb").read()
        refused(b"PK\x03\x04 a zip file", "not a Debian package")
        refused(b"", "not a Debian package")
        refused(good[:len(good) // 2], "cut short")
        refused(good[:70], "cut short|damaged")
        refused(ar_bytes([("control.tar.xz", b"x")]), "no debian-binary")
        refused(ar_bytes([("debian-binary", b"3.0\n")]), "format 3.0")
        refused(ar_bytes([("debian-binary", b"2.0\n"), ("data.tar.xz", tar_bytes({"a": b"1"}, "xz"))]),
                "incomplete.*control.tar")
        refused(ar_bytes([("debian-binary", b"2.0\n"), ("control.tar.xz", b"not xz at all"),
                          ("data.tar.xz", tar_bytes({"a": b"1"}, "xz"))]), "control part is damaged")
        refused(ar_bytes([("debian-binary", b"2.0\n"), ("control.tar.gz", tar_bytes({"md5sums": b""}, "gz")),
                          ("data.tar.xz", tar_bytes({"a": b"1"}, "xz"))]), "no control file")
        refused(ar_bytes([("debian-binary", b"2.0\n"), ("control.tar.xz", tar_bytes({"control": CONTROL.encode()}, "xz")),
                          ("data.tar.lz", b"??")]), "does not know")
        # A data part damaged half way.
        d = tar_bytes({"usr/bin/x": os.urandom(50000)}, "xz")
        refused(ar_bytes([("debian-binary", b"2.0\n"), ("control.tar.xz", tar_bytes({"control": CONTROL.encode()}, "xz")),
                          ("data.tar.xz", d[:len(d) // 2])]), "damaged or cut short")
        for bad, why in (("Version: 1\nArchitecture: arm64\n", "no Package"),
                         ("Package: x\nArchitecture: arm64\n", "no Version"),
                         ("Package: x\nVersion: 1\n", "no Architecture"),
                         (" leading continuation\n", "malformed"),
                         ("Package x\n", "malformed"),
                         ("Package: Not_A_Name\nVersion: 1\nArchitecture: all\n", "not a Debian package name")):
            with self.assertRaisesRegex(debfile.DebError, why):
                debfile.read(make_deb(self.p("f.deb"), control=bad))
        with self.assertRaisesRegex(debfile.DebError, "cannot be read"):
            debfile.read(self.p("absent.deb"))

    # ---- versions and dependencies ---------------------------------------

    def test_versions(self):
        less = [("1.0", "1.1"), ("1.0~rc1", "1.0"), ("1.0", "1:0.1"), ("2.10-5", "2.10-10"), ("1.0-1", "1.0+b1-1"),
                ("1.0", "1.0-0.1"), ("1.2a", "1.2b"), ("1.0~~", "1.0~"), ("0.9", "0.10"), ("3.24.49-3", "3.24.49-3+deb13u1"),
                ("1.0", "1.0a"), ("1:2.0~rc1-3", "1:2.0-1")]
        for a, b in less:
            self.assertLess(debfile.compare(a, b), 0, (a, b))
            self.assertGreater(debfile.compare(b, a), 0, (b, a))
        for a, b in (("1.0", "1.0"), ("0:1.0", "1.0"), ("1.00", "1.0"), ("1.0-1", "1.0-01")):
            self.assertEqual(debfile.compare(a, b), 0, (a, b))
        self.assertTrue(debfile.satisfies("2.41-12", ">=", "2.38"))
        self.assertFalse(debfile.satisfies("1.4", ">=", "1.5"))
        self.assertTrue(debfile.satisfies("1.4", "<<", "1.5"))
        self.assertFalse(debfile.satisfies("1.5", ">>", "1.5"))
        self.assertTrue(debfile.satisfies("1.5", "=", "1.5"))

    def test_depends(self):
        d = debfile.depends("libc6 (>= 2.38), libgtk-3-0t64 | libgtk-3-0, perl:any, foo [amd64] <!nocheck>, bar (<<3)")
        self.assertEqual(d, [[("libc6", ">=", "2.38")], [("libgtk-3-0t64", "", ""), ("libgtk-3-0", "", "")],
                             [("perl", "", "")], [("foo", "", "")], [("bar", "<<", "3")]])
        self.assertEqual(debfile.depends(""), [])
        with self.assertRaises(debfile.DebError):
            debfile.depends("Bad Name (>= 1)")

    def test_needs(self):
        ar = FakeArchive()
        info = debfile.read(make_deb(self.p("n.deb")))
        stop = {"libc6"}
        st = {t: (s, d) for t, s, d in debfile.needs(ar, info, stop, ["debconf"])}
        self.assertEqual(st["libc6 (>= 2.38)"][0], "ours")
        self.assertEqual(st["libgtk-3-0t64 | libgtk-3-0"], ("debian", "from Debian 13, 3.24.49-3"))
        self.assertEqual(st["libfoo2 (>= 1.5)"][0], "debian")
        # Too old, absent, virtual with a version, skipped, provided.
        info["fields"]["Depends"] = ("libold1 (>= 1.0), libnone, virtual-thing (>= 2), debconf | debconf-2.0, "
                                     "libgtk-3-0")
        st = {t: (s, d) for t, s, d in debfile.needs(ar, info, {"libgtk-3-0t64"}, ["debconf.*"])}
        self.assertEqual(st["libold1 (>= 1.0)"], ("missing", "Debian 13 has libold1 0.9-1"))
        self.assertEqual(st["libnone"], ("missing", "libnone is not in Debian 13"))
        self.assertEqual(st["virtual-thing (>= 2)"][0], "missing")
        self.assertEqual(st["debconf | debconf-2.0"][0], "skip")
        self.assertEqual(st["libgtk-3-0"][0], "ours")

    def test_add_to_archive(self):
        import debcore
        ar = FakeArchive()
        path = make_deb(self.p("t.deb"), control=CONTROL + "")
        info = debfile.read(path)
        name = debfile.add_to_archive(ar, info, path)
        self.assertEqual(name, "tinyapp")
        self.assertEqual(ar.pk["tinyapp"]["Version"], "1:2.0~rc1-3")       # the file's, over Debian's
        self.assertEqual(ar.pk["tinyapp"]["SHA256"], info["sha256"])
        self.assertEqual(ar.local["tinyapp"], path)
        # Archive.deb gives the person's file, never a download.
        self.assertEqual(debcore.Archive.deb(ar, "tinyapp"), path)

    # ---- Debian's own files ----------------------------------------------

    @unittest.skipUnless(DL, "no download dir")
    def test_real_debs(self):
        g = debfile.read(os.path.join(DL, "galculator_2.1.4-2_arm64.deb"))
        self.assertEqual((g["package"], g["version"], g["arch"]), ("galculator", "2.1.4-2", "arm64"))
        self.assertEqual(g["desktop"], ["galculator.desktop"])
        self.assertEqual(g["sha256"], "0a5ecb26fe229b05a7236f722ce4306a77330f966488723c8080924c9491f009")
        h = debfile.read(os.path.join(DL, "hello_2.10-5_arm64.deb"))
        self.assertEqual(h["desktop"], [])
        a = debfile.read(os.path.join(DL, "hello_2.10-5_amd64.deb"))
        self.assertIn("amd64", debfile.check_arch(a))

    # ---- appstore.py -------------------------------------------------------

    def worker(self, *args, admin=None):
        """appstore.py in a scratch Apps.Linux; admin True or False stands in
        for the account's groups (administrator())."""
        env = dict(os.environ, APPSTORE_DATA=self.p("data"), APPSTORE_APPS=self.p("apps"),
                   APPSTORE_SHARED=self.p("shared"), MKDEBAPP_CACHE=CACHE, HOME=self.p("home"),
                   APPSTORE_CACHE=self.p("cache"))
        env.pop("APPSTORE_USERDATA", None)
        env.pop("APPSTORE_SCOPE", None)
        code = ("import sys; sys.path.insert(0, %r); sys.argv = ['appstore'] + %r; import appstore; "
                "%sappstore.main()" % (STORE, list(args),
                                       "" if admin is None else "appstore.administrator = lambda: %r; " % admin))
        r = subprocess.run([sys.executable, "-I", "-c", code], capture_output=True, text=True, env=env)
        return r.returncode, r.stdout

    def test_installed_list_checked(self):
        """An installed list from another machine names only what is here
        (12/12/2026: a Pi 5 with the Pinebook's list claimed Chromium)."""
        os.makedirs(self.p("data"), exist_ok=True)
        os.makedirs(self.p("apps/!Here"), exist_ok=True)
        db = {"apps": {"Here": {"package": "here", "version": "1", "dir": "/ADFS/HardDisc/Apps/Linux/!Here"},
                       "Chromium": {"package": "chromium", "version": "130",
                                    "dir": "/ADFS/HardDisc/Apps/Linux/!Chromium"}},
              "libs": {}}
        json.dump(db, open(self.p("data/installed.json"), "w"))
        rc, out = self.worker("installed")
        self.assertEqual(rc, 0, out)
        self.assertIn("INSTALLED\tHere\there\t1", out)
        self.assertNotIn("Chromium", out)
        self.assertNotIn("Chromium", open(self.p("data/installed")).read())

    def test_404_refreshes_index_once(self):
        """A package file gone from the mirror: the index fetched again once,
        and the file the new index names fetched instead."""
        import urllib.error
        import debcore
        calls = []

        class A(debcore.Archive):
            def __init__(self, refresh=False):
                calls.append(refresh)
                v = "2" if refresh else "1"
                self.pk = {"x": {"Filename": "pool/x_%s.deb" % v, "Version": v, "SHA256": "", "Size": "1"}}
                self.base = {"x": "http://mirror"}

        fetched = []

        def fetch(url, dest):
            fetched.append(url)
            if url.endswith("x_1.deb"):
                raise urllib.error.HTTPError(url, 404, "Not Found", None, None)
            open(dest, "wb").write(b"deb")

        old = (debcore.fetch, debcore.sha256, debcore.CACHE)
        debcore.fetch, debcore.CACHE = fetch, self.p("")
        debcore.sha256 = lambda p: ""
        try:
            path = A().deb("x")
        finally:
            debcore.fetch, debcore.sha256, debcore.CACHE = old
        self.assertEqual(calls, [False, True])
        self.assertEqual(fetched, ["http://mirror/pool/x_1.deb", "http://mirror/pool/x_2.deb"])
        self.assertTrue(path.endswith("x_2.deb"))

    def test_worker_refusals(self):
        rc, out = self.worker("inspect", make_deb(self.p("x.deb"), control=CONTROL.replace("arm64", "amd64")))
        self.assertEqual(rc, 1)
        self.assertIn("ERROR This package is for 64-bit PCs (amd64)", out)
        rc, out = self.worker("inspect", make_deb(self.p("y.deb"), desktop=False))
        self.assertIn("ERROR tinyapp 1:2.0~rc1-3 has no desktop application", out)
        with open(self.p("z.deb"), "wb") as f:
            f.write(b"<html>404 Not Found</html>")
        rc, out = self.worker("inspect", self.p("z.deb"))
        self.assertIn("ERROR This file is not a Debian package", out)
        rc, out = self.worker("inspect", self.p("missing.deb"))
        self.assertIn("ERROR there is no file", out)

    @unittest.skipUnless(DL and os.path.exists(os.path.join(CACHE, "index", "packages.pickle")),
                         "no download dir or no Debian index in the ports cache")
    def test_worker_galculator(self):
        deb = os.path.join(DL, "galculator_2.1.4-2_arm64.deb")
        rc, out = self.worker("inspect", deb)
        self.assertEqual(rc, 0, out)
        lines = out.splitlines()
        self.assertIn("DEB\tgalculator\t2.1.4-2\tarm64\t156548\t1498\tscientific calculator", "\n".join(lines))
        self.assertIn("DEBMATCH\tyes", lines)
        self.assertIn("DEP\tlibgtk-3-0t64 (>= 3.3.16)\tours\tprovided by RiscOS-64", lines)
        self.assertTrue(any(l.startswith("NEED\t0\t0\t") for l in lines), out)
        self.assertTrue(any(l.startswith("ADMIN\t") for l in lines))
        rc, out = self.worker("inspect", deb, admin=False)
        self.assertIn("ADMIN\tno", out.splitlines())
        # For everyone: an administrator only (CardImage 2.6).
        rc, out = self.worker("installdeb", deb, "--everyone", admin=False)
        self.assertIn("ERROR installing for everyone needs an administrator", out)
        # For oneself: no administrator, into the home, its record the person's.
        rc, out = self.worker("installdeb", deb, admin=False)
        self.assertEqual(rc, 0, out)
        self.assertTrue(os.path.isdir(self.p("home/Apps/Linux/!Galculator/bin")))
        mine = json.load(open(self.p("home/.local/share/appstore/installed.json")))
        self.assertIn("Galculator", mine["apps"])
        self.assertFalse(os.path.exists(self.p("data/installed.json")) and
                         "Galculator" in json.load(open(self.p("data/installed.json")))["apps"])
        rc, out = self.worker("remove", "Galculator", admin=False)
        self.assertEqual(rc, 0, out)
        self.assertFalse(os.path.exists(self.p("home/Apps/Linux/!Galculator")))
        os.makedirs(self.p("apps"))
        rc, out = self.worker("installdeb", deb, "--everyone", admin=True)
        self.assertEqual(rc, 0, out)
        self.assertTrue(os.path.isdir(self.p("apps/!Galculator/bin")))
        db = json.load(open(self.p("data/installed.json")))
        self.assertEqual(db["apps"]["Galculator"]["source"], "file")
        self.assertTrue(os.path.exists(deb), "the person's file was deleted")
        inst = open(self.p("data/installed")).read().split("\n")[0].split("\t")
        self.assertEqual(inst, ["Galculator", "galculator", "2.1.4-2", "file", "scientific calculator",
                                self.p("apps/!Galculator")])
        # Again: the same application, replaced.
        rc, out = self.worker("installdeb", deb, "--everyone", admin=True)
        self.assertEqual(rc, 0, out)
        self.assertEqual(sorted(os.listdir(self.p("apps"))), ["!Galculator"])
        rc, out = self.worker("updates", admin=True)
        self.assertNotIn("UPDATE\tGalculator", out)
        # Someone else may not remove what is everyone's.
        rc, out = self.worker("remove", "Galculator", admin=False)
        self.assertIn("only an administrator can remove it", out)


if __name__ == "__main__":
    unittest.main()
