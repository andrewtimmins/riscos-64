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
#
"""rpk: the archive writer and reader for RiscOS-64 packages
(Doc.Plans.Packages 2; the formats are in Sources.Ports.ReadMe, "The
formats").

  python3 -I rpk.py build <meta> <package directory> <out directory> [<key>]
      split what a recipe installed into its parts (1.5), scan every
      file's type and mode (2.5), check every name can be kept on the
      card (2.4), write each part's Files and Control, sign them (4.2)
      and write <name>-<version>-<release>.rpk, reproducibly (1.6).
      Prints one line per package written: "<name>\t<file>".
  python3 -I rpk.py verify <file> [<keys directory>]
      check the signature (with a keys directory) and every payload
      member against Files; exit 1, naming each fault.
  python3 -I rpk.py extract <file> <root>
      verify, then write the payload under <root> (a recipe's sysroot,
      the temporary installer): modes, links, no types.
  python3 -I rpk.py control <file>
      print Control.

Uses only Python's own library and the openssl program (ed25519)."""
import fnmatch, hashlib, io, lzma, os, re, stat, subprocess, sys, tarfile, tempfile, time

ARCH = "aarch64"
OS_DEPENDS = "RiscOS-64 (>= 8.00)"
MAINTAINER = "RiscOS-64 ports"
PAYLOAD_TOPS = ("usr", "etc", "var")
SCRIPTS = ("pre-install", "post-install", "pre-upgrade", "post-upgrade",
           "pre-remove", "post-remove")
CONTROL_ORDER = ("Package", "Version", "Architecture", "OS-Depends", "Section", "Priority",
                 "Maintainer", "Licence", "Homepage", "Origin", "Depends", "Provides",
                 "Conflicts", "Replaces", "Recommends", "Suggests", "Installed-Size",
                 "Build-Date", "Build-Id", "Triggers", "Relocatable", "Description")

# The default split (1.5): by path, for the parts a recipe lists.
SPLIT = {
    "dev": ("usr/include/*", "usr/lib/*.a", "usr/lib/*.o", "usr/lib/*.so",
            "usr/lib/pkgconfig/*", "usr/share/pkgconfig/*", "usr/share/aclocal/*",
            "usr/lib/cmake/*", "usr/share/man/man3/*"),
    "doc": ("usr/share/doc/*", "usr/share/info/*", "usr/share/gtk-doc/*"),
    "libs": (),
}

# Names a card cannot keep (2.4): FAT's long names refuse these and
# control characters, and drop a trailing space or full stop; ADFS G
# keeps any byte but the full stop, which a POSIX name never brings (it
# is "/" there).  A ",xxx" ending is a file type to the card image and
# to FatFS, so a name may not end in one.  255 bytes at most (G, FAT).
BAD_CHARS = set('"*:<>?\\|') | {chr(c) for c in range(32)} | {"\x7f"}
NAME_MAX = 255


class Fail(Exception):
    pass


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def read_meta(path):
    data = open(path, "rb").read().decode("utf-8").split("\0")
    return dict(zip(data[0::2], data[1::2]))


def words(s):
    return s.split()


def match(path, globs):
    return any(fnmatch.fnmatchcase(path, g) or path.startswith(g.rstrip("*").rstrip("/") + "/")
               and g.endswith("/*") for g in globs)


# --- the scan ---------------------------------------------------------

def elf_kind(path):
    """'exec' for an ELF program (ET_EXEC, or ET_DYN with an interpreter:
    a PIE), 'other' for any other ELF, None if not ELF."""
    with open(path, "rb") as f:
        h = f.read(64)
        if len(h) < 64 or h[:4] != b"\x7fELF" or h[4] != 2:
            return None
        e_type = int.from_bytes(h[16:18], "little")
        if e_type == 2:
            return "exec"
        if e_type != 3:
            return "other"
        phoff = int.from_bytes(h[32:40], "little")
        phentsize = int.from_bytes(h[54:56], "little")
        phnum = int.from_bytes(h[56:58], "little")
        for i in range(phnum):
            f.seek(phoff + i * phentsize)
            if int.from_bytes(f.read(4), "little") == 3:      # PT_INTERP
                return "exec"
        return "other"


def scan(root, meta):
    """Every object under root: path -> dict(kind, mode, type, size, sha,
    target).  The ",xxx" suffix is taken off the name as its type."""
    rules = words(meta.get("types", ""))
    if len(rules) % 2:
        raise Fail("types= must be pairs of a path pattern and a type")
    rules = list(zip(rules[0::2], rules[1::2]))
    objs, inodes = {}, {}
    for top, dirs, files in os.walk(root):
        dirs.sort()
        for n in sorted(dirs) + sorted(files):
            full = os.path.join(top, n)
            rel = os.path.relpath(full, root)
            st = os.lstat(full)
            ftype = None
            m = re.match(r"^(.*),([0-9a-fA-F]{3})$", rel)
            if m and not stat.S_ISDIR(st.st_mode):
                rel, ftype = m.group(1), m.group(2).lower()
            if rel in objs:
                raise Fail("%s is there twice (once with a type suffix)" % rel)
            if stat.S_ISLNK(st.st_mode):
                objs[rel] = {"kind": "l", "target": os.readlink(full), "full": full}
            elif stat.S_ISDIR(st.st_mode):
                objs[rel] = {"kind": "d", "mode": 0o755, "full": full}
            elif stat.S_ISREG(st.st_mode):
                mode = st.st_mode & 0o7755
                if ftype is None:
                    for g, t in rules:
                        if fnmatch.fnmatchcase(rel, g):
                            ftype = t.lower()
                    if ftype is None:
                        ek = elf_kind(full)
                        x = st.st_mode & 0o111
                        if ek == "exec":
                            ftype = "e1f"
                        elif x and open(full, "rb").read(2) == b"#!":
                            ftype = "e1f"
                        else:
                            ftype = "ffd"
                if ftype == "e1f":
                    mode = 0o755
                elif not mode & 0o111:
                    mode = mode & 0o7644 | 0o644
                o = {"kind": "f", "mode": mode, "type": ftype, "size": st.st_size, "full": full}
                if st.st_nlink > 1:
                    inodes.setdefault((st.st_dev, st.st_ino), []).append(rel)
                objs[rel] = o
            else:
                raise Fail("%s is neither a file, a directory nor a link" % rel)
            if not re.fullmatch(r"[0-9a-f]{3}", objs[rel].get("type", "fff")):
                raise Fail("%s: %s is not a file type" % (rel, objs[rel]["type"]))
    # A hard link's first name, in sorted order, is the file; the others
    # are links to it (kind h).
    for names in inodes.values():
        names.sort()
        for rel in names[1:]:
            objs[rel] = {"kind": "h", "target": names[0], "full": objs[rel]["full"]}
    for rel, o in objs.items():
        if o["kind"] == "f":
            o["sha"] = sha256_file(o["full"])
    return objs


def check_names(paths, what):
    bad = []
    folded = {}
    for p in sorted(paths):
        if p.split("/")[0] not in PAYLOAD_TOPS:
            bad.append("%s: outside usr, etc and var" % p)
        for c in p.split("/"):
            if len(c.encode("utf-8")) > NAME_MAX:
                bad.append("%s: a name longer than %d bytes" % (p, NAME_MAX))
            if BAD_CHARS & set(c):
                bad.append("%s: %r cannot be in a name on the card"
                           % (p, "".join(sorted(BAD_CHARS & set(c)))))
            if c.endswith(" ") or c.endswith("."):
                bad.append("%s: a name ending in a space or a full stop" % p)
            if re.search(r",[0-9a-fA-F]{3}$", c):
                bad.append("%s: a name ending in ,xxx would be read as a file type" % p)
        k = p.casefold()
        if k in folded:
            bad.append("%s and %s differ only in case (FAT and ADFS are case-blind)" % (folded[k], p))
        folded[k] = p
    if bad:
        raise Fail("%s: names that cannot be kept on the card:\n  %s" % (what, "\n  ".join(bad)))


# --- Files and Control ----------------------------------------------------

def files_text(objs, conffile):
    lines = []
    for p in sorted(objs):
        o = objs[p]
        k = o["kind"]
        if k == "d":
            lines.append("d\t%s\t%04o" % (p, o["mode"]))
        elif k == "f":
            lines.append("%s\t%s\t%04o\t%s\t%d\t%s" % ("c" if conffile(p) else "f", p, o["mode"],
                                                    o["type"], o["size"], o["sha"]))
        elif k == "l":
            lines.append("l\t%s\t%s" % (p, o["target"]))
        elif k == "h":
            lines.append("h\t%s\t%s" % (p, o["target"]))
    return ("\n".join(lines) + "\n").encode("utf-8") if lines else b""


def control_text(fields):
    out = []
    for k in CONTROL_ORDER:
        v = fields.get(k, "")
        if not v:
            continue
        v = v.rstrip("\n").split("\n")
        out.append("%s: %s" % (k, v[0]))
        out.extend(" " + (x if x.strip() else ".") for x in v[1:])
    return ("\n".join(out) + "\n").encode("utf-8")


def parse_control(data):
    fields, last = {}, None
    for line in data.decode("utf-8").split("\n"):
        if not line:
            continue
        if line[0] in " \t" and last:
            fields[last] += "\n" + line[1:]
        else:
            k, _, v = line.partition(":")
            last = k.strip()
            fields[last] = v.strip()
    return fields


def parse_files(data):
    out = []
    for line in data.decode("utf-8").split("\n"):
        if line:
            out.append(line.split("\t"))
    return out


# --- signing (ed25519 through openssl, 4.2) ---------------------------

def sign(key, message):
    with tempfile.TemporaryDirectory() as t:
        m, s = os.path.join(t, "m"), os.path.join(t, "s")
        open(m, "wb").write(message)
        subprocess.run(["openssl", "pkeyutl", "-sign", "-inkey", key, "-rawin", "-in", m,
                        "-out", s], check=True)
        sig = open(s, "rb").read()
    if len(sig) != 64:
        raise Fail("openssl gave a %d-byte signature, not ed25519's 64" % len(sig))
    return sig


def verify_sig(pubkey, message, sig):
    with tempfile.TemporaryDirectory() as t:
        m, s = os.path.join(t, "m"), os.path.join(t, "s")
        open(m, "wb").write(message)
        open(s, "wb").write(sig)
        r = subprocess.run(["openssl", "pkeyutl", "-verify", "-pubin", "-inkey", pubkey,
                            "-rawin", "-in", m, "-sigfile", s], capture_output=True)
        return r.returncode == 0


def package_message(control, files):
    """What .pkg/Signature signs: the sha256 of Control then the sha256
    of Files, 64 bytes."""
    return hashlib.sha256(control).digest() + hashlib.sha256(files).digest()


def key_fingerprint(pubkey_pem):
    """The sha256 of the raw 32-byte ed25519 public key, in hex."""
    der = subprocess.run(["openssl", "pkey", "-pubin", "-in", pubkey_pem, "-outform", "DER"],
                         check=True, capture_output=True).stdout
    return hashlib.sha256(der[-32:]).hexdigest()


def public_of(key):
    return subprocess.run(["openssl", "pkey", "-in", key, "-pubout"], check=True,
                          capture_output=True).stdout


# --- the archive ------------------------------------------------------

def tar_xz(out, members, mtime):
    """members: (name, TarInfo type, mode, data bytes or None, link).  pax
    tar, owners 0 and unnamed, every mtime the recipe's commit time, xz
    with CRC64 at preset 6 (single-threaded: the same bytes every time)."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w", format=tarfile.PAX_FORMAT) as t:
        for name, kind, mode, data, link in members:
            ti = tarfile.TarInfo(name)
            ti.type, ti.mode, ti.mtime = kind, mode, mtime
            ti.uid = ti.gid = 0
            ti.uname = ti.gname = ""
            if kind == tarfile.REGTYPE:
                ti.size = len(data)
                t.addfile(ti, io.BytesIO(data))
            else:
                if link is not None:
                    ti.linkname = link
                t.addfile(ti)
    raw = buf.getvalue()
    tmp = out + ".part"
    with open(tmp, "wb") as f:
        f.write(lzma.compress(raw, format=lzma.FORMAT_XZ, check=lzma.CHECK_CRC64, preset=6))
    os.replace(tmp, out)


def write_package(out_dir, fields, objs, conffile, scripts, key, mtime):
    # The signature covers Control and Files only, so each script has its
    # own line in Files (pkg refuses one not listed there).
    objs = dict(objs)
    for sname in scripts:
        data = open(scripts[sname], "rb").read()
        objs[".pkg/Scripts/" + sname] = {"kind": "f", "mode": 0o755, "type": "ffd", "size": len(data),
                                         "sha": hashlib.sha256(data).hexdigest(), "script": True}
    files = files_text(objs, conffile)
    objs = {p: o for p, o in objs.items() if not o.get("script")}
    fields["Installed-Size"] = str(sum(o["size"] for o in objs.values() if o["kind"] == "f"))
    control = control_text(fields)
    members = [(".pkg/Control", tarfile.REGTYPE, 0o644, control, None),
               (".pkg/Files", tarfile.REGTYPE, 0o644, files, None)]
    if key:
        members.append((".pkg/Signature", tarfile.REGTYPE, 0o644,
                        sign(key, package_message(control, files)), None))
    for s in sorted(scripts):
        members.append((".pkg/Scripts/" + s, tarfile.REGTYPE, 0o755,
                        open(scripts[s], "rb").read(), None))
    for p in sorted(objs):
        o = objs[p]
        if o["kind"] == "d":
            members.append((p, tarfile.DIRTYPE, o["mode"], None, None))
        elif o["kind"] == "f":
            members.append((p, tarfile.REGTYPE, o["mode"], open(o["full"], "rb").read(), None))
        elif o["kind"] == "l":
            members.append((p, tarfile.SYMTYPE, 0o777, None, o["target"]))
        else:
            members.append((p, tarfile.LNKTYPE, 0o644, None, o["target"]))
    v = fields["Version"].split(":", 1)[-1]
    name = "%s-%s.rpk" % (fields["Package"], v)
    tar_xz(os.path.join(out_dir, name), members, mtime)
    return name


def build(meta_path, root, out_dir, key=None):
    meta = read_meta(meta_path)
    name, origin = meta["name"], meta.get("origin") or meta["name"]
    version = meta["version"] + "-" + meta["release"]
    if meta.get("epoch"):
        version = meta["epoch"] + ":" + version
    if not meta.get("licence"):
        raise Fail("%s: no licence= (an SPDX expression)" % name)
    mtime = int(meta["sde"])
    objs = scan(root, meta)
    check_names(objs, name)

    if meta.get("subpackages_set") == "1":
        subs = words(meta.get("subpackages", ""))
    else:
        subs = [name + "-dev", name + "-doc"]
    parts = {name: {}}
    suffix = {name: "main"}
    for s in subs:
        if not s.startswith(name + "-"):
            raise Fail("%s: subpackage %s does not start %s-" % (name, s, name))
        parts[s] = {}
        suffix[s] = s[len(name) + 1:].replace("-", "_")
    def part_of(p):
        if match(p, words(meta.get("split_main", ""))):
            return name
        for s in subs:
            if match(p, words(meta.get("split_" + suffix[s], ""))):
                return s
        for s in subs:
            if match(p, SPLIT.get(suffix[s], ())):
                return s
        return name
    for p in sorted(objs):
        if objs[p]["kind"] != "d":
            parts[part_of(p)][p] = objs[p]
    # A hard link and its file go together, in the file's part.
    for s, po in parts.items():
        for p, o in list(po.items()):
            if o["kind"] == "h" and o["target"] not in po:
                del po[p]
                for s2, po2 in parts.items():
                    if o["target"] in po2:
                        po2[p] = o
    # Directories: every one leading to a part's objects is in it; an
    # empty one is the main package's.
    for s, po in parts.items():
        for p in list(po):
            d = os.path.dirname(p)
            while d:
                po[d] = objs[d]
                d = os.path.dirname(d)
    for p, o in objs.items():
        if o["kind"] == "d" and not any(q.startswith(p + "/") for q in objs):
            parts[name][p] = o
            d = os.path.dirname(p)
            while d:
                parts[name][d] = objs[d]
                d = os.path.dirname(d)

    noconf = words(meta.get("noconf", ""))
    conffile = lambda p: p.startswith("etc/") and not match(p, noconf)
    built = []
    sde = time.gmtime(mtime)
    published = {s for s, po in parts.items() if any(o["kind"] != "d" for o in po.values())}
    for s in [name] + subs:
        if s not in published:
            continue
        sfx = suffix[s]
        get = lambda f, d="": meta.get(f if sfx == "main" else f + "_" + sfx, d)
        summary = get("summary") or {"dev": meta.get("summary", "") + " (development files)",
                                     "doc": meta.get("summary", "") + " (documentation)",
                                     "libs": meta.get("summary", "") + " (libraries)"}.get(sfx, meta.get("summary", ""))
        depends = words(get("depends").replace(",", " "))
        if sfx != "main" and sfx != "doc" and name in published:
            depends.insert(0, "%s (= %s)" % (name, version))
        desc = summary + ("\n" + get("description").strip("\n") if get("description") else "")
        fields = {
            "Package": s, "Version": version, "Architecture": ARCH, "OS-Depends": OS_DEPENDS,
            "Section": "devel" if sfx == "dev" else "doc" if sfx == "doc" else meta.get("section", "misc"),
            "Priority": meta.get("priority", "optional"), "Maintainer": MAINTAINER,
            "Licence": get("licence") or meta["licence"], "Homepage": meta.get("homepage", ""), "Origin": origin,
            "Depends": ", ".join(dep_form(d) for d in depends),
            "Provides": ", ".join(dep_form(d) for d in words(get("provides"))),
            "Conflicts": ", ".join(dep_form(d) for d in words(get("conflicts"))),
            "Replaces": ", ".join(dep_form(d) for d in words(get("replaces"))),
            "Recommends": ", ".join(dep_form(d) for d in words(get("recommends"))),
            "Suggests": ", ".join(dep_form(d) for d in words(get("suggests"))),
            "Build-Date": time.strftime("%d/%m/%Y", sde), "Build-Id": meta["buildid"],
            "Triggers": get("triggers").strip(),
            "Relocatable": "yes" if get("relocatable") == "yes" else "no",
            "Description": desc,
        }
        scripts = {}
        sdir = os.path.join(meta["recipedir"], "scripts", s)
        if os.path.isdir(sdir):
            for f in os.listdir(sdir):
                if f not in SCRIPTS:
                    raise Fail("%s: scripts/%s/%s is not one of %s" % (name, s, f, ", ".join(SCRIPTS)))
                scripts[f] = os.path.join(sdir, f)
        built.append((s, write_package(out_dir, fields, parts[s], conffile, scripts, key, mtime)))
    return built


def dep_form(d):
    """name>=1.2 (a recipe's form) as Control's name (>= 1.2)."""
    m = re.match(r"^([a-z0-9][a-z0-9+.:_-]*?)(<<|>>|<=|>=|=|<|>)(.+)$", d)
    if m:
        return "%s (%s %s)" % m.groups()
    return d


# --- versions and relationships (2.2, 2.3) ----------------------------

def _order(c):
    if c == "~":
        return -1
    if c.isdigit():
        return 0
    if c.isalpha():
        return ord(c)
    return ord(c) + 256


def _cmp_part(a, b):
    """dpkg's comparison of an upstream version or a revision."""
    while a or b:
        fa = re.match(r"^[^0-9]*", a).group(0)
        fb = re.match(r"^[^0-9]*", b).group(0)
        a, b = a[len(fa):], b[len(fb):]
        while fa or fb:
            ca = _order(fa[0]) if fa else 0
            cb = _order(fb[0]) if fb else 0
            if ca != cb:
                return -1 if ca < cb else 1
            fa, fb = fa[1:], fb[1:]
        da = re.match(r"^[0-9]*", a).group(0)
        db = re.match(r"^[0-9]*", b).group(0)
        a, b = a[len(da):], b[len(db):]
        if int(da or 0) != int(db or 0):
            return -1 if int(da or 0) < int(db or 0) else 1
    return 0


def vercmp(x, y):
    """-1, 0 or 1, by Debian's rules: an optional epoch, then the
    upstream version, then the revision after the last "-"."""
    def split(v):
        e, _, v = v.rpartition(":") if ":" in v else ("0", "", v)
        u, _, r = v.rpartition("-") if "-" in v else (v, "", "0")
        return int(e or 0), u, r
    ex, ux, rx = split(x)
    ey, uy, ry = split(y)
    if ex != ey:
        return -1 if ex < ey else 1
    return _cmp_part(ux, uy) or _cmp_part(rx, ry)


def relations(field):
    """A Depends-style field as a list of alternatives, each a list of
    (name, op, version) with op and version None when not given."""
    out = []
    for group in field.split(","):
        group = group.strip()
        if not group:
            continue
        alts = []
        for a in group.split("|"):
            m = re.match(r"^\s*([a-z0-9][a-z0-9+._:-]*)\s*(?:\(\s*(<<|>>|<=|>=|=|<|>)\s*([^)\s]+)\s*\))?\s*$", a)
            if not m:
                raise Fail("%r is not a relationship" % a)
            alts.append(m.groups())
        out.append(alts)
    return out


def satisfies(version, op, want):
    if op is None:
        return True
    c = vercmp(version, want)
    return {"=": c == 0, ">=": c >= 0, "<=": c <= 0, ">>": c > 0, "<<": c < 0,
            ">": c > 0, "<": c < 0}[op]


# --- reading ----------------------------------------------------------

def read_package(path):
    """(Control bytes, Files bytes, Signature bytes or None, scripts,
    tarfile) of a package, checking the order of the first members."""
    raw = lzma.decompress(open(path, "rb").read())
    t = tarfile.open(fileobj=io.BytesIO(raw), mode="r:")
    mem = t.getmembers()
    names = [m.name for m in mem]
    if names[:2] != [".pkg/Control", ".pkg/Files"]:
        raise Fail("%s: the first members are not .pkg/Control and .pkg/Files" % path)
    control = t.extractfile(mem[0]).read()
    files = t.extractfile(mem[1]).read()
    sig = t.extractfile(mem[2]).read() if len(mem) > 2 and names[2] == ".pkg/Signature" else None
    return control, files, sig, t


def verify(path, keys=None, quiet=False):
    control, files, sig, t = read_package(path)
    faults = []
    if keys is not None:
        msg = package_message(control, files)
        if sig is None:
            faults.append("unsigned")
        elif not any(verify_sig(os.path.join(keys, k), msg, sig)
                     for k in sorted(os.listdir(keys)) if k.endswith(".pub")):
            faults.append("the signature is not by a trusted key")
    want = {}
    for e in parse_files(files):
        want[e[1]] = e
    seen = set()
    for m in t.getmembers():
        if m.name in (".pkg/Control", ".pkg/Files", ".pkg/Signature"):
            continue
        e = want.get(m.name)
        seen.add(m.name)
        if e is None:
            faults.append("%s is not in Files" % m.name)
            continue
        k = e[0]
        if k in "fc":
            data = t.extractfile(m).read() if m.isreg() else None
            if data is None or len(data) != int(e[4]) or hashlib.sha256(data).hexdigest() != e[5]:
                faults.append("%s: its size or sha256 is not Files'" % m.name)
            if m.mode != int(e[2], 8):
                faults.append("%s: mode %04o, Files says %s" % (m.name, m.mode, e[2]))
        elif k == "d" and not m.isdir() or k == "l" and not (m.issym() and m.linkname == e[2]) \
                or k == "h" and not (m.islnk() and m.linkname == e[2]):
            faults.append("%s: not the %s Files says" % (m.name, k))
    for p in sorted(set(want) - seen):
        faults.append("%s is in Files but not in the archive" % p)
    if faults and not quiet:
        for f in faults:
            print("rpk: %s: %s" % (os.path.basename(path), f))
    return not faults, control, files, t


def extract(path, root, keys=None):
    ok, control, files, t = verify(path, keys)
    if not ok:
        raise Fail("%s does not verify" % path)
    for e in parse_files(files):
        if e[1].startswith(".pkg/"):
            continue                    # a script: pkg's, not the payload's
        dest = os.path.join(root, e[1])
        if e[0] == "d":
            os.makedirs(dest, exist_ok=True)
            os.chmod(dest, int(e[2], 8))
        elif e[0] in "fc":
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            if os.path.lexists(dest):
                os.unlink(dest)
            with open(dest, "wb") as f:
                f.write(t.extractfile(e[1]).read())
            os.chmod(dest, int(e[2], 8))
        elif e[0] == "l":
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            if os.path.lexists(dest):
                os.unlink(dest)
            os.symlink(e[2], dest)
        elif e[0] == "h":
            if os.path.lexists(dest):
                os.unlink(dest)
            os.link(os.path.join(root, e[2]), dest)
    return control, files


def main(argv):
    try:
        if len(argv) >= 4 and argv[0] == "build":
            for s, f in build(argv[1], argv[2], argv[3], argv[4] if len(argv) > 4 and argv[4] else None):
                print("%s\t%s" % (s, f))
        elif len(argv) in (2, 3) and argv[0] == "verify":
            ok = verify(argv[1], argv[2] if len(argv) > 2 else None)[0]
            print("rpk: %s: %s" % (os.path.basename(argv[1]), "verified" if ok else "FAILED"))
            return 0 if ok else 1
        elif len(argv) == 3 and argv[0] == "extract":
            extract(argv[1], argv[2])
        elif len(argv) == 2 and argv[0] == "control":
            sys.stdout.write(read_package(argv[1])[0].decode("utf-8"))
        else:
            sys.exit(__doc__)
    except Fail as e:
        print("rpk: %s" % e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
