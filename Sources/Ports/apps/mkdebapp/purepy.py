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
"""purepy: what debcore needs from host tools, in Python alone, so the same
code runs on the machine (!AppStore), which has Python 3 but no dpkg-deb,
readelf, gpgv or PIL:

  deb_extract    a .deb's data unpacked, and its file list (ar + tar.xz/gz)
  elf_dynamic    an ELF file's SONAME and NEEDED entries
  pgp_verify     an InRelease's OpenPGP signature checked against a keyring
                 (RSA, SHA-256/512, RFC 4880 v4 signatures)
  dearmor        an ASCII-armoured key block as binary packets
  png_read       a PNG as RGBA rows (8-bit, any colour type, not interlaced);
                 png_decode the same from bytes
  sprites        a PNG as the three !Sprites files (png2sprite.py's layout,
                 Sources.Ports.apps.png2sprite); sprites_image the same from
                 RGBA rows
"""
import base64
import hashlib
import io
import os
import struct
import tarfile
import zlib


# ---- .deb -------------------------------------------------------------------

def deb_members(path):
    with open(path, "rb") as f:
        if f.read(8) != b"!<arch>\n":
            raise ValueError("%s is not a Debian package" % path)
        while True:
            h = f.read(60)
            if len(h) < 60:
                return
            name = h[:16].decode().strip().rstrip("/")
            size = int(h[48:58].decode().strip())
            data = f.read(size)
            if size & 1:
                f.read(1)
            yield name, data


def _open_tar(name, data):
    if name.endswith(".xz"):
        return tarfile.open(fileobj=io.BytesIO(data), mode="r:xz")
    if name.endswith(".gz"):
        return tarfile.open(fileobj=io.BytesIO(data), mode="r:gz")
    if name.endswith(".zst"):
        try:
            from compression import zstd  # Python 3.14
        except ImportError:
            raise ValueError("a zstd-compressed package and no zstd here")
        return tarfile.open(fileobj=io.BytesIO(zstd.decompress(data)), mode="r:")
    if name.endswith(".tar"):
        return tarfile.open(fileobj=io.BytesIO(data), mode="r:")
    raise ValueError("unknown member " + name)


# Links a filing system without them (FatFS) refused, kept to be made as
# copies once what they point at has been unpacked (it may come from a later
# package).  (dest, the link's text)
_deferred = []


def _copy_for_link(dest, linkname):
    """Make dest a copy of what the link linkname (relative to dest's folder,
    or absolute within the same root) points at; False if that is not there
    yet."""
    import shutil
    src = os.path.normpath(os.path.join(os.path.dirname(dest), linkname))
    if not os.path.exists(src):
        return False
    if os.path.isdir(src):
        shutil.copytree(src, dest, symlinks=False, dirs_exist_ok=True)
    else:
        shutil.copy2(src, dest)
    return True


def _resolve_deferred():
    left = []
    for dest, link in _deferred:
        try:
            if not _copy_for_link(dest, link):
                left.append((dest, link))
        except OSError:
            left.append((dest, link))
    _deferred[:] = left


def deb_extract(path, root, tell=None):
    """Unpack the package's data into root; its file names (as dpkg -c gives
    them, without "./"), links included."""
    names = []
    for name, data in deb_members(path):
        if not name.startswith("data.tar"):
            continue
        with _open_tar(name, data) as t:
            for m in t.getmembers():
                n = m.name.lstrip("./")
                if not n:
                    continue
                dest = os.path.join(root, n)
                if m.isdir():
                    os.makedirs(dest, exist_ok=True)
                    continue
                names.append(n)
                if tell and len(names) % 50 == 1:
                    tell(n)
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                if os.path.lexists(dest) and not os.path.isdir(dest):
                    os.remove(dest)
                if m.issym():
                    try:
                        os.symlink(m.linkname, dest)
                    except OSError:
                        # No links here (FatFS, 14/12/2026): a copy instead.
                        if m.linkname.startswith("/"):
                            link = os.path.relpath(os.path.join(root, m.linkname.lstrip("/")),
                                                   os.path.dirname(dest))
                        else:
                            link = m.linkname
                        _deferred.append((dest, link))
                elif m.islnk():
                    src = os.path.join(root, m.linkname.lstrip("./"))
                    if os.path.exists(src):
                        with open(src, "rb") as s, open(dest, "wb") as d:
                            d.write(s.read())
                        os.chmod(dest, os.stat(src).st_mode & 0o777)
                elif m.isfile():
                    with t.extractfile(m) as s, open(dest, "wb") as d:
                        while True:
                            b = s.read(1 << 20)
                            if not b:
                                break
                            d.write(b)
                    os.chmod(dest, (m.mode & 0o777) | 0o600)
                    try:
                        os.utime(dest, (m.mtime, m.mtime))
                    except OSError:
                        pass
    _resolve_deferred()
    return names


def deb_control(path):
    for name, data in deb_members(path):
        if name.startswith("control.tar"):
            with _open_tar(name, data) as t:
                for m in t.getmembers():
                    if m.name.lstrip("./") == "control":
                        return t.extractfile(m).read().decode("utf-8", "replace")
    return ""


# ---- ELF --------------------------------------------------------------------

def elf_dynamic(path):
    """(soname, [needed], e_type) of a 64-bit little-endian ELF file, or None."""
    try:
        with open(path, "rb") as f:
            h = f.read(64)
            if len(h) < 64 or h[:4] != b"\x7fELF" or h[4] != 2 or h[5] != 1:
                return None
            e_type = struct.unpack_from("<H", h, 16)[0]
            phoff, = struct.unpack_from("<Q", h, 32)
            phentsize, phnum = struct.unpack_from("<HH", h, 54)
            f.seek(phoff)
            ph = f.read(phentsize * phnum)
            loads, dyn = [], None
            for i in range(phnum):
                p_type, _, p_offset, p_vaddr, _, p_filesz, _, _ = struct.unpack_from("<IIQQQQQQ", ph, i * phentsize)
                if p_type == 1:
                    loads.append((p_vaddr, p_offset, p_filesz))
                elif p_type == 2:
                    dyn = (p_offset, p_filesz)
            if not dyn:
                return None, [], e_type
            f.seek(dyn[0])
            d = f.read(dyn[1])
            ents, strtab, strsz = [], None, 0
            for i in range(0, len(d) - 15, 16):
                tag, val = struct.unpack_from("<qQ", d, i)
                if tag == 0:
                    break
                if tag == 5:
                    strtab = val
                elif tag == 10:
                    strsz = val
                ents.append((tag, val))
            off = None
            for va, fo, sz in loads:
                if strtab is not None and va <= strtab < va + sz:
                    off = fo + (strtab - va)
            if off is None:
                return None, [], e_type
            f.seek(off)
            s = f.read(strsz)

            def at(i):
                return s[i:s.index(b"\0", i)].decode("utf-8", "replace")
            so, need = None, []
            for tag, val in ents:
                if tag == 14:
                    so = at(val)
                elif tag == 1:
                    need.append(at(val))
            return so, need, e_type
    except (OSError, struct.error, ValueError):
        return None


# ---- OpenPGP ----------------------------------------------------------------

def dearmor(text):
    lines, inside = [], False
    for line in text.splitlines():
        if line.startswith("-----BEGIN PGP"):
            inside, lines = True, []
            continue
        if line.startswith("-----END PGP"):
            break
        if inside:
            lines.append(line)
    # The headers end at the first empty line; the CRC line starts "=".
    if "" in lines:
        lines = lines[lines.index("") + 1:]
    body = "".join(l for l in lines if not l.startswith("="))
    return base64.b64decode(body)


def dearmor_all(text):
    out, cur, inside = b"", [], False
    for line in text.splitlines():
        if line.startswith("-----BEGIN PGP"):
            inside, cur = True, [line]
        elif line.startswith("-----END PGP"):
            cur.append(line)
            out += dearmor("\n".join(cur))
            inside = False
        elif inside:
            cur.append(line)
    return out


def packets(data):
    i = 0
    while i < len(data):
        tag = data[i]
        if not tag & 0x80:
            raise ValueError("bad OpenPGP packet")
        if tag & 0x40:                      # new format
            t = tag & 0x3F
            l0 = data[i + 1]
            if l0 < 192:
                ln, i = l0, i + 2
            elif l0 < 224:
                ln, i = ((l0 - 192) << 8) + data[i + 2] + 192, i + 3
            elif l0 == 255:
                ln, i = struct.unpack_from(">I", data, i + 2)[0], i + 6
            else:
                raise ValueError("partial OpenPGP lengths are not handled")
        else:
            t = (tag >> 2) & 0x0F
            lt = tag & 3
            if lt == 0:
                ln, i = data[i + 1], i + 2
            elif lt == 1:
                ln, i = struct.unpack_from(">H", data, i + 1)[0], i + 3
            elif lt == 2:
                ln, i = struct.unpack_from(">I", data, i + 1)[0], i + 5
            else:
                ln, i = len(data) - i - 1, i + 1
        yield t, data[i:i + ln]
        i += ln


def _mpi(b, i):
    bits = struct.unpack_from(">H", b, i)[0]
    n = (bits + 7) // 8
    return int.from_bytes(b[i + 2:i + 2 + n], "big"), i + 2 + n


def rsa_keys(keyring):
    """{key id (8 bytes) and fingerprint (20 bytes): (n, e)} of the RSA
    keys and subkeys in a binary keyring."""
    keys = {}
    for t, body in packets(keyring):
        if t not in (6, 14) or body[0] != 4 or body[5] not in (1, 2, 3):
            continue
        n, i = _mpi(body, 6)
        e, _ = _mpi(body, i)
        fp = hashlib.sha1(b"\x99" + struct.pack(">H", len(body)) + body).digest()
        keys[fp] = keys[fp[-8:]] = (n, e)
    return keys


_DIGESTINFO = {8: (hashlib.sha256, bytes.fromhex("3031300d060960864801650304020105000420")),
               10: (hashlib.sha512, bytes.fromhex("3051300d060960864801650304020305000440")),
               9: (hashlib.sha384, bytes.fromhex("3041300d060960864801650304020205000430"))}


def _subpackets(b):
    i = 0
    while i < len(b):
        l0 = b[i]
        if l0 < 192:
            ln, i = l0, i + 1
        elif l0 < 255:
            ln, i = ((l0 - 192) << 8) + b[i + 1] + 192, i + 2
        else:
            ln, i = struct.unpack_from(">I", b, i + 1)[0], i + 5
        yield b[i] & 0x7F, b[i + 1:i + ln]
        i += ln


def clearsigned(text):
    """(the signed text as signed, the armoured signature) of a cleartext
    signed message."""
    head, _, rest = text.partition("-----BEGIN PGP SIGNED MESSAGE-----\n")
    hdrs, _, rest = rest.partition("\n\n")
    msg, _, sig = rest.partition("-----BEGIN PGP SIGNATURE-----")
    lines = msg.split("\n")
    if lines and lines[-1] == "":
        lines = lines[:-1]
    lines = [l[2:] if l.startswith("- ") else l for l in lines]
    return lines, "-----BEGIN PGP SIGNATURE-----" + sig


def pgp_verify(text, keyring):
    """Whether a cleartext-signed text (InRelease) has a good signature from
    a key in the binary keyring; returns (ok, signed text)."""
    lines, sig = clearsigned(text)
    canon = "\r\n".join(l.rstrip(" \t\r") for l in lines).encode("utf-8")
    keys = rsa_keys(keyring)
    good = False
    for t, body in packets(dearmor(sig)):
        if t != 2 or body[0] != 4:
            continue
        stype, palgo, halgo = body[1], body[2], body[3]
        if palgo not in (1, 3) or halgo not in _DIGESTINFO or stype != 1:
            continue
        hl = struct.unpack_from(">H", body, 4)[0]
        hashed = body[6:6 + hl]
        ul = struct.unpack_from(">H", body, 6 + hl)[0]
        unhashed = body[8 + hl:8 + hl + ul]
        i = 8 + hl + ul + 2
        s, _ = _mpi(body, i)
        issuers = []
        for st, sb in list(_subpackets(hashed)) + list(_subpackets(unhashed)):
            if st == 16:
                issuers.append(sb)
            elif st == 33:
                issuers.append(sb[1:])
        key = next((keys[k] for k in issuers if k in keys), None)
        if not key:
            continue
        hf, di = _DIGESTINFO[halgo]
        trailer = body[:6 + hl]
        h = hf(canon + trailer + b"\x04\xff" + struct.pack(">I", len(trailer))).digest()
        n, e = key
        k = (n.bit_length() + 7) // 8
        em = pow(s, e, n).to_bytes(k, "big")
        want = b"\x00\x01" + b"\xff" * (k - 3 - len(di) - len(h)) + b"\x00" + di + h
        if em == want:
            good = True
    return good, "\n".join(lines) + "\n"


# ---- PNG and sprites ----------------------------------------------------------

def png_read(path):
    """(width, height, [row of (r, g, b, a)]) of an 8-bit PNG."""
    return png_decode(open(path, "rb").read())


def png_decode(data):
    """png_read's answer for a PNG in memory."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    i, idat, plte, trns = 8, b"", None, None
    while i < len(data):
        ln, = struct.unpack_from(">I", data, i)
        typ = data[i + 4:i + 8]
        body = data[i + 8:i + 8 + ln]
        if typ == b"IHDR":
            w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
        elif typ == b"PLTE":
            plte = body
        elif typ == b"tRNS":
            trns = body
        elif typ == b"IDAT":
            idat += body
        i += 12 + ln
    if depth != 8 or inter:
        raise ValueError("only 8-bit, not interlaced PNGs")
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw = zlib.decompress(idat)
    stride = w * ch
    rows, prev, p = [], bytearray(stride), 0
    for _ in range(h):
        f = raw[p]
        line = bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride):
            a = line[x - ch] if x >= ch else 0
            b = prev[x]
            c = prev[x - ch] if x >= ch else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        prev = line
        row = []
        for x in range(w):
            q = line[x * ch:(x + 1) * ch]
            if ctype == 6:
                row.append(tuple(q))
            elif ctype == 2:
                row.append((q[0], q[1], q[2], 255))
            elif ctype == 0:
                row.append((q[0], q[0], q[0], 255))
            elif ctype == 4:
                row.append((q[0], q[0], q[0], q[1]))
            else:
                k = q[0]
                al = trns[k] if trns and k < len(trns) else 255
                row.append((plte[3 * k], plte[3 * k + 1], plte[3 * k + 2], al))
        rows.append(row)
    return w, h, rows


BACKGROUND = (0xDD, 0xDD, 0xDD)


def _resize(img, w, h):
    """Area average of the source onto w by h, colour premultiplied."""
    sw, sh, rows = img
    out = []
    for y in range(h):
        y0, y1 = y * sh // h, max(y * sh // h + 1, (y + 1) * sh // h)
        row = []
        for x in range(w):
            x0, x1 = x * sw // w, max(x * sw // w + 1, (x + 1) * sw // w)
            r = g = b = a = n = 0
            for yy in range(y0, y1):
                for xx in range(x0, x1):
                    pr, pg, pb, pa = rows[yy][xx]
                    r += pr * pa; g += pg * pa; b += pb * pa; a += pa; n += 1
            if a:
                row.append((r // a, g // a, b // a, a // n))
            else:
                row.append((0, 0, 0, 0))
        out.append(row)
    return out


def _quantise(pixels):
    """Median cut to at most 256 colours: (palette, index for each pixel)."""
    uniq = sorted(set(pixels))
    if len(uniq) <= 256:
        lut = {c: i for i, c in enumerate(uniq)}
        return uniq, [lut[p] for p in pixels]
    boxes = [uniq]
    while len(boxes) < 256:
        boxes.sort(key=len)
        b = boxes.pop()
        if len(b) < 2:
            boxes.append(b)
            break
        ch = max(range(3), key=lambda c: max(p[c] for p in b) - min(p[c] for p in b))
        b.sort(key=lambda p: p[ch])
        boxes += [b[:len(b) // 2], b[len(b) // 2:]]
    pal, lut = [], {}
    for i, b in enumerate(boxes):
        pal.append(tuple(sum(p[c] for p in b) // len(b) for c in range(3)))
        for p in b:
            lut[p] = i
    return pal, [lut[p] for p in pixels]


def _sprite(name, img, w, h, mode, new_format):
    px = _resize(img, w, h)
    flat, drawn = [], []
    for row in px:
        for r, g, b, a in row:
            flat.append(tuple((c * a + bg * (255 - a)) // 255 for c, bg in zip((r, g, b), BACKGROUND)))
            drawn.append(a >= 128)
    pal, idx = _quantise(flat)
    pal = list(pal) + [(0, 0, 0)] * (256 - len(pal))
    words = (w * 8 + 31) // 32
    last_bit = (w * 8 - 1) % 32
    image = bytearray()
    for y in range(h):
        row = bytearray(idx[y * w:(y + 1) * w])
        image += row + bytes(words * 4 - len(row))
    mask = bytearray()
    if new_format:
        mwords = (w + 31) // 32
        for y in range(h):
            bits = 0
            for x in range(w):
                if drawn[y * w + x]:
                    bits |= 1 << x
            mask += bits.to_bytes(mwords * 4, "little")
    else:
        for y in range(h):
            row = bytearray(0xFF if drawn[y * w + x] else 0 for x in range(w))
            mask += row + bytes(words * 4 - len(row))
    palette = bytearray()
    for r, g, b in pal:
        word = (b << 24) | (g << 16) | (r << 8)
        palette += struct.pack("<II", word, word)
    image_off = 44 + len(palette)
    mask_off = image_off + len(image)
    raw = name.encode("latin-1")[:12]
    return struct.pack("<I12sIIIIIII", mask_off + len(mask), raw.ljust(12, b"\0"), words - 1, h - 1,
                       0, last_bit, image_off, mask_off, mode) + palette + image + mask


def sprites(name, png, out):
    """!Sprites, !Sprites22 and !Sprites11 for an application from a PNG,
    as png2sprite.py makes them (names cut to 12 characters, "sm" + 10)."""
    sprites_image(name, png_read(png), out)


def sprites_image(name, img, out):
    """sprites' files from an image already decoded: (width, height,
    [row of (r, g, b, a)])."""
    if max(p[3] for row in img[2] for p in row) < 128:
        raise ValueError("the icon has nothing opaque in it")
    name = name.lower()[:12]
    small = "sm" + name[:10]
    dpi180 = (4 << 27) | (180 << 14) | (180 << 1) | 1
    files = {
        "!Sprites,ff9": [_sprite(name, img, 34, 17, 15, False), _sprite(small, img, 17, 9, 15, False)],
        "!Sprites22,ff9": [_sprite(name, img, 34, 34, 21, False), _sprite(small, img, 17, 17, 21, False)],
        "!Sprites11,ff9": [_sprite(name, img, 68, 68, dpi180, True), _sprite(small, img, 34, 34, dpi180, True)],
    }
    os.makedirs(out, exist_ok=True)
    for leaf, sp in files.items():
        body = b"".join(sp)
        with open(os.path.join(out, leaf), "wb") as f:
            f.write(struct.pack("<III", len(sp), 16, 16 + len(body)) + body)


# ---- Paper icons for the Modern theme ------------------------------------------

# A Linux program's icon among Paper's (Doc.Plans.ModernPolish 2, 06/12/2026,
# tpaudit): Paper's own tile where the theme has one for what the icon names
# (PAPER_ART, the freedesktop names for kinds of program, not any program's
# own artwork), otherwise the program's own icon on a light Paper tile, the
# shape and size of Themes.mkpaper's (tile(): a rounded square 4.5 to 43.5
# on the 48 grid, radius 10, a hairline edge), so every program on the icon
# bar and in the Filer is the same family.  32 bits a pixel with straight
# alpha, as the theme's layer is, so nothing is blended onto a grey that
# shows as a halo on the dark bar.  !SpritesP, !SpritesP22 and !SpritesP11,
# which the application's !Boot gives to *IconSprites while Wimp$Theme is
# Modern or ModernDark (paper_boot_line).

PAPER_ART = {
    # freedesktop icon name -> the Paper sprite in Themes.Modern's Icons
    "accessories-calculator": "!scicalc", "utilities-terminal": "!taskwin",
    "accessories-text-editor": "!edit", "accessories-character-map": "!chars",
    "help-browser": "!help", "preferences-desktop": "!configure",
    "system-file-manager": "ic_filer",
}

_PAPER_SETS = (("!SpritesP,ff9", 1, 2), ("!SpritesP22,ff9", 1, 1), ("!SpritesP11,ff9", 0, 0))


def _ro5_mode(xx, yy):
    """A RISC OS 5 mode word, 32 bits a pixel with alpha (Themes.mkpaper)."""
    return 0x78000001 | (6 << 20) | 0x8000 | (yy << 6) | (xx << 4)


def _sprite32(name, rows, mode):
    w, h = len(rows[0]), len(rows)
    data = bytearray()
    for row in rows:
        for r, g, b, a in row:
            data += struct.pack("<I", r | g << 8 | b << 16 | a << 24)
    return struct.pack("<I12sIIIIIII", 44 + len(data), name.encode("latin-1")[:12].ljust(12, b"\0"),
                       w - 1, h - 1, 0, 31, 44, 44, mode) + bytes(data)


def _rrect_cover(x, y, x0, y0, x1, y1, r):
    """Whether the point is inside the rounded rectangle."""
    if x < x0 or x > x1 or y < y0 or y > y1:
        return False
    cx = x0 + r if x < x0 + r else (x1 - r if x > x1 - r else x)
    cy = y0 + r if y < y0 + r else (y1 - r if y > y1 - r else y)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def _over(dst, src):
    """src (straight alpha) over dst (straight alpha)."""
    sr, sg, sb, sa = src
    dr, dg, db, da = dst
    a = sa + da * (255 - sa) // 255
    if a == 0:
        return (0, 0, 0, 0)
    return tuple((s * sa + d * da * (255 - sa) // 255) // a for s, d in zip((sr, sg, sb), (dr, dg, db))) + (a,)


def _paper_tile(img, s):
    """The icon on Paper's light tile, s by s pixels."""
    ss = 4
    k = s / 48.0
    x0, y0, x1, y1, rad = 4.5 * k, 4.5 * k, 43.5 * k, 43.5 * k, 10 * k
    edge = 0.75 if s >= 30 else 0.5
    rows = []
    for y in range(s):
        row = []
        for x in range(s):
            outer = inner = 0
            for j in range(ss):
                for i in range(ss):
                    px, py = x + (i + 0.5) / ss, y + (j + 0.5) / ss
                    if _rrect_cover(px, py, x0, y0, x1, y1, rad):
                        outer += 1
                        if _rrect_cover(px, py, x0 + edge, y0 + edge, x1 - edge, y1 - edge, max(rad - edge, 0)):
                            inner += 1
            n = ss * ss
            t = (y + 0.5 - y0) / max(y1 - y0, 1)
            face = tuple(int(round(a + (b - a) * min(max(t, 0), 1))) for a, b in ((255, 238), (255, 240), (255, 245)))
            line = (0x1C, 0x24, 0x30)                     # the hairline: Paper's 12% ink
            if outer == 0:
                row.append((0, 0, 0, 0))
                continue
            f = inner / outer
            col = tuple(int(round(fc * f + lc * (1 - f) * 0.35 + fc * (1 - f) * 0.65)) for fc, lc in zip(face, line))
            row.append(col + (255 * outer // n,))
        rows.append(row)
    # the program's own icon, two thirds of the tile, in its middle
    w = max(int(round(s * 0.64)), 1)
    icon = _resize(img, w, w)
    off = (s - w) // 2
    for yy in range(w):
        for xx in range(w):
            p = icon[yy][xx]
            if p[3]:
                rows[off + yy][off + xx] = _over(rows[off + yy][off + xx], p)
    return rows


def _halve_rows(rows):
    """Half as tall (the old rectangular modes), each pair averaged."""
    out = []
    for y in range(0, len(rows) - 1, 2):
        a, b = rows[y], rows[y + 1]
        row = []
        for p, q in zip(a, b):
            al = p[3] + q[3]
            if al == 0:
                row.append((0, 0, 0, 0))
            else:
                row.append(tuple((p[c] * p[3] + q[c] * q[3]) // al for c in range(3)) + (al // 2,))
        out.append(row)
    if len(rows) % 2:
        out.append(rows[-1])
    return out


def _theme_sprite(theme_dir, leaf, name):
    """A sprite of the theme's layer, as rows of (r, g, b, a), or None."""
    path = os.path.join(theme_dir, leaf)
    if not os.path.exists(path):
        return None
    data = open(path, "rb").read()
    count, first, _ = struct.unpack_from("<III", data, 0)
    at = first - 4
    for _ in range(count):
        nx, nm, ww, h1, fb, lb, io, mo, mode = struct.unpack_from("<I12sIIIIIII", data, at)
        if nm.split(b"\0")[0].decode("latin-1").lower() == name and lb == 31 and fb == 0:
            w, h = ww + 1, h1 + 1
            rows = []
            for y in range(h):
                row = []
                for x in range(w):
                    v, = struct.unpack_from("<I", data, at + io + (y * w + x) * 4)
                    row.append((v & 255, (v >> 8) & 255, (v >> 16) & 255, v >> 24))
                rows.append(row)
            return rows
        at += nx
    return None


def paper_sprites(name, img, out, icon=None, theme_dir=None):
    """!SpritesP, !SpritesP22 and !SpritesP11 for an application: the
    theme's own drawing when icon (the entry's Icon) is one PAPER_ART
    names and theme_dir (Themes.Modern) has it, else img (as png_read
    gives it) on Paper's tile."""
    name = name.lower()[:12]
    small = "sm" + name[:10]
    art = PAPER_ART.get(icon or "")
    os.makedirs(out, exist_ok=True)
    for leaf, xx, yy in _PAPER_SETS:
        scale = 2 if xx == 0 else 1
        big = sm = None
        if art and theme_dir:
            src = {"!SpritesP,ff9": "Icons,ff9", "!SpritesP22,ff9": "Icons22,ff9",
                   "!SpritesP11,ff9": "Icons11,ff9"}[leaf]
            big = _theme_sprite(theme_dir, src, art)
            sm = _theme_sprite(theme_dir, src, "sm" + art) or None
        if big is None:
            big = _paper_tile(img, 34 * scale)
            if yy == 2:
                big = _halve_rows(big)
        if sm is None:
            sm = _paper_tile(img, 17 * scale)
            if yy == 2:
                sm = _halve_rows(sm)
        mode = _ro5_mode(xx, yy)
        sp = [_sprite32(name, big, mode), _sprite32(small, sm, mode)]
        body = b"".join(sp)
        with open(os.path.join(out, leaf), "wb") as f:
            f.write(struct.pack("<III", len(sp), 16, 16 + len(body)) + body)


def paper_boot_line(dollar_dir="<Obey$Dir>"):
    """The !Boot line that gives the Filer the Paper icons in Modern."""
    return ('If "<Wimp$Theme>" LEFT 6 = "Modern" Then IconSprites %s.!SpritesP '
            'Else IconSprites %s.!Sprites' % (dollar_dir, dollar_dir))
