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
"""debfile: a Debian package a person has as a file (downloaded from a
website, say), read for !AppStore's "Install this package" view and given
to debcore.build() in place of the archive's copy (Doc.Plans.DebFiles).

  read(path)            the package's control fields, maintainer scripts,
                        desktop entries and sizes, every part checked; a
                        DebError with a plain English reason otherwise
  compare(a, b)         Debian version order (dpkg's rules: epoch,
                        upstream, revision; "~" before anything)
  depends(text)         a Depends field as [[(name, op, version), ...], ...]
  needs(ar, info, ...)  each dependency's state here: given by RiscOS-64,
                        fetched from Debian 13, or missing (and why)
  add_to_archive(ar, info)  the file as the archive's entry for its package,
                        so that build() unpacks it and resolves the rest
                        from Debian 13 as for any other package

A .deb is an ar archive (ar(5)): "!<arch>\\n", then members of a 60-byte
header and their data, padded to an even length.  The first member is
debian-binary ("2.0\\n"), then control.tar[.gz|.xz|.zst] and
data.tar[.gz|.xz|.zst|.bz2] (deb(5)).  Nothing here runs anything from the
package.
"""
import hashlib
import io
import lzma
import os
import re
import tarfile
import zlib  # noqa: F401  (gzip's, through tarfile)

ARCHES = ("arm64", "all")
SCRIPTS = ("preinst", "postinst", "prerm", "postrm", "config", "triggers")


class DebError(Exception):
    """The file cannot be installed; str() is the reason, for a person."""


class _Slice(io.RawIOBase):
    """size bytes of f from start, as a file of their own (a member read
    as it streams, not all at once: an application may be 200 MB)."""

    def __init__(self, f, start, size):
        self.f, self.start, self.size, self.pos = f, start, size, 0

    def readable(self):
        return True

    def readinto(self, b):
        n = min(len(b), self.size - self.pos)
        if n <= 0:
            return 0
        self.f.seek(self.start + self.pos)
        d = self.f.read(n)
        b[:len(d)] = d
        self.pos += len(d)
        return len(d)


def members(f):
    """[(name, offset, size)] of an ar archive open in f."""
    f.seek(0)
    if f.read(8) != b"!<arch>\n":
        raise DebError("This file is not a Debian package: it does not start as one (an ar archive).")
    out = []
    end = os.fstat(f.fileno()).st_size
    while True:
        h = f.read(60)
        if not h:
            return out
        if len(h) < 60 or h[58:60] != b"`\n":
            raise DebError("The package is damaged or cut short (a bad member header after %d members)." % len(out))
        name = h[:16].decode("latin-1").strip()
        if name.endswith("/"):
            name = name[:-1]
        try:
            size = int(h[48:58].decode("latin-1").strip())
        except ValueError:
            raise DebError("The package is damaged (member %s has no size)." % name)
        at = f.tell()
        if size < 0 or at + size > end:
            raise DebError("The package is cut short: %s should be %d bytes and the file ends first. "
                           "It may not have finished downloading." % (name, size))
        out.append((name, at, size))
        f.seek(at + size + (size & 1))


def _tar(f, name, at, size):
    """The member as a tarfile, read as a stream."""
    raw = io.BufferedReader(_Slice(f, at, size), 1 << 16)
    if name.endswith(".tar"):
        return tarfile.open(fileobj=raw, mode="r|")
    if name.endswith(".gz"):
        return tarfile.open(fileobj=raw, mode="r|gz")
    if name.endswith(".xz"):
        return tarfile.open(fileobj=raw, mode="r|xz")
    if name.endswith(".bz2"):
        return tarfile.open(fileobj=raw, mode="r|bz2")
    if name.endswith(".zst"):
        try:
            from compression import zstd  # Python 3.14
        except ImportError:
            raise DebError("The package is compressed with Zstandard (%s), which this machine cannot unpack "
                           "yet. Debian's own packages use xz, and are installed." % name)
        return tarfile.open(fileobj=zstd.ZstdFile(raw), mode="r|")
    raise DebError("The package has a part RiscOS-64 does not know (%s)." % name)


def control_fields(text):
    """deb-control(5): Field: value lines, a line starting with a space or
    tab continuing the last; returns {field: value} (continuations kept,
    joined by newlines, as Description needs)."""
    fields, last = {}, None
    for line in text.splitlines():
        if not line.strip():
            if fields:
                break               # one paragraph in a binary package's control
            continue
        if line[0] in " \t":
            if last is None:
                raise DebError("The package's control file is malformed (a continuation line first).")
            fields[last] += "\n" + line[1:]
            continue
        k, sep, v = line.partition(":")
        if not sep or not k or " " in k:
            raise DebError("The package's control file is malformed (\"%s\")." % line[:60])
        last = k.strip()
        fields[last] = v.strip()
    return fields


def read(path):
    """{"fields", "package", "version", "arch", "summary", "description",
    "scripts", "desktop", "size", "installed_kb", "sha256", "control",
    "data"} for the .deb at path; DebError (with the reason) when it is not
    one that can be installed here."""
    try:
        f = open(path, "rb")
    except OSError as e:
        raise DebError("The file cannot be read: %s." % (e.strerror or e))
    with f:
        ms = members(f)
        names = [m[0] for m in ms]
        if not ms or ms[0][0] != "debian-binary":
            raise DebError("This file is not a Debian package (it has no debian-binary member first).")
        f.seek(ms[0][1])
        ver = f.read(min(ms[0][2], 16)).decode("latin-1").strip()
        if not ver.startswith("2."):
            raise DebError("This is a Debian package of format %s, which RiscOS-64 cannot read (2.0 only)." % ver)
        control = next((m for m in ms if re.fullmatch(r"control\.tar(\.\w+)?", m[0])), None)
        data = next((m for m in ms if re.fullmatch(r"data\.tar(\.\w+)?", m[0])), None)
        if control is None or data is None:
            raise DebError("The package is incomplete: it has %s and no %s." %
                           (", ".join(names), "control.tar" if control is None else "data.tar"))
        text, scripts = None, []
        try:
            with _tar(f, *control) as t:
                for m in t:
                    n = m.name.lstrip("./")
                    if n == "control" and m.isfile():
                        text = t.extractfile(m).read().decode("utf-8", "replace")
                    elif n in SCRIPTS and m.isfile():
                        scripts.append(n)
        except (tarfile.TarError, EOFError, lzma.LZMAError, OSError, zlib.error) as e:
            raise DebError("The package's control part is damaged (%s)." % e)
        if text is None:
            raise DebError("The package has no control file, so what it is cannot be told.")
        fields = control_fields(text)
        for k in ("Package", "Version", "Architecture"):
            if not fields.get(k):
                raise DebError("The package's control file has no %s field." % k)
        if not re.fullmatch(r"[a-z0-9][a-z0-9+.-]+", fields["Package"]):
            raise DebError("The package's name (%s) is not a Debian package name." % fields["Package"][:40])
        desktop, count = [], 0
        try:
            with _tar(f, *data) as t:
                for m in t:
                    count += 1
                    n = m.name.lstrip("./")
                    if re.fullmatch(r"usr/share/applications/[^/]+\.desktop", n) and (m.isfile() or m.issym()):
                        desktop.append(os.path.basename(n))
        except (tarfile.TarError, EOFError, lzma.LZMAError, OSError, zlib.error) as e:
            raise DebError("The package's files are damaged or cut short (%s). It may not have finished "
                           "downloading." % e)
        f.seek(0)
        h = hashlib.sha256()
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    desc = fields.get("Description", "")
    summary, _, long_ = desc.partition("\n")
    long_lines = [("" if l.strip() == "." else l.strip()) for l in long_.splitlines()]
    try:
        installed = int(fields.get("Installed-Size", "0").strip() or 0)
    except ValueError:
        installed = 0
    return {"fields": fields, "package": fields["Package"], "version": fields["Version"],
            "arch": fields["Architecture"], "summary": summary.strip(),
            "description": "\n".join(long_lines).strip(), "scripts": sorted(scripts),
            "desktop": sorted(desktop), "size": os.path.getsize(path), "installed_kb": installed,
            "sha256": h.hexdigest(), "files": count, "control": control[0], "data": data[0]}


def check_arch(info):
    """None, or why the package is not for this machine."""
    a = info["arch"]
    if a in ARCHES:
        return None
    names = {"amd64": "64-bit PCs (amd64)", "i386": "32-bit PCs (i386)", "armhf": "32-bit Arm (armhf)",
             "armel": "older 32-bit Arm (armel)", "riscv64": "RISC-V (riscv64)", "ppc64el": "POWER (ppc64el)",
             "s390x": "IBM Z (s390x)"}
    return ("This package is for %s, not for this computer. RiscOS-64 installs packages for 64-bit Arm "
            "(arm64) or for every machine (all); look for the arm64 download." % names.get(a, a))


# ---- versions (deb-version(7); dpkg's lib/dpkg/version.c order) ------------

def _order(c):
    if c == "~":
        return -1
    if c.isdigit():
        return 0
    if c.isalpha():
        return ord(c)
    return ord(c) + 256


def _part(a, b):
    i = j = 0
    while i < len(a) or j < len(b):
        diff = 0
        while (i < len(a) and not a[i].isdigit()) or (j < len(b) and not b[j].isdigit()):
            ac = _order(a[i]) if i < len(a) else 0
            bc = _order(b[j]) if j < len(b) else 0
            if ac != bc:
                return ac - bc
            i += 1
            j += 1
        while i < len(a) and a[i] == "0":
            i += 1
        while j < len(b) and b[j] == "0":
            j += 1
        while i < len(a) and a[i].isdigit() and j < len(b) and b[j].isdigit():
            if not diff:
                diff = ord(a[i]) - ord(b[j])
            i += 1
            j += 1
        if i < len(a) and a[i].isdigit():
            return 1
        if j < len(b) and b[j].isdigit():
            return -1
        if diff:
            return diff
    return 0


def _split(v):
    v = v.strip()
    epoch = 0
    if ":" in v:
        e, v = v.split(":", 1)
        epoch = int(e) if e.isdigit() else 0
    up, rev = (v.rsplit("-", 1) + [""])[:2] if "-" in v else (v, "")
    return epoch, up, rev


def compare(a, b):
    """<0, 0 or >0 as version a is before, the same as, or after b."""
    ea, ua, ra = _split(a)
    eb, ub, rb = _split(b)
    if ea != eb:
        return ea - eb
    return _part(ua, ub) or _part(ra, rb)


def satisfies(have, op, want):
    if not op:
        return True
    c = compare(have, want)
    return {"<<": c < 0, "<=": c <= 0, "<": c <= 0, "=": c == 0, ">=": c >= 0, ">": c >= 0,
            ">>": c > 0}.get(op, True)


def depends(text):
    """'a (>= 1) | b, c:any' as [[("a", ">=", "1"), ("b", "", "")], [("c", "", "")]];
    architecture lists ([...]) and build profiles (<...>) dropped."""
    out = []
    for group in re.split(r",\s*", text or ""):
        alts = []
        for alt in group.split("|"):
            alt = re.sub(r"\[[^\]]*\]|<[^>]*>", "", alt).strip()
            if not alt:
                continue
            m = re.fullmatch(r"([a-z0-9][a-z0-9+.-]*)(?::[a-z0-9-]+)?\s*(?:\(\s*(<<|<=|>=|>>|=|<|>)\s*([^)\s]+)\s*\))?", alt)
            if not m:
                raise DebError("The package's dependencies are malformed (\"%s\")." % alt[:60])
            alts.append((m.group(1), m.group(2) or "", m.group(3) or ""))
        if alts:
            out.append(alts)
    return out


def dep_text(alts):
    return " | ".join(n + (" (%s %s)" % (o, v) if o else "") for n, o, v in alts)


# ---- against Debian 13 and what RiscOS-64 gives ------------------------------

def needs(ar, info, stop, skips):
    """Each of the package's dependencies (Pre-Depends, then Depends):
    [(text, state, detail)], state one of
      "ours"     given by RiscOS-64 (the shared runtime: !Unix, !UnixGUI)
      "skip"     not needed here (debcore's skip list: Debian's plumbing,
                 or something RiscOS-64 gives in another form)
      "debian"   fetched from Debian 13 (detail: the version taken)
      "missing"  in neither, or Debian 13's is too old (detail: why)."""
    pats = [re.compile(s) for s in skips]
    skipped = lambda n: any(p.fullmatch(n) for p in pats)  # noqa: E731
    out = []
    f = info["fields"]
    for alts in depends(f.get("Pre-Depends", "")) + depends(f.get("Depends", "")):
        text, best, why = dep_text(alts), None, []
        for n, op, v in alts:
            provs = ar.prov.get(n, [])
            if n in stop or any(p in stop for p in provs):
                best = ("ours", "provided by RiscOS-64")
                break
            if skipped(n):
                best = best or ("skip", "not needed here")
                continue
            if n in ar.pk:
                have = ar.pk[n]["Version"]
                if satisfies(have, op, v):
                    best = ("debian", "from Debian 13, %s" % have)
                    break
                why.append("Debian 13 has %s %s" % (n, have))
                continue
            if provs:
                if op:
                    why.append("%s is a virtual package, and a version of it is asked for" % n)
                    continue
                best = ("debian", "from Debian 13, as %s" % provs[0])
                break
            why.append("%s is not in Debian 13" % n)
        if best is None:
            best = ("missing", "; ".join(why) or "not in Debian 13")
        out.append((text, best[0], best[1]))
    return out


def add_to_archive(ar, info, path):
    """The file as Debian's entry for its package (over the archive's own,
    if it has one), so that debcore.build() takes it and fetches only its
    dependencies: Archive.deb() gives the file itself for it."""
    f = info["fields"]
    entry = {k: f[k] for k in ("Package", "Version", "Depends", "Pre-Depends", "Provides", "Source",
                               "Section", "Installed-Size") if k in f}
    entry["Description"] = info["summary"]
    entry["Filename"] = path
    entry["SHA256"] = info["sha256"]
    entry["Size"] = str(info["size"])
    name = info["package"]
    ar.pk[name] = entry
    ar.base[name] = None
    if not hasattr(ar, "local"):
        ar.local = {}
    ar.local[name] = path
    for p in re.split(r",\s*", f.get("Provides", "")):
        if p.strip():
            ar.prov.setdefault(p.split()[0].split(":")[0], []).append(name)
    return name
