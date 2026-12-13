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
"""winappcore: $.Apps.Windows applications from Windows programs (Doc.Plans.
WindowsSubsystem 3.3 and 8), in Python alone, so the same code runs on the
host (mkwinapp) and on the machine (bin/winapps, !AppStore's winstore),
which has Python 3 but no PIL:

  pe_info        a PE file's machine and subsystem
  pe_icon        a program's (or DLL's) icon, RT_GROUP_ICON by index, as RGBA
  ico_icon       the same from an .ico file
  read_lnk       a shell link (.lnk, MS-SHLLINK): target, arguments, working
                 directory, icon location, description
  win_to_posix   C:\\a\\b in a prefix as its POSIX name (case-insensitive,
                 as Windows names are)
  app_name       a shortcut's name as a RISC OS application name
  make_app       $.Apps.Windows.!App: !Run, !Boot, !Help, the !Sprites files,
                 bin/winapp and WinApp (what it runs and for whom)

An image is (width, height, [row of (r, g, b, a)]), as purepy has them.
Files are written with ",xxx" names carrying their RISC OS type, as
mkdebapp's are; on the machine bin/rostool types them (tar and Python's
file calls do not: WindowsSubsystem finding 13).
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.realpath(__file__))
for _d in (HERE, os.path.join(HERE, "..", "..", "mkdebapp")):
    if os.path.exists(os.path.join(_d, "purepy.py")):
        sys.path.insert(0, _d)
        break
import purepy  # noqa: E402

ARM64, ARM64EC, AMD64, I386 = 0xAA64, 0xA641, 0x8664, 0x014C
RT_ICON, RT_GROUP_ICON = 3, 14


# ---- PE files -----------------------------------------------------------------

def _pe(data):
    if data[:2] != b"MZ":
        raise ValueError("not an MZ file")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE file")
    return pe


def pe_info(data):
    """(machine, subsystem) of a PE image."""
    pe = _pe(data)
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    subsystem = struct.unpack_from("<H", data, pe + 24 + 68)[0]
    return machine, subsystem


def _sections(data):
    pe = _pe(data)
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    optsize = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    ddir = opt + (112 if magic == 0x20B else 96)
    res_rva = struct.unpack_from("<I", data, ddir + 2 * 8)[0]
    secs = []
    s = opt + optsize
    for i in range(nsec):
        vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, s + 40 * i + 8)
        secs.append((va, max(vsize, rawsize), raw))
    return secs, res_rva


def _rva(secs, rva):
    for va, size, raw in secs:
        if va <= rva < va + size:
            return rva - va + raw
    raise ValueError("rva %x outside the sections" % rva)


def pe_resources(data):
    """{type: [(name, bytes)]} in the resource directory's own order (named
    entries first, then by id, as Windows counts an icon index), the first
    language of each.  A name is an int (an id) or a str."""
    secs, res_rva = _sections(data)
    if not res_rva:
        return {}
    base = _rva(secs, res_rva)

    def name_of(n):
        if n & 0x80000000:
            o = base + (n & 0x7FFFFFFF)
            ln = struct.unpack_from("<H", data, o)[0]
            return data[o + 2:o + 2 + 2 * ln].decode("utf-16-le", "replace")
        return n

    def entries(off):
        n = sum(struct.unpack_from("<HH", data, base + off + 12))
        for i in range(n):
            yield struct.unpack_from("<II", data, base + off + 16 + 8 * i)

    out = {}
    for typ, t in entries(0):
        if not t & 0x80000000:
            continue
        lst = out.setdefault(name_of(typ), [])
        for name, n in entries(t & 0x7FFFFFFF):
            if not n & 0x80000000:
                continue
            for _lang, leaf in entries(n & 0x7FFFFFFF):
                if leaf & 0x80000000:
                    continue
                rva, size = struct.unpack_from("<II", data, base + leaf)
                o = _rva(secs, rva)
                lst.append((name_of(name), data[o:o + size]))
                break
    return out


# ---- icon images ----------------------------------------------------------------

def dib_decode(blob):
    """An icon image that is a DIB (BITMAPINFOHEADER, the colour bitmap then
    the 1 bpp AND mask, both bottom row first) as an RGBA image."""
    hsize, w, h2, _planes, bpp = struct.unpack_from("<IiiHH", blob, 0)
    clrused = struct.unpack_from("<I", blob, 32)[0] if hsize >= 36 else 0
    h = abs(h2) // 2
    p = hsize
    pal = []
    if bpp <= 8:
        n = clrused or (1 << bpp)
        for i in range(n):
            b, g, r, _ = blob[p + 4 * i:p + 4 * i + 4]
            pal.append((r, g, b))
        p += 4 * n
    stride = ((w * bpp + 31) // 32) * 4
    mstride = ((w + 31) // 32) * 4
    xor, mask = p, p + stride * h
    rows = []
    has_alpha = bpp == 32 and any(blob[xor + y * stride + 4 * x + 3]
                                  for y in range(h) for x in range(w))
    for y in range(h - 1, -1, -1):
        row = []
        line = xor + y * stride
        mline = mask + y * mstride
        for x in range(w):
            if bpp == 32:
                b, g, r, a = blob[line + 4 * x:line + 4 * x + 4]
                c = (r, g, b)
            elif bpp == 24:
                b, g, r = blob[line + 3 * x:line + 3 * x + 3]
                c, a = (r, g, b), 255
            elif bpp in (1, 4, 8):
                bit = x * bpp
                v = (blob[line + bit // 8] >> (8 - bpp - bit % 8)) & ((1 << bpp) - 1)
                c, a = (pal[v] if v < len(pal) else (0, 0, 0)), 255
            else:
                raise ValueError("a %d bpp icon image" % bpp)
            if not has_alpha:
                masked = mline + x // 8 < len(blob) and blob[mline + x // 8] >> (7 - x % 8) & 1
                a = 0 if masked else 255
            row.append(c + (a,))
        rows.append(row)
    return w, h, rows


def icon_decode(blob):
    """An icon image, PNG or DIB, as RGBA."""
    if blob[:8] == b"\x89PNG\r\n\x1a\n":
        return purepy.png_decode(blob)
    return dib_decode(blob)


def choose(entries):
    """Of [(width, bpp, key)], the image to make sprites from: the smallest
    at least 68 pixels across (the 180 dpi sprite's size: less to scale in
    Python), else the largest; the most colours of those."""
    big = [e for e in entries if e[0] >= 68]
    if big:
        w = min(e[0] for e in big)
    else:
        w = max(e[0] for e in entries)
    return max((e for e in entries if e[0] == w), key=lambda e: e[1])


def pe_icon(data, index=0):
    """A PE file's icon as RGBA, or None: its RT_GROUP_ICON at index (a
    shortcut's icon index: from 0 the nth group, negative the group whose
    id is -index)."""
    res = pe_resources(data)
    groups = res.get(RT_GROUP_ICON, [])
    icons = dict(res.get(RT_ICON, []))
    if not groups:
        return None
    grp = None
    if index < 0:
        grp = next((g for n, g in groups if n == -index), None)
    elif index < len(groups):
        grp = groups[index][1]
    if grp is None:
        grp = groups[0][1]
    count = struct.unpack_from("<H", grp, 4)[0]
    found = []
    for i in range(count):
        w, _h, _cc, _r, _planes, bpp, _size, ident = struct.unpack_from("<BBBBHHIH", grp, 6 + 14 * i)
        if ident in icons:
            found.append((w or 256, bpp, ident))
    if not found:
        return None
    return icon_decode(icons[choose(found)[2]])


def ico_icon(data):
    """An .ico file's best image as RGBA, or None."""
    if data[:4] != b"\0\0\1\0":
        return None
    count = struct.unpack_from("<H", data, 4)[0]
    found = []
    for i in range(count):
        w, _h, _cc, _r, _planes, bpp, size, off = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        found.append((w or 256, bpp, (off, size)))
    if not found:
        return None
    off, size = choose(found)[2]
    return icon_decode(data[off:off + size])


def icon_of(path, index=0):
    """The icon of a program, DLL or .ico file, or None."""
    try:
        with open(path, "rb") as fh:
            data = fh.read()
        if data[:4] == b"\0\0\1\0":
            return ico_icon(data)
        return pe_icon(data, index)
    except (OSError, ValueError, struct.error, IndexError, KeyError):
        return None


# ---- shell links ----------------------------------------------------------------

LNK_CLSID = bytes.fromhex("0114020000000000c000000000000046")
HasLinkTargetIDList, HasLinkInfo, HasName, HasRelativePath = 1, 2, 4, 8
HasWorkingDir, HasArguments, HasIconLocation, IsUnicode = 16, 32, 64, 128


def _idlist_path(data, p, end):
    """A target's path from its ID list, when there is no LinkInfo: the drive
    item ("C:\\") and the file items' long names (BEEF0004 extension) or
    short names."""
    parts = []
    while p + 2 <= end:
        size = struct.unpack_from("<H", data, p)[0]
        if size < 2:
            break
        item = data[p + 2:p + size]
        p += size
        if not item:
            continue
        kind = item[0] & 0x70
        if item[0] == 0x1F:                     # the root (My Computer)
            continue
        if kind == 0x20:                        # a drive: "C:\"
            parts = [item[1:].split(b"\0")[0].decode("latin-1").rstrip("\\")]
        elif kind == 0x30:                      # a file or directory
            short = item[12:].split(b"\0")[0]
            name = short.decode("latin-1")
            ext = 12 + len(short) + 1
            ext += ext & 1
            # The BEEF0004 extension block, if any, holds the long name.
            for q in range(ext, len(item) - 8):
                if item[q + 4:q + 8] == b"\x04\x00\xef\xbe":
                    bsize, version = struct.unpack_from("<HH", item, q)
                    off = q + {7: 0x26, 8: 0x2A}.get(version, 0x14 if version < 7 else 0x2E)
                    if version >= 3 and off < q + bsize:
                        raw = item[off:q + bsize]
                        n = raw.find(b"\0\0")
                        while n >= 0 and n % 2:
                            n = raw.find(b"\0\0", n + 1)
                        if n > 0:
                            name = raw[:n].decode("utf-16-le", "replace")
                    break
            parts.append(name)
    return "\\".join(parts) if parts else ""


def read_lnk(data):
    """A shell link's fields, as a dict: target (a Windows path, or ""),
    arguments, workdir, icon, icon_index, description, relative."""
    if len(data) < 0x4C or struct.unpack_from("<I", data, 0)[0] != 0x4C or data[4:20] != LNK_CLSID:
        raise ValueError("not a shell link")
    flags = struct.unpack_from("<I", data, 20)[0]
    icon_index = struct.unpack_from("<i", data, 56)[0]
    p = 0x4C
    out = {"target": "", "arguments": "", "workdir": "", "icon": "", "icon_index": icon_index,
           "description": "", "relative": ""}
    if flags & HasLinkTargetIDList:
        size = struct.unpack_from("<H", data, p)[0]
        out["target"] = _idlist_path(data, p + 2, p + 2 + size)
        p += 2 + size
    if flags & HasLinkInfo:
        size, hsize, liflags, _vol, base, _net, suffix = struct.unpack_from("<IIIIIII", data, p)
        if liflags & 1:
            def cstr(o, wide=False):
                if wide:
                    e = o
                    while data[e:e + 2] != b"\0\0":
                        e += 2
                    return data[o:e].decode("utf-16-le", "replace")
                return data[o:data.index(b"\0", o)].decode("latin-1")
            path = cstr(p + base)
            tail = cstr(p + suffix) if suffix else ""
            if hsize >= 0x24:
                ubase, usuffix = struct.unpack_from("<II", data, p + 28)
                if ubase:
                    path = cstr(p + ubase, True)
                if usuffix:
                    tail = cstr(p + usuffix, True)
            if path:
                out["target"] = path + tail
        p += size
    wide = bool(flags & IsUnicode)
    for flag, key in ((HasName, "description"), (HasRelativePath, "relative"),
                      (HasWorkingDir, "workdir"), (HasArguments, "arguments"),
                      (HasIconLocation, "icon")):
        if flags & flag:
            n = struct.unpack_from("<H", data, p)[0]
            p += 2
            if wide:
                out[key] = data[p:p + 2 * n].decode("utf-16-le", "replace")
                p += 2 * n
            else:
                out[key] = data[p:p + n].decode("latin-1")
                p += n
    # Extra data: the environment-variable target and icon blocks, used
    # only when nothing better was found.
    while p + 8 <= len(data):
        size, sig = struct.unpack_from("<II", data, p)
        if size < 4:
            break
        if sig in (0xA0000001, 0xA0000007) and size >= 0x314:
            text = data[p + 0x10C:p + 0x314].decode("utf-16-le", "replace").split("\0")[0]
            if sig == 0xA0000001 and not out["target"]:
                out["target"] = text
            elif sig == 0xA0000007 and not out["icon"]:
                out["icon"] = text
        p += size
    return out


# ---- names ------------------------------------------------------------------------

def expand_env(path, user):
    """The environment variables a link may hold, as Wine's prefix has them."""
    env = {"SYSTEMDRIVE": "C:", "SYSTEMROOT": "C:\\windows", "WINDIR": "C:\\windows",
           "PROGRAMFILES": "C:\\Program Files", "PROGRAMFILES(X86)": "C:\\Program Files (x86)",
           "PROGRAMW6432": "C:\\Program Files", "COMMONPROGRAMFILES": "C:\\Program Files\\Common Files",
           "PROGRAMDATA": "C:\\ProgramData", "ALLUSERSPROFILE": "C:\\ProgramData",
           "USERPROFILE": "C:\\users\\" + user, "APPDATA": "C:\\users\\%s\\AppData\\Roaming" % user,
           "LOCALAPPDATA": "C:\\users\\%s\\AppData\\Local" % user}
    return re.sub(r"%([^%]+)%", lambda m: env.get(m.group(1).upper(), m.group(0)), path)


def _find(directory, name):
    """name in directory regardless of case, or None."""
    p = os.path.join(directory, name)
    if os.path.exists(p):
        return p
    try:
        low = name.lower()
        for n in os.listdir(directory):
            if n.lower() == low:
                return os.path.join(directory, n)
    except OSError:
        pass
    return None


def win_to_posix(path, prefix):
    """A Windows path's file in a prefix (drive letters through dosdevices,
    as Wine finds them), each name matched without regard to case; None if
    it is not there."""
    path = path.replace("/", "\\")
    m = re.match(r"^([A-Za-z]):\\?(.*)$", path)
    if not m:
        return None
    drive, rest = m.group(1).lower(), m.group(2)
    if drive == "c":
        cur = os.path.join(prefix, "drive_c")
    else:
        cur = os.path.realpath(os.path.join(prefix, "dosdevices", drive + ":"))
    if not os.path.isdir(cur):
        return None
    for part in [x for x in rest.split("\\") if x]:
        nxt = _find(cur, part)
        if nxt is None:
            return None
        cur = nxt
    return cur


def app_name(text):
    """A shortcut's name as an application name: letters, digits, "+", "-"
    and "_" kept, words run together with capitals (Notepad++, 7-ZipFM)."""
    words = re.split(r"[^A-Za-z0-9+\-_]+", text)
    name = "".join(w[:1].upper() + w[1:] for w in words if w)
    return name[:40] or "WinApp"


# ---- the application ------------------------------------------------------------

def write(path, text, mode=0o644):
    with open(path, "w", encoding="latin-1", errors="replace") as f:
        f.write(text)
    os.chmod(path, mode)


def read_winapp(app_dir):
    """An application's WinApp file as a dict ({} if there is none)."""
    out = {}
    try:
        with open(os.path.join(app_dir, "WinApp"), encoding="utf-8") as fh:
            lines = fh.readlines()
        for line in lines:
            if "=" in line and not line.startswith("#"):
                k, v = line.rstrip("\n").split("=", 1)
                out[k.strip()] = v
    except OSError:
        pass
    return out


def write_winapp(app_dir, info):
    with open(os.path.join(app_dir, "WinApp"), "w", encoding="utf-8") as f:
        f.write("# What this application runs (Doc.Plans.WindowsSubsystem 8.4)\n")
        for k in sorted(info):
            f.write("%s=%s\n" % (k, str(info[k]).replace("\n", " ")))


def sprites(app_dir, name, image):
    """The application's three !Sprites files from its icon (an RGBA image),
    else from !Win's own application sprite picture; and its three
    !SpritesP files, Paper's family for the Modern theme (purepy.
    paper_sprites, as a Linux program's: the icon on Paper's light tile,
    32 bits a pixel with alpha, at the three screen sizes), which the
    application's !Boot gives the Filer while Wimp$Theme is Modern
    (paper_boot_line)."""
    sprite = ("!" + name).lower()
    ok = False
    if image is not None:
        try:
            purepy.sprites_image(sprite, image, app_dir)
            ok = True
        except (ValueError, IndexError, ZeroDivisionError):
            pass
    fallback = os.path.join(HERE, "..", "Resources", "winapp.png")
    if not ok and os.path.exists(fallback):
        purepy.sprites(sprite, fallback, app_dir)
    try:
        if ok:
            purepy.paper_sprites(sprite, image, app_dir)
        elif os.path.exists(fallback):
            purepy.paper_sprites(sprite, purepy.png_read(fallback), app_dir)
    except (ValueError, IndexError, ZeroDivisionError):
        pass
    return ok


def boot_text(app, name):
    """An application's !Boot: its sprites (Paper's in Modern) and !Win."""
    return ("| %s.!Boot\n"
            "Set %s$Dir <Obey$Dir>\n"
            "%s\n"
            "If \"<Win$Dir>\" = \"\" Then IfThere Boot:Resources.!Win Then /Boot:Resources.!Win.!Boot\n"
            "If \"<UnixGUI$Dir>\" = \"\" Then IfThere Boot:Resources.!UnixGUI Then /Boot:Resources.!UnixGUI.!Boot\n"
            % (app, name, purepy.paper_boot_line()))


def program_of(app_dir, info, prefix, user):
    """The program an application runs, as a POSIX path, or None: its own
    copy (portable) or the one in the person's prefix (installed)."""
    if info.get("Source") == "portable" and info.get("Program"):
        p = os.path.join(app_dir, "prog", info["Program"])
        for cand in (p, p + ",fd9", p + ",fd8"):
            if os.path.isfile(cand):
                return cand
        return None
    if info.get("Target"):
        return win_to_posix(expand_env(info["Target"], user), prefix)
    return None


def refresh_icons(app_dir, prefix, user):
    """An application's sprites made again from its program's icon (with
    Paper's), and its !Boot with the line that picks them.  False if the
    application has no WinApp or its program cannot be found (its
    sprites are then left as they are)."""
    info = read_winapp(app_dir) or {}
    exe = program_of(app_dir, info, prefix, user) if info else None
    if exe is None and os.path.isdir(os.path.join(app_dir, "prog")):
        # An application mkwinapp made before WinApp (27/11/2026): the
        # program in its prog directory.
        for leaf in sorted(os.listdir(os.path.join(app_dir, "prog"))):
            if leaf.lower().split(",")[0].endswith(".exe"):
                exe = os.path.join(app_dir, "prog", leaf)
                break
    if not exe:
        return False
    name = os.path.basename(app_dir.rstrip("/"))[1:]
    sprites(app_dir, name, icon_of(exe, 0))
    write(os.path.join(app_dir, "!Boot,feb"), boot_text("!" + name, name))
    return True


def make_app(out_dir, name, image, info, help_text=""):
    """$.Apps.Windows.!<name> in out_dir (which must exist): the sprites from
    image, WinApp from info, and
      portable (info["Source"] == "portable"): the program is in !App.prog,
        info["Program"] its leaf name there; bin/winapp runs it;
      installed: the program is in each person's own prefix at
        info["Target"]; bin/winapp asks bin/winapps to find it (and to run
        the kept installer, !App.Setup, for a person who lacks it).
    Returns the application's directory.  Files carry ",xxx" types."""
    app = "!" + name
    d = os.path.join(out_dir, app)
    os.makedirs(os.path.join(d, "bin"), exist_ok=True)
    sprites(d, name, image)
    write_winapp(d, info)
    if info.get("Source") == "portable":
        body = ('exec /opt/win/bin/winrun -f "$A/prog/%s" "$@"\n' % info["Program"])
        what = "%s, in this application" % info["Program"]
    else:
        body = 'exec /opt/win/bin/winapps run "$A" "$@"\n'
        what = "installed in each person's own Windows setup (%s)" % info.get("Target", "")
    write(os.path.join(d, "bin", "winapp"),
          "#!/bin/sh\n"
          "# %s: a Windows program, %s, under !Win's Wine\n"
          "# (Doc.Plans.WindowsSubsystem 8.4).\n"
          "A=${0%%/bin/*}\n%s" % (app, what, body), 0o755)
    # *WimpTask takes its command line as it is: an alias's expansion is
    # GSTrans'd, so <App$Dir> reaches the launcher expanded (mkwinapp).
    write(os.path.join(d, "!Run,feb"),
          "| %s.!Run: a Windows program under !Win's Wine on the WaylandServer,\n"
          "| through !UnixGUI's launcher.\n"
          "/<Obey$Dir>.!Boot\n"
          "If \"<Win$Dir>\" = \"\" Then Error 0 %s needs !Win in !Boot.Resources\n"
          "Set Alias$%s_Start WimpTask Sh /opt/unixgui/launch <%s$Dir> %s winapp %%%%*0\n"
          "%s_Start %%*0\n"
          "Unset Alias$%s_Start\n" % (app, name, name, name, name, name, name))
    write(os.path.join(d, "!Boot,feb"), boot_text(app, name))
    write(os.path.join(d, "!Help,fff"),
          "%s\n\n%s\n\nA Windows program, run unchanged by Wine (!Boot.Resources.!Win)\n"
          "on the WaylandServer: %s.  Its settings are in your own\n"
          "Windows setup ($HOME/.wine), not in this application.\n" % (name, help_text, what))
    return d
