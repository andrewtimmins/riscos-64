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
"""Host tests for Windows programs' desktop side (Doc.Plans.WindowsSubsystem
8): shell links, icons to sprites, $.Apps.Windows applications from shortcuts
(winapps sync, made and removed), and !AppStore's Windows catalogue.

  python3 -I test_win.py [download dir]

Everything is made here (a PE with an icon resource, .lnk files as Windows
and Wine write them); with a download dir holding putty/putty.exe,
7zip/7z2606-arm64.exe and npp/npp.portable.arm64.zip (the catalogue's
files), their icons and checksums are checked too.  Nothing is run.
"""
import hashlib
import importlib.util
import os
import shutil
import struct
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.realpath(__file__))
BIN = os.path.join(HERE, "..", "bin")
STORE = os.path.join(HERE, "..", "..", "AppStore")
sys.path.insert(0, BIN)
sys.path.insert(0, STORE)
import winappcore as core  # noqa: E402
import winstore  # noqa: E402

DL = sys.argv.pop(1) if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else None


def load_winapps():
    spec = importlib.util.spec_from_loader("winapps", loader=None)
    mod = importlib.util.module_from_spec(spec)
    mod.__dict__["__file__"] = os.path.join(BIN, "winapps")
    exec(open(os.path.join(BIN, "winapps")).read(), mod.__dict__)
    return mod


# ---- things made for the tests ------------------------------------------------

def dib_icon(w, colour):
    """A 32 bpp DIB icon image, w square, one colour, a transparent corner."""
    hdr = struct.pack("<IiiHHIIiiII", 40, w, 2 * w, 1, 32, 0, 0, 0, 0, 0, 0)
    px = bytearray()
    for y in range(w):                     # bottom row first
        for x in range(w):
            a = 0 if (x < 4 and y >= w - 4) else 255      # the top left corner
            px += bytes((colour[2], colour[1], colour[0], a))
    mask = bytes(((w + 31) // 32) * 4 * w)
    return hdr + bytes(px) + mask


def png_icon(w, colour):
    raw = b"".join(b"\0" + bytes(colour + (255,)) * w for _ in range(w))
    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, w, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def make_pe(images, machine=0xAA64, subsystem=2):
    """A minimal PE32+ image with one RT_GROUP_ICON (id 1) of images (a list
    of (width, bytes)), each an RT_ICON from id 1, in a .rsrc section."""
    # Resource tree: root -> types (3, 14) -> names -> one language each.
    leaves, data = [], b""
    blobs = [b for _, b in images]
    grp = struct.pack("<HHH", 0, 1, len(images))
    for i, (w, b) in enumerate(images):
        grp += struct.pack("<BBBBHHIH", w % 256, w % 256, 0, 0, 1, 32, len(b), i + 1)
    # Layout inside the section (RVA 0x1000): directories, then data entries, then data.
    def directory(entries):
        return struct.pack("<IIHHHH", 0, 0, 0, 0, 0, len(entries)), entries
    # Build as offsets; sizes are fixed so compute in two passes.
    n_icons = len(images)
    # root dir (16 + 2*8), type3 dir (16 + n*8), type14 dir (16 + 8),
    # each name has a lang dir (16 + 8): n_icons + 1 of them, data entries 16 each.
    off = 0
    root = off; off += 16 + 2 * 8
    t3 = off; off += 16 + n_icons * 8
    t14 = off; off += 16 + 8
    langs = []
    for _ in range(n_icons + 1):
        langs.append(off); off += 16 + 8
    entries = []
    for _ in range(n_icons + 1):
        entries.append(off); off += 16
    datas = []
    for b in blobs + [grp]:
        datas.append(off); off += (len(b) + 7) & ~7
    sec = bytearray(off)
    RVA = 0x1000
    def put_dir(at, items):
        struct.pack_into("<IIHHHH", sec, at, 0, 0, 0, 0, 0, len(items))
        for k, (name, target) in enumerate(items):
            struct.pack_into("<II", sec, at + 16 + 8 * k, name, target)
    put_dir(root, [(3, 0x80000000 | t3), (14, 0x80000000 | t14)])
    put_dir(t3, [(i + 1, 0x80000000 | langs[i]) for i in range(n_icons)])
    put_dir(t14, [(1, 0x80000000 | langs[n_icons])])
    for i in range(n_icons + 1):
        put_dir(langs[i], [(0x409, entries[i])])
        b = (blobs + [grp])[i]
        struct.pack_into("<IIII", sec, entries[i], RVA + datas[i], len(b), 0, 0)
        sec[datas[i]:datas[i] + len(b)] = b
    # Headers: DOS stub, PE header, optional header (PE32+, 240 bytes), one section.
    pe_off = 0x40
    opt_size = 240
    hdr = bytearray(0x400)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, pe_off)
    hdr[pe_off:pe_off + 4] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", hdr, pe_off + 4, machine, 1, 0, 0, 0, opt_size, 0x22)
    opt = pe_off + 24
    struct.pack_into("<H", hdr, opt, 0x20B)
    struct.pack_into("<H", hdr, opt + 68, subsystem)
    struct.pack_into("<I", hdr, opt + 108, 16)                      # NumberOfRvaAndSizes
    struct.pack_into("<II", hdr, opt + 112 + 2 * 8, RVA, len(sec))  # the resource directory
    s = opt + opt_size
    hdr[s:s + 8] = b".rsrc\0\0\0"
    struct.pack_into("<IIII", hdr, s + 8, len(sec), RVA, len(sec), 0x400)
    return bytes(hdr) + bytes(sec)


def make_lnk(target, args="", workdir="", icon="", name="", idlist_only=False):
    """A shell link as Windows and Wine write one: the ID list (drive and
    file items with their long names), LinkInfo with the local path (unless
    idlist_only), and Unicode strings."""
    flags = 0x1 | 0x80
    body = b""
    # ID list: root (My Computer), "C:\", then each part as a file item
    # with a BEEF0004 extension holding the long name.
    items = [b"\x1f\x50" + bytes(16)]
    drive, rest = target.split(":\\", 1)
    items.append(b"\x2f" + (drive + ":\\").encode("latin-1") + bytes(20))
    for part in rest.split("\\"):
        short = part[:8].upper().encode("latin-1") + b"\0"
        if len(short) % 2:
            short += b"\0"
        long_ = part.encode("utf-16-le") + b"\0\0"
        ext = struct.pack("<HHI", 0, 3, 0xBEEF0004) + bytes(8) + struct.pack("<HH", 0, 0) + long_ + b"\0\0"
        ext = struct.pack("<H", len(ext)) + ext[2:]
        item = b"\x32\x00" + bytes(4) + bytes(4) + struct.pack("<H", 0) + short + ext
        items.append(item)
    idl = b"".join(struct.pack("<H", len(i) + 2) + i for i in items) + b"\0\0"
    body += struct.pack("<H", len(idl)) + idl
    if not idlist_only:
        flags |= 0x2
        path = target.encode("latin-1") + b"\0"
        vol = struct.pack("<IIII", 16, 3, 0x1234, 16) + b"\0"
        hsize = 0x1C
        vol_off = hsize
        base_off = vol_off + len(vol)
        suffix_off = base_off + len(path)
        li = struct.pack("<IIIIIII", 0, hsize, 1, vol_off, base_off, 0, suffix_off) + vol + path + b"\0"
        li = struct.pack("<I", len(li)) + li[4:]
        body += li
    for flag, s in ((0x4, name), (0x10, workdir), (0x20, args), (0x40, icon)):
        if s:
            flags |= flag
            body += struct.pack("<H", len(s)) + s.encode("utf-16-le")
    head = struct.pack("<I", 0x4C) + core.LNK_CLSID + struct.pack("<II", flags, 0x20) + bytes(24) + \
        struct.pack("<I", 0) + struct.pack("<i", 0) + struct.pack("<I", 1) + bytes(12)
    assert len(head) == 0x4C
    return head + body + bytes(4)


def sprite_names(path):
    d = open(path, "rb").read()
    n, first, _free = struct.unpack_from("<III", d, 0)
    p, names = first - 4, []
    for _ in range(n):
        nx = struct.unpack_from("<I", d, p)[0]
        names.append(d[p + 4:p + 16].split(b"\0")[0].decode())
        p += nx
    return names


# ---- the tests --------------------------------------------------------------------

class Lnk(unittest.TestCase):
    def test_linkinfo(self):
        f = core.read_lnk(make_lnk("C:\\Program Files\\Foo Bar\\foo.exe", "-x 1",
                                   "C:\\Program Files\\Foo Bar", "C:\\Program Files\\Foo Bar\\foo.ico",
                                   "Foo, the program"))
        self.assertEqual(f["target"], "C:\\Program Files\\Foo Bar\\foo.exe")
        self.assertEqual(f["arguments"], "-x 1")
        self.assertEqual(f["workdir"], "C:\\Program Files\\Foo Bar")
        self.assertEqual(f["icon"], "C:\\Program Files\\Foo Bar\\foo.ico")
        self.assertEqual(f["description"], "Foo, the program")

    def test_idlist_only(self):
        f = core.read_lnk(make_lnk("C:\\Program Files\\Notepad++\\notepad++.exe", idlist_only=True))
        self.assertEqual(f["target"], "C:\\Program Files\\Notepad++\\notepad++.exe")

    def test_not_a_link(self):
        with self.assertRaises(ValueError):
            core.read_lnk(b"MZ" + bytes(100))


class Icons(unittest.TestCase):
    def test_dib_and_choice(self):
        pe = make_pe([(16, dib_icon(16, (255, 0, 0))), (32, dib_icon(32, (0, 255, 0))),
                      (96, dib_icon(96, (0, 0, 255)))])
        self.assertEqual(core.pe_info(pe), (0xAA64, 2))
        w, h, rows = core.pe_icon(pe)
        self.assertEqual((w, h), (96, 96))                 # smallest at least 68
        self.assertEqual(rows[50][50], (0, 0, 255, 255))
        self.assertEqual(rows[0][0][3], 0)                  # the transparent corner (top left)
        self.assertEqual(rows[95][0][3], 255)

    def test_png(self):
        pe = make_pe([(48, png_icon(48, (10, 20, 30)))])
        w, h, rows = core.pe_icon(pe)
        self.assertEqual((w, rows[0][0]), (48, (10, 20, 30, 255)))

    def test_ico_and_sprites(self):
        blob = dib_icon(32, (200, 100, 0))
        ico = struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHII", 32, 32, 0, 0, 1, 32, len(blob), 22) + blob
        img = core.ico_icon(ico)
        self.assertEqual(img[0], 32)
        with tempfile.TemporaryDirectory() as d:
            self.assertTrue(core.sprites(d, "NotepadPP", img))
            self.assertEqual(sprite_names(os.path.join(d, "!Sprites11,ff9")), ["!notepadpp", "sm!notepadpp"])
            self.assertEqual(sprite_names(os.path.join(d, "!Sprites,ff9")), ["!notepadpp", "sm!notepadpp"])

    @unittest.skipUnless(DL, "no download directory")
    def test_real_programs(self):
        for f, size in (("putty/putty.exe", 48), ("7zip/7z2606-arm64.exe", 32)):
            data = open(os.path.join(DL, f), "rb").read()
            self.assertEqual(core.pe_info(data)[0], 0xAA64)
            self.assertEqual(core.pe_icon(data)[0], size)


class Names(unittest.TestCase):
    def test_app_name(self):
        self.assertEqual(core.app_name("Notepad++"), "Notepad++")
        self.assertEqual(core.app_name("7-Zip File Manager"), "7-ZipFileManager")
        self.assertEqual(core.app_name("PuTTY (64-bit)"), "PuTTY64-bit")
        self.assertEqual(core.app_name("..."), "WinApp")

    def test_env(self):
        self.assertEqual(core.expand_env("%ProgramFiles%\\X\\x.exe", "andy"), "C:\\Program Files\\X\\x.exe")
        self.assertEqual(core.expand_env("%APPDATA%\\y", "andy"), "C:\\users\\andy\\AppData\\Roaming\\y")

    def test_win_to_posix(self):
        with tempfile.TemporaryDirectory() as p:
            os.makedirs(os.path.join(p, "drive_c", "Program Files", "Foo"))
            open(os.path.join(p, "drive_c", "Program Files", "Foo", "Foo.EXE"), "w").close()
            os.makedirs(os.path.join(p, "dosdevices"))
            os.makedirs(os.path.join(p, "elsewhere", "Docs"))
            os.symlink(os.path.join(p, "elsewhere"), os.path.join(p, "dosdevices", "d:"))
            self.assertEqual(core.win_to_posix("c:\\program files\\foo\\foo.exe", p),
                             os.path.join(p, "drive_c", "Program Files", "Foo", "Foo.EXE"))
            self.assertTrue(core.win_to_posix("D:\\docs", p).endswith("elsewhere/Docs"))
            self.assertIsNone(core.win_to_posix("C:\\nothing\\x.exe", p))
            self.assertIsNone(core.win_to_posix("relative\\x.exe", p))


class Sync(unittest.TestCase):
    """winapps sync: an installer's shortcut makes $.Apps.Windows.!App, its
    uninstaller's removal of shortcut and program removes it."""

    def setUp(self):
        self.t = tempfile.mkdtemp()
        self.prefix = os.path.join(self.t, "home", ".wine")
        self.appswin = os.path.join(self.t, "Apps", "Windows")
        os.makedirs(self.prefix)
        open(os.path.join(self.prefix, "system.reg"), "w").close()
        os.environ.update(WINEPREFIX=self.prefix, WIN_APPSWIN=self.appswin, HOME=os.path.join(self.t, "home"))
        self.wa = load_winapps()
        self.user = self.wa.USER
        self.exe = os.path.join(self.prefix, "drive_c", "Program Files", "Foo", "foo.exe")
        os.makedirs(os.path.dirname(self.exe))
        open(self.exe, "wb").write(make_pe([(32, dib_icon(32, (0, 128, 255)))]))
        self.menu = self.wa.menus(self.prefix, self.user)[0]
        os.makedirs(os.path.join(self.menu, "Foo"))
        open(os.path.join(self.menu, "Foo", "Foo Editor.lnk"), "wb").write(
            make_lnk("C:\\Program Files\\Foo\\foo.exe", "--new", "C:\\Program Files\\Foo"))
        open(os.path.join(self.menu, "Foo", "Uninstall Foo.lnk"), "wb").write(
            make_lnk("C:\\Program Files\\Foo\\uninst.exe"))
        open(os.path.join(self.menu, "Foo", "Read me.lnk"), "wb").write(
            make_lnk("C:\\Program Files\\Foo\\readme.txt"))
        self.setup = os.path.join(self.t, "Downloads", "foo-setup.exe")
        os.makedirs(os.path.dirname(self.setup))
        open(self.setup, "wb").write(b"MZ installer")

    def tearDown(self):
        shutil.rmtree(self.t, ignore_errors=True)

    def test_made_and_removed(self):
        self.assertEqual(self.wa.cmd_sync(self.setup), 0)
        apps = sorted(os.listdir(self.appswin))
        self.assertEqual(apps, ["!FooEditor"])
        d = os.path.join(self.appswin, "!FooEditor")
        info = core.read_winapp(d)
        self.assertEqual(info["Target"], "C:\\Program Files\\Foo\\foo.exe")
        self.assertEqual(info["Arguments"], "--new")
        self.assertEqual(info["Owner"], self.user)
        self.assertEqual(info["Installer"], "Setup/foo-setup.exe")
        self.assertTrue(os.path.exists(os.path.join(d, "Setup", "foo-setup.exe,fd9")))
        for f in ("!Run,feb", "!Boot,feb", "!Help,fff", "!Sprites,ff9", "!Sprites22,ff9", "!Sprites11,ff9",
                  "bin/winapp"):
            self.assertTrue(os.path.exists(os.path.join(d, f)), f)
        self.assertIn("winapps run", open(os.path.join(d, "bin", "winapp")).read())
        self.assertEqual(sprite_names(os.path.join(d, "!Sprites22,ff9"))[0], "!fooeditor")
        # Again: nothing new, nothing gone.
        self.wa.cmd_sync(None)
        self.assertEqual(os.listdir(self.appswin), ["!FooEditor"])
        # The uninstaller: shortcut gone but program still there: kept.
        os.remove(os.path.join(self.menu, "Foo", "Foo Editor.lnk"))
        self.wa.cmd_sync(None)
        self.assertEqual(os.listdir(self.appswin), ["!FooEditor"])
        # Shortcut and program gone (state forgot the shortcut above, so
        # put it back and take both away).
        open(os.path.join(self.menu, "Foo", "Foo Editor.lnk"), "wb").write(
            make_lnk("C:\\Program Files\\Foo\\foo.exe"))
        self.wa.cmd_sync(None)
        os.remove(os.path.join(self.menu, "Foo", "Foo Editor.lnk"))
        os.remove(self.exe)
        self.wa.cmd_sync(None)
        self.assertEqual(os.listdir(self.appswin), [])

    def test_appswin_targets_skipped(self):
        open(os.path.join(self.menu, "Foo", "7-Zip.lnk"), "wb").write(
            make_lnk("Z:\\ADFS\\HardDisc\\Apps\\Windows\\!7Zip\\prog\\7zFM.exe"))
        self.wa.cmd_sync(None)
        self.assertEqual(sorted(os.listdir(self.appswin)), ["!FooEditor"])

    def test_someone_elses_name_left(self):
        os.makedirs(os.path.join(self.appswin, "!FooEditor"))
        self.wa.cmd_sync(None)
        self.assertFalse(os.path.exists(os.path.join(self.appswin, "!FooEditor", "WinApp")))
        self.assertTrue(os.path.exists(os.path.join(self.appswin, "!FooEditor2", "WinApp")))


class Catalogue(unittest.TestCase):
    def test_entries(self):
        cat = winstore.catalogue()
        self.assertEqual(sorted(cat), ["7zip", "notepadpp", "putty"])
        for e in cat.values():
            self.assertTrue(e["url"].startswith("https://"))
            self.assertEqual(len(e["sha256"]), 64)
            self.assertTrue(e["licence"])
            self.assertEqual(e["category"], "Windows")
        self.assertEqual(cat["7zip"]["kind"], "setup")
        self.assertIn("{dir}", cat["7zip"]["arguments"])
        self.assertEqual(cat["notepadpp"]["program"], "notepad++.exe")

    def test_bad_lines(self):
        with tempfile.NamedTemporaryFile("w", delete=False) as f:
            f.write("x\t1\tWindows\t1\ts\t1\tftp\thttps://a/b\t%s\tx.exe\tX\tMIT\t\th\n" % ("0" * 64))
        with self.assertRaises(ValueError):
            winstore.catalogue(f.name)
        os.remove(f.name)

    def test_windows_name(self):
        self.assertEqual(winstore.windows_name("/ADFS/HardDisc/Apps/Windows/!7Zip/prog"),
                         "Z:\\ADFS\\HardDisc\\Apps\\Windows\\!7Zip\\prog")

    @unittest.skipUnless(DL, "no download directory")
    def test_checksums(self):
        cat = winstore.catalogue()
        for k, f in (("putty", "putty/putty.exe"), ("7zip", "7zip/7z2606-arm64.exe"),
                     ("notepadpp", "npp/npp.portable.arm64.zip")):
            h = hashlib.sha256(open(os.path.join(DL, f), "rb").read()).hexdigest()
            self.assertEqual(h, cat[k]["sha256"], k)

    @unittest.skipUnless(DL, "no download directory")
    def test_portable_layout(self):
        """The zip laid out as on the machine (no fetch: the file given),
        doLocalConf.xml left out, the program typed."""
        e = winstore.catalogue()["notepadpp"]
        with tempfile.TemporaryDirectory() as d:
            winstore.lay_out(e, os.path.join(DL, "npp/npp.portable.arm64.zip"), d)
            self.assertTrue(os.path.exists(os.path.join(d, "notepad++.exe,fd9")))
            self.assertFalse(os.path.exists(os.path.join(d, "doLocalConf.xml")))
            app = core.make_app(d, e["name"], core.icon_of(os.path.join(d, "notepad++.exe,fd9")),
                                {"Source": "portable", "Program": e["program"]})
            self.assertIn('winrun -f "$A/prog/notepad++.exe"', open(os.path.join(app, "bin", "winapp")).read())


class WinRun(unittest.TestCase):
    """bin/winrun as *WinRun runs it from a double-click: the RISC OS name
    the Filer gives (%*0) turned into the POSIX name Wine gets, with "/"
    for "." in a leaf and spaces kept.  Wine is a stand-in that writes its
    arguments down."""

    def run_winrun(self, *args):
        import subprocess
        t = tempfile.mkdtemp()
        try:
            w = os.path.join(t, "win")
            shutil.copytree(BIN, os.path.join(w, "bin"))
            out = os.path.join(t, "args")
            with open(os.path.join(w, "bin", "wine"), "w") as f:
                f.write("#!/bin/sh\nfor a in \"$@\"; do printf '%%s\\n' \"$a\"; done > '%s'\n" % out)
            os.chmod(os.path.join(w, "bin", "wine"), 0o755)
            os.remove(os.path.join(w, "bin", "winapps"))
            prefix = os.path.join(t, "prefix")
            os.makedirs(prefix)
            open(os.path.join(prefix, "system.reg"), "w").close()
            env = dict(os.environ, WINEPREFIX=prefix, HOME=t)
            subprocess.run(["sh", os.path.join(w, "bin", "winrun")] + list(args), env=env, check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            with open(out) as f:
                return f.read().splitlines()
        finally:
            shutil.rmtree(t, ignore_errors=True)

    def test_msi_from_the_filer(self):
        self.assertEqual(self.run_winrun("-msi", "ADFS::HardDisc.$.Home.andy.Downloads.putty-arm64-0/85-installer/msi"),
                         ["msiexec", "/i", "/ADFS/HardDisc/Home/andy/Downloads/putty-arm64-0.85-installer.msi"])

    def test_exe_with_arguments(self):
        self.assertEqual(self.run_winrun("ADFS::HardDisc.$.Home.andy.Downloads.7z2606-arm64/exe", "/S"),
                         ["/ADFS/HardDisc/Home/andy/Downloads/7z2606-arm64.exe", "/S"])

    def test_space_in_a_name(self):
        self.assertEqual(self.run_winrun("ADFS::HardDisc.$.My Files.setup/exe"),
                         ["/ADFS/HardDisc/My Files/setup.exe"])


if __name__ == "__main__":
    unittest.main(verbosity=1)
