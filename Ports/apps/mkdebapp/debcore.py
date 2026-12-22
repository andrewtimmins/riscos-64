#!/usr/bin/env -S python3 -I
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
"""debcore: a Debian 13 (trixie) arm64 desktop package made into a RISC OS
application for $.Apps.Linux, its programs unchanged, run on CLib's glibc
front door and the shared objects in !Unix.lib and !UnixGUI.lib through
!UnixGUI's launcher.  The one implementation of it: the host tool
mkdebapp and the machine's !AppStore both call build() (Doc.Plans.AppStore
3: "the host tool and the store never disagree on how an app is laid
out").  The ReadMe beside this file says how each step is decided.

On the host it uses readelf (the symbol check), the cross compiler (the
compat objects), glib-compile-schemas, and rsvg-convert or ImageMagick (an
SVG icon) when it finds them; the rest is Python alone (purepy: .deb, ELF,
OpenPGP, PNG and sprites), so the same code runs on the machine, where the
compat objects come prebuilt (MKDEBAPP_COMPAT) and glib-compile-schemas is
!AppStore's own.
"""
import argparse
import glob
import gzip
import hashlib
import lzma
import os
import pickle
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import purepy  # noqa: E402

HERE = os.path.dirname(os.path.realpath(__file__))
TREE = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
# On a machine the App Store gives MKDEBAPP_CACHE and there is no tree:
# r64home (Tools/build) is the build machine's only (a card's !AppStore
# stopped at "import r64home", 18/12/2026).
CACHE = os.environ.get("MKDEBAPP_CACHE")
if not CACHE:
    sys.path.insert(0, os.path.join(TREE, "Tools", "build"))
    import r64home  # noqa: E402
    CACHE = os.path.join(r64home.ports_cache(TREE), "debian-trixie-arm64")
IDX = os.path.join(CACHE, "index")
MIRROR = os.environ.get("DEBIAN_MIRROR", "https://deb.debian.org/debian")
SECURITY = os.environ.get("DEBIAN_SECURITY", "https://deb.debian.org/debian-security")
# Searched in this order: a package in more than one is taken from the first.
SUITES = [("trixie-security", SECURITY), ("trixie-updates", MIRROR), ("trixie", MIRROR)]
KEYS = ["https://ftp-master.debian.org/keys/archive-key-13.asc",
        "https://ftp-master.debian.org/keys/archive-key-13-security.asc"]
MIMEMAP = os.environ.get("MKDEBAPP_MIMEMAP") or os.path.join(TREE, "Sources/SystemRes/DesktopBoot/HardDisc4/!Boot/Resources/!Internet/files/MimeMap,fff")
PNG2SPRITE = os.path.join(TREE, "Ports/apps/png2sprite.py")
PAPER_THEME = os.path.join(TREE, "Sources/SystemRes/DesktopBoot/Themes/Modern")
CROSS = os.environ.get("CROSS", "aarch64-elf-")
MULTI = "usr/lib/aarch64-linux-gnu"


def ro_name(rel):
    """A path in the application as RISC OS writes it, for a UnixFS$ variable
    in !Boot: "." and "/" change places, so lib/webkit2gtk-4.1 is
    lib.webkit2gtk-4/1.  (Written "lib.webkit2gtk-4.1" it named a directory
    1 inside lib.webkit2gtk-4, and WebKitGTK's processes, which it runs by
    their compiled-in /usr/lib/aarch64-linux-gnu/webkit2gtk-4.1, were not
    found: WasIstLos on the Pinebook, 08/12/2026.)"""
    return rel.replace(".", "\0").replace("/", ".").replace("\0", "/")


# The C++ runtime a Debian C++ program gets from Debian, whatever we give.
CXX_SONAMES = ("libstdc++.so.6", "libgcc_s.so.1")
CXX_PACKAGES = ("libstdc++6", "libgcc-s1")
# glibc's names, which the loader takes as libc.so (CLib dynlink.c).
CLIB_SONAMES = ("libc.so.6", "libm.so.6", "libpthread.so.0", "libdl.so.2", "librt.so.1", "libutil.so.1",
                "libanl.so.1", "libresolv.so.2", "ld-linux-aarch64.so.1", "libc.so")

notes = []          # the report's lines

# Names never stubbed: what a library RiscOS-64 provides exports (libgbm,
# Mesa's GL/EGL/GLX through glvnd, a PulseAudio client), even where the
# check ran without it (an older !UnixGUI.lib): a preloaded stub would
# hide the real library (24/11/2026, !Chromium's gbm_* over tgbm's
# libgbm.so.1).  Stubs are for genuine gaps only.
NEVER_STUB = re.compile(r"^(gbm_|gl[A-Z]|glX|egl[A-Z]|pa_|pulse_)")


def stubbable(name, typ):
    return typ in ("FUNC", "OBJECT") and not name.startswith("_Z") and not NEVER_STUB.match(name)


def say(*a):
    print("mkdebapp:", *a, flush=True)


def progress(line):
    """A step, for !AppStore's window (MKDEBAPP_PROGRESS=1: "PROGRESS ..." lines)."""
    if os.environ.get("MKDEBAPP_PROGRESS"):
        print("PROGRESS " + line, flush=True)


def emit(kind, *v):
    """!AppStore's progress window: STAGE <what>, COUNT <n> <of>, BYTES <done>
    <total>, FILE <name> (MKDEBAPP_PROGRESS=1)."""
    if os.environ.get("MKDEBAPP_PROGRESS"):
        print(kind + " " + " ".join(str(x) for x in v), flush=True)


def note(line):
    notes.append(line)


def die(msg):
    sys.exit("mkdebapp: " + msg)


def run(cmd, **kw):
    return subprocess.run(cmd, check=True, **kw)


# ---- the archive's index --------------------------------------------------

# The download as a whole, for !AppStore's progress: bytes fetched before
# this file and in all (unpack sets it; 0 in all means each file alone).
download = [0, 0]


def fetch(url, dest):
    tmp = dest + ".part"
    with urllib.request.urlopen(url, timeout=120) as r, open(tmp, "wb") as f:
        total = int(r.headers.get("Content-Length") or 0)
        done, told = 0, 0
        while True:
            b = r.read(1 << 18)
            if not b:
                break
            f.write(b)
            done += len(b)
            if done - told >= 1 << 19 or done == total:
                if download[1]:
                    emit("BYTES", download[0] + done, download[1])
                else:
                    emit("BYTES", done, total)
                told = done
    if download[1]:
        download[0] += done
    os.replace(tmp, dest)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def keyring():
    """Debian's archive keys (trixie's, and its security archive's) as a
    binary keyring: the one shipped beside this file (MKDEBAPP_KEYRING, as
    !AppStore carries it), else fetched from ftp-master.debian.org over
    HTTPS once; None if neither can be had."""
    k = os.environ.get("MKDEBAPP_KEYRING") or os.path.join(IDX, "debian-archive-13.gpg")
    if os.path.exists(k):
        return k
    try:
        arm = ""
        for u in KEYS:
            with urllib.request.urlopen(u, timeout=60) as r:
                arm += r.read().decode("ascii", "replace") + "\n"
        data = purepy.dearmor_all(arm)
        if not purepy.rsa_keys(data):
            raise ValueError("no RSA keys in them")
        open(k + ".part", "wb").write(data)
        os.replace(k + ".part", k)
        return k
    except Exception as e:  # noqa: BLE001 (any failure: checksums only, said)
        say("Debian's archive keys could not be fetched (%s): checksums only" % e)
        return None


def release(suite, base, refresh):
    """The suite's InRelease, its signature checked with gpgv where the keys
    are here: {path: sha256} for its index files."""
    p = os.path.join(IDX, "InRelease-" + suite)
    if refresh or not os.path.exists(p) or time.time() - os.path.getmtime(p) > 86400:
        try:
            fetch("%s/dists/%s/InRelease" % (base, suite), p)
        except OSError as e:
            # The daily look again failed (no network, or none to be had:
            # 27/11/2026 a Pi out of sockets gave EMFILE): the copy here,
            # still checked against the keys below, unless asked to fetch.
            if refresh or not os.path.exists(p):
                raise
            progress("Debian's %s list could not be fetched again (%s): the copy of %s is used" %
                     (suite, getattr(e, "reason", e), time.strftime("%d/%m/%Y", time.localtime(os.path.getmtime(p)))))
    k = keyring()
    if k:
        # Signed by more than one key (this release's and the next's): one
        # good signature from a key we have is enough, as apt takes it.
        ok, text = purepy.pgp_verify(open(p, encoding="utf-8", errors="replace").read(), open(k, "rb").read())
        if not ok:
            os.remove(p)
            die("%s's InRelease signature does not verify against Debian's archive keys" % suite)
        how = "signature verified (OpenPGP, Debian's archive keys)"
    else:
        text = open(p, encoding="utf-8", errors="replace").read()
        how = "signature NOT checked (no keys); index checksums from the unverified InRelease"
    sums, inside = {}, False
    for line in text.splitlines():
        if line.startswith("SHA256:"):
            inside = True
            continue
        if inside:
            if not line.startswith(" "):
                inside = False
                continue
            h, _, name = line.split()
            sums[name] = h
    return sums, how


def index_file(suite, base, sums, name, refresh):
    """An index file of the suite, fetched if its checksum changed."""
    p = os.path.join(IDX, "%s-%s" % (suite, name.replace("/", "_")))
    want = sums.get(name)
    if want is None:
        return None
    if not os.path.exists(p) or sha256(p) != want:
        fetch("%s/dists/%s/%s" % (base, suite, name), p)
        if sha256(p) != want:
            die("%s %s does not match its InRelease" % (suite, name))
    return p


# The fields kept of each package (the index is read on the machine too,
# and a whole one pickled is 60 MB).
KEEP = ("Package", "Version", "Filename", "SHA256", "Depends", "Pre-Depends", "Provides", "Source",
        "Description", "Section", "Size", "Installed-Size")


def parse_packages(path):
    pk, last = {}, None
    with lzma.open(path, "rt", encoding="utf-8", errors="replace") as f:
        cur = {}
        for line in f:
            line = line.rstrip("\n")
            if not line:
                if "Package" in cur:
                    pk.setdefault(cur["Package"], cur)
                cur = {}
                continue
            if line[0] in " \t":
                continue
            k, _, v = line.partition(":")
            if k in KEEP:
                cur[k] = v.strip()
        if "Package" in cur:
            pk.setdefault(cur["Package"], cur)
    return pk


class Archive:
    def __init__(self, refresh=False):
        os.makedirs(IDX, exist_ok=True)
        self.pk, self.base, self.how = {}, {}, None
        stamp = []
        rels = []
        for suite, base in SUITES:
            sums, how = release(suite, base, refresh)
            self.how = self.how or how
            p = index_file(suite, base, sums, "main/binary-arm64/Packages.xz", refresh)
            rels.append((suite, base, sums, p))
            stamp.append(sha256(p))
        pick = os.path.join(IDX, "packages.pickle")
        key = "v2|" + "|".join(stamp)   # v2: only the KEEP fields
        data = None
        if os.path.exists(pick):
            with open(pick, "rb") as f:
                data = pickle.load(f)
            if data.get("key") != key:
                data = None
        if data is None:
            pk, base = {}, {}
            for suite, b, _, p in rels:
                for n, f in parse_packages(p).items():
                    if n not in pk:
                        pk[n], base[n] = f, b
            data = {"key": key, "pk": pk, "base": base}
            with open(pick + ".part", "wb") as f:
                pickle.dump(data, f)
            os.replace(pick + ".part", pick)
        self.pk, self.base = data["pk"], data["base"]
        self.prov = {}
        for n, f in self.pk.items():
            for p in re.split(r",\s*", f.get("Provides", "")):
                if p:
                    self.prov.setdefault(p.split()[0], []).append(n)
        self.sonames = self.soname_map(rels[-1])

    def soname_map(self, rel):
        """Shared object file name -> the packages that ship it, from trixie
        main's Contents-arm64, kept as two small text files: sonames, and
        apps (the packages with a desktop entry, for !AppStore's list).
        MKDEBAPP_CONTENTS names a directory holding both made on the host
        (!AppStore's: the machine need not read the 13 MB Contents)."""
        suite, base, sums, _ = rel
        fixed = os.environ.get("MKDEBAPP_CONTENTS")
        out = os.path.join(fixed or IDX, "sonames")
        apps = os.path.join(fixed or IDX, "apps")
        want = sums.get("main/Contents-arm64.gz")
        if not fixed and (not os.path.exists(out) or not os.path.exists(apps) or
                          open(out).readline().strip() != "# " + str(want)):
            p = os.path.join(IDX, "Contents-arm64.gz")
            fetch("%s/dists/%s/main/Contents-arm64.gz" % (base, suite), p)
            if sha256(p) != want:
                die("Contents-arm64.gz does not match trixie's InRelease")
            rx = re.compile(r"^(?:usr/)?lib/aarch64-linux-gnu/([^/\s]+\.so\.[0-9][^/\s]*)\s+(\S+)$")
            ax = re.compile(r"^usr/share/applications/[^/\s]+\.desktop\s+(\S+)$")
            desk = set()
            with gzip.open(p, "rt", encoding="utf-8", errors="replace") as f, open(out + ".part", "w") as o:
                o.write("# %s\n" % want)
                for line in f:
                    if line.startswith(("usr/lib/aarch64-linux-gnu/lib", "lib/aarch64-linux-gnu/lib")):
                        m = rx.match(line)
                        if m:
                            o.write("%s %s\n" % (m.group(1), ",".join(x.split("/")[-1] for x in m.group(2).split(","))))
                    elif line.startswith("usr/share/applications/"):
                        m = ax.match(line)
                        if m:
                            desk.update(x.split("/")[-1] for x in m.group(1).split(","))
            with open(apps + ".part", "w") as o:
                o.write("# %s\n" % want)
                o.writelines(n + "\n" for n in sorted(desk))
            os.replace(apps + ".part", apps)
            os.replace(out + ".part", out)
            os.remove(p)
        self.apps = [l.strip() for l in open(apps) if not l.startswith("#")] if os.path.exists(apps) else []
        m = {}
        for line in open(out):
            if not line.startswith("#"):
                so, pkgs = line.split()
                m.setdefault(so, set()).update(pkgs.split(","))
        return m

    def deb(self, name):
        """The package's .deb in the cache, fetched and checked against the
        index's SHA256; a person's own file for a package given as one
        (debfile.add_to_archive: !AppStore's "Install this package")."""
        if name in getattr(self, "local", {}):
            return self.local[name]
        f = self.pk[name]
        path = os.path.join(CACHE, os.path.basename(f["Filename"]))
        if not os.path.exists(path) or sha256(path) != f["SHA256"]:
            say("fetching", os.path.basename(path))
            emit("FILE", "%s %s (%s KB)" % (name, f["Version"], int(f.get("Size", 0)) >> 10))
            try:
                fetch(self.base[name] + "/" + f["Filename"], path)
            except urllib.error.HTTPError as e:
                # Gone from the mirror: the index is older than the archive
                # (12/12/2026: a Pinebook's index of 25/11 named a Chromium
                # the mirror no longer had, and the install failed with 404).
                # Debian's index fetched again, once, and this package's
                # file as it now names it.
                if e.code != 404 or getattr(self, "refreshed", False):
                    raise
                progress("%s %s is no longer on the mirror: fetching Debian's index again" %
                         (name, f["Version"]))
                local = getattr(self, "local", None)
                self.__init__(True)
                self.refreshed = True
                if local is not None:
                    self.local = local
                if name not in self.pk:
                    die("%s is no longer in Debian 13" % name)
                return self.deb(name)
            if sha256(path) != f["SHA256"]:
                die("%s does not match the index's SHA256" % path)
        return path


# ---- what we provide, and the closure -------------------------------------

def words(path):
    out = []
    if os.path.exists(path):
        for line in open(path):
            w = line.split("#")[0].strip()
            if w:
                out.append(w)
    return out


def elf_info(path):
    """(soname, [needed], is_elf, e_type) of a file, None if not ELF."""
    r = purepy.elf_dynamic(path)
    if r is None:
        return None
    return r[0], r[1], True, r[2]


def closure(ar, roots, stop, skips, extra=()):
    """The packages to unpack: the roots and what they depend on (Depends,
    Pre-Depends), stopping at packages that give what we provide (stop) and
    at the skip list; an alternative already chosen or provided wins."""
    pats = [re.compile(s) for s in skips]

    def skipped(n):
        return any(p.fullmatch(n) for p in pats)

    seen, order, why = set(), [], {}
    stack = [(p, "asked") for p in list(roots) + list(extra)]
    while stack:
        n, w = stack.pop()
        n = n.split(":")[0]
        if n in seen:
            continue
        forced = w == "asked"
        if not forced and (n in stop or skipped(n)):
            continue
        if n not in ar.pk:
            alts = [p for p in ar.prov.get(n, []) if not skipped(p)]
            if not alts:
                note("unresolved dependency %s (from %s)" % (n, w))
                continue
            if any(a in seen or a in stop for a in alts):
                continue
            n = alts[0]
            if n in seen:
                continue
        seen.add(n)
        order.append(n)
        why[n] = w
        deps = ar.pk[n].get("Pre-Depends", "") + "," + ar.pk[n].get("Depends", "")
        for d in re.split(r",\s*", deps):
            if not d.strip():
                continue
            alts = [a.strip().split()[0].split(":")[0] for a in d.split("|")]
            if any(a in seen or a in stop for a in alts):
                continue
            if any(p in stop or p in seen for a in alts for p in ar.prov.get(a, [])):
                continue
            pick = next((a for a in alts if not skipped(a) and (a in ar.pk or ar.prov.get(a))), None)
            if pick:
                stack.append((pick, n))
            elif not all(skipped(a) for a in alts):
                note("unresolved dependency %s (from %s)" % (d.strip(), n))
    return order, why


def stops_and_skips(ar):
    """What build()'s closure stops at and skips (for the same answer
    elsewhere: !AppStore's sizes)."""
    provided = set(words(os.path.join(HERE, "provided")))
    stop = {"libc6"}
    for so in provided:
        if so not in CXX_SONAMES:
            stop |= ar.sonames.get(so, set())
    return stop, words(os.path.join(HERE, "skip"))


def closure_size(ar, package, stop, skips):
    """(installed KB, download bytes) of what build() would fetch for package:
    its closure past what RiscOS-64 gives."""
    saved = notes[:]
    order, _ = closure(ar, [package], stop - {package}, skips)
    del notes[len(saved):]
    return (sum(int(ar.pk[n].get("Installed-Size", 0)) for n in order),
            sum(int(ar.pk[n].get("Size", 0)) for n in order))


# ---- unpacking and laying out ---------------------------------------------

def resolve(root, p, depth=0):
    """p (inside root) with every symbolic link followed inside root (an
    absolute target is taken as root/...); None if it leads nowhere."""
    while os.path.islink(p):
        t = os.readlink(p)
        p = os.path.join(root, t.lstrip("/")) if t.startswith("/") else os.path.normpath(os.path.join(os.path.dirname(p), t))
        depth += 1
        if depth > 40:
            return None
    rel = os.path.relpath(p, root)
    if rel.startswith(".."):
        return None
    cur = root
    parts = rel.split(os.sep)
    for i, c in enumerate(parts):
        cur = os.path.join(cur, c)
        if os.path.islink(cur):
            # A directory on the way is a link: follow it, then the rest.
            d = resolve(root, cur, depth + 1)
            if d is None or depth > 40:
                return None
            return resolve(root, os.path.join(d, *parts[i + 1:]), depth + 1) if parts[i + 1:] else d
    return p if os.path.exists(p) else None


def run_caches(A):
    """The application's own MIME and icon caches (tappspeed, 14/12/2026).

    share/mime/packages (KDE programs carry kde6.xml) compiled to mime.cache,
    as shared-mime-info's trigger does: without one Qt parses the XML at
    every start, and GLib reads no types from it at all.  The per-type XML
    files update-mime-database also writes (descriptions only) are not
    carried: thousands of small files on the card.  share/icons/<theme>
    given an index-only icon-theme.cache, as gtk-update-icon-cache's trigger
    does: without one GTK looks in every directory hicolor's index names
    (some 300) at every start.  update-mime-database and
    gtk-update-icon-cache are the build machine's: their formats are the
    same on every machine."""
    mime = os.path.join(A, "share/mime")
    if os.path.isdir(os.path.join(mime, "packages")):
        umd = shutil.which("update-mime-database")
        if umd is None:
            # On a machine (the App Store) the tool is not there: the cache
            # only makes starts quicker, so the application goes without it.
            note("MIME: no update-mime-database here: share/mime left without mime.cache")
        r = None if umd is None else subprocess.run([umd, mime], capture_output=True, text=True,
                           env=dict(os.environ, PKGSYSTEM_ENABLE_FSYNC="0"))
        if r is not None:
            if r.returncode or not os.path.exists(os.path.join(mime, "mime.cache")):
                die("update-mime-database failed: " + r.stderr.strip()[:300])
            for d in os.listdir(mime):
                p = os.path.join(mime, d)
                if d != "packages" and os.path.isdir(p):
                    shutil.rmtree(p)
            note("MIME: mime.cache made from share/mime/packages")
    icons = os.path.join(A, "share/icons")
    if os.path.isdir(icons):
        guic = shutil.which("gtk-update-icon-cache")
        for t in sorted(os.listdir(icons)):
            d = os.path.join(icons, t)
            if not os.path.isdir(d):
                continue
            if guic is None:
                # As update-mime-database: a quicker start only, so skipped.
                note("icons: no gtk-update-icon-cache here: share/icons/%s left without its cache" % t)
                continue
            # hicolor's index.theme is !UnixGUI's, not here: GTK reads a cache
            # in each data directory's copy of a theme without its index, once
            # it has found the first of the index's directories there; until
            # then it looks for each in turn.  hicolor's first is 16x16/actions.
            if t == "hicolor":
                os.makedirs(os.path.join(d, "16x16/actions"), exist_ok=True)
            r = subprocess.run([guic, "--index-only", "--force", "--quiet", "--ignore-theme-index", d],
                               capture_output=True, text=True)
            if r.returncode:
                die("gtk-update-icon-cache %s failed: %s" % (t, r.stderr.strip()[:300]))
        note("icons: index-only caches made")


def stage(root, src, dst):
    """Copy root/src to dst, links followed inside root."""
    r = resolve(root, src)
    if r is None:
        return
    if os.path.isdir(r):
        os.makedirs(dst, exist_ok=True)
        for n in sorted(os.listdir(r)):
            stage(root, os.path.join(r, n), os.path.join(dst, n))
    elif not os.path.exists(dst):
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(r, dst)


def desktop_keys(path):
    keys, g = {}, False
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        if line.startswith("["):
            g = line == "[Desktop Entry]"
        elif g and "=" in line and not line.startswith("#"):
            k, _, v = line.partition("=")
            keys.setdefault(k.strip(), v.strip())
    return keys


def entry_score(package, entry, keys):
    """How well a desktop entry stands for its package: the higher the better.
    A suite's package has an entry for each of its programs, all named after
    it (kicad: org.kicad.bitmap2component, .eeschema, .gerbview, .kicad,
    .pcbcalculator, .pcbnew), and the first by name is not the application:
    !Kicad ran the image converter.  So the entry that is the package itself
    comes first: its program (the Exec's, past any "env VAR=...") or its own
    name (the last part of a reverse-DNS name) is the package's."""
    words = keys["Exec"].replace('"', "").split()
    if words and words[0] == "env":
        words = [w for w in words[1:] if "=" not in w or w.startswith("-")]
    prog = os.path.basename(words[0]) if words else ""
    base = os.path.basename(entry)[:-len(".desktop")]
    own = package in (prog, base, base.rsplit(".", 1)[-1])
    return own * 4 + (package in base) * 2 + any(c in keys["Exec"] for c in ("%f", "%F", "%u", "%U"))


# GTK 3 on X (Doc.Plans.Wayland 16.7).  Our GTK 3 is Wayland only, so a
# GTK 3 program that must draw on X carries Debian's, with its cairo (the
# Xlib surfaces ours lacks) and whatever those need that RiscOS-64 does not
# give, in lib/x11: used only with an X display (the Launch's X11=yes).
X11_GTK3 = ("libgtk-3.so.0", "libgdk-3.so.0", "libcairo.so.2")


def forces_env(paths, var, value):
    """forces_gdk_x11's test for any variable: the first of paths holding
    var and value as whole strings, or None."""
    def has(data, word):
        return (b"\0" + word.encode() + b"\0") in data or \
               (b"\0\0\0\0" + word.encode("utf-32-le") + b"\0\0\0\0") in data
    for q in paths:
        try:
            with open(q, "rb") as fh:
                data = fh.read()
        except OSError:
            continue
        if data[:4] == b"\x7fELF" and has(data, var) and has(data, value):
            return os.path.basename(q)
    return None


def forces_gdk_x11(paths):
    """Whether one of a program's own files sets GDK's backend to X itself:
    it holds the two strings "GDK_BACKEND" and "x11", each whole, as C or
    wide (wxWidgets') strings.  KiCad does (libs/kiplatform's
    KIPLATFORM::ENV::Init: wxSetEnv("GDK_BACKEND", "x11"), whenever its
    wxWidgets has no EGL canvas, as Debian's has not), after the launcher
    has set the environment, so nothing outside the program can stop it;
    on a GTK 3 with no X backend gtk_init then fails and the program ends
    before it has drawn anything.  Only its own packages' files are read:
    libwx_gtk3u_core names GDK_BACKEND=x11 in a message's text, which is
    not this (one string, not two)."""
    def has(data, word):
        return (b"\0" + word.encode() + b"\0") in data or \
               (b"\0\0\0\0" + word.encode("utf-32-le") + b"\0\0\0\0") in data
    for q in paths:
        try:
            with open(q, "rb") as fh:
                data = fh.read()
        except OSError:
            continue
        if data[:4] == b"\x7fELF" and has(data, "GDK_BACKEND") and has(data, "x11"):
            return os.path.basename(q)
    return None


# Directories of /usr/share that are the system's (ours in !Unix or
# !UnixGUI, or nobody's on RiscOS-64) or that mkdebapp handles itself:
# never mapped, and the ones in DROP not carried at all.
SHARED = {"applications", "icons", "pixmaps", "glib-2.0", "mime", "locale", "doc", "man", "info", "fonts",
          "themes", "X11", "xml", "sgml", "terminfo", "zoneinfo", "i18n", "misc", "ca-certificates",
          "metainfo", "appdata", "dbus-1", "gtk-3.0", "gtk-2.0", "gtk-4.0", "gettext", "perl5", "python3",
          "gir-1.0", "vala", "pkgconfig", "aclocal", "sounds", "gnome", "common-licenses", "lintian",
          "bug", "menu", "help", "bash-completion", "zsh", "fish", "polkit-1", "gnome-shell",
          "thumbnailers", "mime-info", "application-registry", "debhelper", "gsettings-schemas",
          "GConf", "apport", "upstart", "alsa", "xsessions", "wayland-sessions", "applications-desktop",
          "emacs", "vim", "nano", "libthai", "xkeyboard-config-2", "icu", "keyrings", "systemd"}
DROP = {"doc", "man", "info", "locale", "lintian", "bug", "menu", "help", "bash-completion", "zsh",
        "fish", "polkit-1", "gnome-shell", "dbus-1", "gir-1.0", "vala", "pkgconfig", "aclocal",
        "debhelper", "apport", "upstart", "emacs", "vim", "nano", "thumbnailers", "GConf",
        "xsessions", "wayland-sessions", "systemd", "gsettings-schemas", "common-licenses", "gcc", "gdb",
        "lintian", "doc-base", "bug"}
# Directories of the multiarch lib that mkdebapp never carries: modules
# for our own libraries (GIO, GDK-Pixbuf, GTK 3) built against Debian's,
# and glibc's.
LIB_DROP = {"gio", "gdk-pixbuf-2.0", "gtk-3.0", "gtk-2.0", "gconv", "pkgconfig", "dri", "vdpau", "girepository-1.0",
            "libproxy", "gvfs", "audit", "security", "systemd", "cmake", "libfakeroot", "perl", "perl5",
            "perl-base", "avahi"}


def strings_paths(path, prefixes):
    """The "/usr/share/<x>", "/usr/lib/<x>" ... names a file has in it."""
    try:
        data = open(path, "rb").read()
    except OSError:
        return set()
    out = set()
    for pre in prefixes:
        for m in re.finditer(re.escape(pre.encode()) + rb"([A-Za-z0-9._+-]+)", data):
            out.add((pre, m.group(1).decode()))
    return out


# ---- symbols ----------------------------------------------------------------

_syms = {}


def dynsyms(path):
    """(defined {name: {versions}}, undefined [(name, version, type, weak)])."""
    if path in _syms:
        return _syms[path]
    r = subprocess.run(["readelf", "-W", "--dyn-syms", path], capture_output=True, text=True)
    d, u = {}, []
    for line in r.stdout.splitlines():
        f = line.split()
        if len(f) < 8 or not f[0].endswith(":"):
            continue
        typ, bind, ndx, name = f[3], f[4], f[6], f[7]
        ver = None
        if "@" in name:
            name, _, ver = name.partition("@")
            ver = ver.lstrip("@")
        if ndx == "UND":
            if name:
                u.append((name, ver, typ, bind == "WEAK"))
        elif bind in ("GLOBAL", "WEAK", "UNIQUE") and name:
            d.setdefault(name, set()).add(ver)
    _syms[path] = (d, u)
    return d, u


def symbol_check(app_elves, app_libs, ours, libc):
    """What the program and its libraries ask for that neither they nor we
    give: missing sonames, and undefined (non-weak) symbols, by the
    library they should come from."""
    have = {}                            # soname -> path, the app's first
    for so, p in app_libs.items():
        have[so] = p
    # Libraries found through a RUNPATH in a private directory
    # (PulseAudio's libpulsecommon) count as the application's.
    for p in glob.glob(os.path.join(os.path.dirname(next(iter(app_libs.values()), "/x/x")), "**", "*.so*"), recursive=True):
        have.setdefault(os.path.basename(p), p)
    for d in ours:
        for p in glob.glob(os.path.join(d, "*.so*")):
            if p.endswith("-old") or ".so" not in os.path.basename(p):
                continue
            have.setdefault(os.path.basename(p), p)
    clib = set(CLIB_SONAMES)
    defined = {}
    for p in set(have.values()) | set(app_elves):
        for n, vs in dynsyms(p)[0].items():
            defined.setdefault(n, set()).update(vs)
    cdef = dynsyms(libc)[0] if libc else {}
    for n, vs in cdef.items():
        defined.setdefault(n, set()).update(vs)
    missing_so, missing = set(), {}
    glibc_ver = {}
    for p in app_elves:
        info = elf_info(p)
        if not info:
            continue
        for so in info[1]:
            if so not in have and so not in clib:
                missing_so.add(so)
        for name, ver, typ, weak in dynsyms(p)[1]:
            if weak:
                continue
            if name not in defined:
                missing.setdefault(name, (typ, set(), set()))[1].add(os.path.basename(p))
                if ver:
                    missing[name][2].add(ver)
            elif ver and ver.startswith("GLIBC_") and libc and name in cdef and ver not in cdef[name] \
                    and None not in cdef[name]:
                glibc_ver.setdefault("%s@%s" % (name, ver), set()).add(os.path.basename(p))
    return missing_so, missing, glibc_ver


# ---- the application --------------------------------------------------------

def mime_types():
    t = {}
    if os.path.exists(MIMEMAP):
        for line in open(MIMEMAP, encoding="latin-1"):
            w = line.split()
            if len(w) >= 3 and not line.startswith("#"):
                t.setdefault(w[0].lower(), w[2].upper())
    # Other names Debian's entries use for the same types (aliases of a
    # MimeMap name, so the file type is always MimeMap's).
    for line in words(os.path.join(HERE, "mimealiases")):
        a, b = line.split()
        if b.lower() in t:
            t.setdefault(a.lower(), t[b.lower()])
    return t


def icon_png(root, icon, work):
    """The application's icon as a PNG, from its hicolor icons (the
    largest drawn size, else the scalable one rendered), else pixmaps."""
    if icon.startswith("/"):
        p = resolve(root, os.path.join(root, icon.lstrip("/")))
        cands = [p] if p else []
        icon = os.path.splitext(os.path.basename(icon))[0]
    else:
        cands = []
    best = None
    for d in glob.glob(os.path.join(root, "usr/share/icons/hicolor/*/apps/%s.png" % icon)):
        m = re.search(r"/(\d+)x\d+/", d)
        s = int(m.group(1)) if m else 0
        if best is None or abs(s - 128) < abs(best[0] - 128) or (s >= 128 and best[0] < 128):
            best = (s, d)
    if best and best[0] >= 64:
        cands.insert(0, best[1])
    svgs = glob.glob(os.path.join(root, "usr/share/icons/hicolor/scalable/apps/%s.svg" % icon)) + \
        glob.glob(os.path.join(root, "usr/share/icons/hicolor/scalable/apps/%s.svgz" % icon))
    cands += svgs
    if best:
        cands.append(best[1])
    cands += glob.glob(os.path.join(root, "usr/share/pixmaps/%s.*" % icon))
    for c in cands:
        if not c or not os.path.exists(c):
            continue
        c = resolve(root, c) or c
        out = os.path.join(work, "icon.png")
        if c.endswith(".png"):
            return c
        if c.endswith((".svg", ".svgz")) and shutil.which("rsvg-convert"):
            if subprocess.run(["rsvg-convert", "-w", "128", "-h", "128", "-o", out, c]).returncode == 0:
                return out
        if shutil.which("convert"):
            r = subprocess.run(["convert", "-background", "none", "-density", "384", c, "-resize", "128x128",
                                "PNG32:" + out], capture_output=True)
            if r.returncode == 0 and os.path.exists(out):
                return out
    return None


def main():
    ap = argparse.ArgumentParser(prog="mkdebapp", description=__doc__.split("\n\n")[0])
    ap.add_argument("package", nargs="?")
    ap.add_argument("--name", help="the application's name (!Name); default from its entry")
    ap.add_argument("--out", default=".", help="where !Name and Name.txz go")
    ap.add_argument("--entry", help="the .desktop file to use (its base name), if the package has several")
    ap.add_argument("--with", dest="with_", action="append", default=[], help="another package to carry")
    ap.add_argument("--without", action="append", default=[], help="a package not to carry")
    ap.add_argument("--ours", action="append", default=[],
                    help="a directory of our shared objects, for the symbol check (repeatable)")
    ap.add_argument("--libc", help="our libc.so, for the symbol check (default: the SDK's)")
    ap.add_argument("--work", help="the staging directory (default: a temporary one, deleted)")
    ap.add_argument("--no-tar", action="store_true")
    ap.add_argument("--keep-tree", action="store_true", help="keep <out>/!Name after making the tar")
    ap.add_argument("--refresh", action="store_true", help="fetch the indexes again")
    ap.add_argument("--deb", help="a .deb file to make the application from, in place of Debian's copy "
                    "(its dependencies still come from Debian 13; the package argument is then its name)")
    ap.add_argument("--provided-from", nargs="+", metavar="DIR")
    a = ap.parse_args()

    if a.provided_from:
        for d in a.provided_from:
            print("# %s" % d)
            for p in sorted(os.listdir(d)):
                if ".so" in p and not p.endswith("-old"):
                    print(p.split(",")[0])
        return
    if not a.package and not a.deb:
        ap.error("a package is needed")
    build(a)


def build(a):
    """Make the application: a is mkdebapp's arguments (package, name, out,
    entry, with_, without, ours, libc, work, no_tar, keep_tree, refresh).
    Returns {"name", "dir", "package", "version", "packages": {name:
    version}, "shared": [sonames in lib that are Debian's and could be
    shared], "report"}."""
    del notes[:]

    ar = Archive(a.refresh)
    deb = getattr(a, "deb", None)
    if deb:
        # A person's own .deb (Doc.Plans.DebFiles): it is the package, and
        # Debian 13 gives what it depends on.
        import debfile
        try:
            info = debfile.read(deb)
        except debfile.DebError as e:
            die(str(e))
        why = debfile.check_arch(info)
        if why:
            die(why)
        a.package = debfile.add_to_archive(ar, info, deb)
    if a.package not in ar.pk:
        die("trixie arm64 has no package %s" % a.package)
    top = ar.pk[a.package]
    if deb:
        note("package %s %s from the file %s (not Debian's archive; sha256 %s); index %s" %
             (a.package, top["Version"], deb, top["SHA256"], ar.how))
    else:
        note("package %s %s (Debian 13 trixie arm64); index %s" % (a.package, top["Version"], ar.how))

    # 1. The closure.
    provided = set(words(os.path.join(HERE, "provided")))
    stop = set()
    for so in provided:
        if so not in CXX_SONAMES:
            stop |= ar.sonames.get(so, set())
    stop.add("libc6")
    stop |= set(a.without)
    ours = a.ours or [d for d in os.environ.get("MKDEBAPP_OURS", "").split(":") if d]
    aliases = {}
    for line in words(os.path.join(HERE, "aliases")):
        deb_so, our_so = line.split()
        f = next((os.path.join(d, our_so) for d in ours if os.path.exists(os.path.join(d, our_so))), None)
        if f:
            aliases[deb_so] = f
            stop |= ar.sonames.get(deb_so, set())
    skips = words(os.path.join(HERE, "skip")) + [re.escape(w) for w in a.without]
    skips += [re.escape(w) for w in words(os.path.join(HERE, "quirks", a.package, "skip"))]   # quirks/<package>/skip: packages this one never carries
    stop -= {a.package}
    emit("STAGE", "Resolving what %s needs" % a.package)
    order, why = closure(ar, [a.package], stop, skips, a.with_)
    src = top.get("Source", a.package).split()[0]
    own = [n for n in order if ar.pk[n].get("Source", n).split()[0] == src]

    work = a.work or tempfile.mkdtemp(prefix="mkdebapp-")
    root = os.path.join(work, "root")
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root)
    files = {}

    control = [""]

    def unpack(names):
        # Room first: the packages, unpacked (about three times their size),
        # and the application made from them, on the disc the work is on
        # (!AppStore: 24/11/2026 a 250 MB VLC filled the Pinebook's card
        # half way through, and every read after gave I/O errors).
        need = sum(int(ar.pk[n].get("Size", 0)) + 3 * int(ar.pk[n].get("Installed-Size", 0)) * 1024
                   for n in names)
        try:
            st = os.statvfs(work)
            free = st.f_bavail * st.f_frsize
        except OSError:
            free = None
        if free is not None and free < need:
            die("there is not enough free space: %s needs about %d MB while it is made, and the disc has "
                "%d MB free" % (a.package, need >> 20, free >> 20))
        emit("STAGE", "Downloading and verifying the packages")
        download[0] = 0
        download[1] = sum(int(ar.pk[n].get("Size", 0)) for n in names
                          if n not in getattr(ar, "local", {}) and not os.path.exists(os.path.join(CACHE, os.path.basename(ar.pk[n]["Filename"]))))
        debs = {}
        for i, n in enumerate(names):
            emit("COUNT", i + 1, len(names))
            emit("FILE", n)
            debs[n] = ar.deb(n)
        download[1] = 0
        emit("STAGE", "Unpacking the packages")
        for i, n in enumerate(names):
            emit("COUNT", i + 1, len(names))
            emit("FILE", n)
            progress("unpacking %s" % n)
            files[n] = purepy.deb_extract(debs[n], root, lambda f: emit("FILE", "%s: %s" % (n, f)))
            if n == a.package:
                control[0] = purepy.deb_control(debs[n])
            if os.environ.get("MKDEBAPP_DROP_DEBS") and n not in getattr(ar, "local", {}):
                os.remove(debs[n])          # the machine: not kept, to halve what the work needs

    # Whose build it is, for the texts written below: Debian's, or the
    # maker's own .deb (--deb: not Debian's archive, nor Debian's licence).
    whose = "its maker's own arm64 .deb of" if deb else "Debian 13's own arm64"
    say("%s %s: %d packages" % (a.package, top["Version"], len(order)))
    unpack(order)

    # 2. What the programs need that we do not give, added (once round,
    # then again for what those need): a soname in a package the closure
    # stopped at, because we give its other sonames but not this one.
    def all_elves():
        out = []
        for dp, dn, fn in os.walk(root):
            for f in fn:
                p = os.path.join(dp, f)
                if not os.path.islink(p) and os.path.isfile(p):
                    with open(p, "rb") as fh:
                        if fh.read(4) == b"\x7fELF":
                            out.append(p)
        return out

    for _ in range(3):
        have = set(provided)
        elves = all_elves()
        need = set()
        for p in elves:
            i = elf_info(p)
            if i:
                if i[0]:
                    have.add(i[0])
                have.add(os.path.basename(p))
                need |= set(i[1])
        lack = sorted(need - have)
        more = []
        for so in lack:
            pk = sorted(ar.sonames.get(so, set()))
            pats = [re.compile(x) for x in skips]
            pk = [p for p in pk if p not in order and p not in stop and p not in a.without and not any(x.fullmatch(p) for x in pats)]
            if pk:
                more.append(pk[0])
        if not more:
            break
        say("adding", " ".join(sorted(set(more))), "(sonames we lack)")
        o2, w2 = closure(ar, sorted(set(more)), stop | set(order), skips)
        for n in o2:
            why[n] = w2[n] if w2[n] != "asked" else "a soname we lack"
        order += o2
        unpack(o2)

    elves = all_elves()
    needed = {}
    for p in elves:
        i = elf_info(p)
        if i:
            for so in i[1]:
                needed.setdefault(so, set()).add(os.path.relpath(p, root))
    # Qt draws on Wayland only through its Wayland platform plug-in, which
    # nothing depends on: added.  So is its xdgdesktopportal platform
    # theme: Qt's file dialogs as the desktop's Save and Open boxes, where
    # !UnixGUI's launcher finds the WaylandServer's portal (tappmenu).
    qtw = [w for so, w in (("libQt5Core.so.5", "qtwayland5"), ("libQt6Core.so.6", "qt6-wayland"),
                           ("libQt5Core.so.5", "qt5-xdgdesktopportal-platformtheme"),
                           ("libQt6Core.so.6", "qt6-xdgdesktopportal-platformtheme"))
           if so in needed and w not in order and w in ar.pk]
    if qtw:
        o2, w2 = closure(ar, qtw, stop | set(order), skips)
        for n in o2:
            why[n] = "Qt's Wayland or portal plug-in"
        order += o2
        unpack(o2)
        for p in all_elves():
            i = elf_info(p)
            if i:
                for so in i[1]:
                    needed.setdefault(so, set()).add(os.path.relpath(p, root))
    # WebKitGTK reads org.gnome.desktop.interface and aborts without it
    # (Devhelp on the Pinebook, 25/11/2026); Debian only recommends the
    # schemas, so they are added.
    if any(n.startswith(("libwebkit2gtk-", "libwebkitgtk-")) for n in order) and \
            "gsettings-desktop-schemas" not in order and "gsettings-desktop-schemas" in ar.pk:
        o2, w2 = closure(ar, ["gsettings-desktop-schemas"], stop | set(order), skips)
        for n in o2:
            why[n] = "WebKitGTK's settings schemas"
        order += o2
        unpack(o2)
    borrowed = []
    # (quirks/<package>/borrow: the same for one application alone.)
    for line in words(os.path.join(HERE, "borrow")) + \
            (words(os.path.join(HERE, "quirks", a.package, "borrow"))
             if os.path.isfile(os.path.join(HERE, "quirks", a.package, "borrow")) else []):
        so, pkg = line.split()
        if so in needed and pkg in ar.pk:
            x = os.path.join(work, "borrow-" + pkg)
            if not os.path.isdir(x):
                purepy.deb_extract(ar.deb(pkg), x)
            f = next((q for q in glob.glob(os.path.join(x, "**", so), recursive=True)), None)
            if f:
                borrowed.append((so, pkg, f))
                if pkg not in order:
                    order.append(pkg)
                    why[pkg] = "borrowed " + so
                    files[pkg] = []
                    cp = os.path.join(x, "usr/share/doc", pkg, "copyright")
                    if os.path.exists(cp):
                        os.makedirs(os.path.join(root, "usr/share/doc", pkg), exist_ok=True)
                        shutil.copy(cp, os.path.join(root, "usr/share/doc", pkg, "copyright"))
    # "together": a Debian library carried with one that is the same build
    # as it, in place of ours of the same soname (see the file).
    paired = []
    for line in words(os.path.join(HERE, "together")):
        so, pkg, with_so, sub = line.split()
        if with_so in needed and with_so not in provided and so in provided and pkg in ar.pk:
            x = os.path.join(work, "together-" + pkg)
            if not os.path.isdir(x):
                purepy.deb_extract(ar.deb(pkg), x)
            f = next((q for q in sorted(glob.glob(os.path.join(x, "**", so + "*"), recursive=True))
                      if not os.path.islink(q) and (elf_info(q) or ("",))[0] == so), None)
            if f:
                paired.append((so, pkg, f, with_so, sub))
                if pkg not in order:
                    order.append(pkg)
                    why[pkg] = "one build with " + with_so
                    files[pkg] = []
                    cp = os.path.join(x, "usr/share/doc", pkg, "copyright")
                    if os.path.exists(cp):
                        os.makedirs(os.path.join(root, "usr/share/doc", pkg), exist_ok=True)
                        shutil.copy(cp, os.path.join(root, "usr/share/doc", pkg, "copyright"))
    cxx = "libstdc++.so.6" in needed
    if cxx:
        o2, _ = closure(ar, [p for p in CXX_PACKAGES if p not in order], set(order), skips)
        for n in o2:
            why[n] = "Debian's C++ runtime"
        order += o2
        unpack(o2)

    # 3. The entry, the program and the name.
    entries = []
    for n in own:
        for f in files[n]:
            if f.startswith("usr/share/applications/") and f.endswith(".desktop"):
                entries.append(f)
    entries = sorted(set(entries))
    if a.entry:
        entries = [e for e in entries if os.path.basename(e) == a.entry] or die("no entry " + a.entry)
    best = None
    for e in entries:
        k = desktop_keys(os.path.join(root, e))
        if k.get("Type", "Application") != "Application" or k.get("NoDisplay") == "true" or not k.get("Exec"):
            continue
        score = entry_score(a.package, e, k)
        if best is None or score > best[0]:
            best = (score, e, k)
    if not best:
        die("%s has no desktop entry with a program to run: not a desktop application" % a.package)
    _, entry, keys = best
    # A terminal program (Terminal=true) runs in the application's own foot
    # (!UnixGUI's launcher: bin/foot), so Debian's foot comes with it, with
    # its terminfo entry.
    terminal = keys.get("Terminal", "").lower() == "true" and a.package != "foot" and "foot" in ar.pk
    if terminal and "foot" not in order:
        o2, w2 = closure(ar, ["foot"], stop | set(order), skips + ["ncurses-base"])
        for n in o2:
            why[n] = "a terminal for a terminal program"
        order += o2
        unpack(o2)
        # Of ncurses-term's 2,900 terminfo files (foot-terminfo is empty in
        # Debian 13), only foot's own entries are kept.
        if "ncurses-term" in o2:
            for n in files.get("ncurses-term", []):
                if n.startswith("usr/share/terminfo/") and not re.match(r"usr/share/terminfo/f/foot", n):
                    p = os.path.join(root, n)
                    if os.path.lexists(p) and not os.path.isdir(p):
                        os.remove(p)
            for dp, dn, fn in os.walk(os.path.join(root, "usr/share/terminfo"), topdown=False):
                if not os.listdir(dp):
                    os.rmdir(dp)
    # A package that installs under /opt/<X> (Legcord's /opt/Legcord, an
    # Electron program with its .pak files beside it) is laid out as one
    # that installs under /usr/share/<x>: moved there, lower case, and the
    # entry's Exec named after it, so the program runs where it is in share.
    optd = os.path.join(root, "opt")
    if os.path.isdir(optd):
        for od in sorted(os.listdir(optd)):
            src_d = os.path.join(optd, od)
            dst_d = os.path.join(root, "usr/share", od.lower())
            if os.path.isdir(src_d) and not os.path.islink(src_d) and not os.path.exists(dst_d):
                os.makedirs(os.path.join(root, "usr/share"), exist_ok=True)
                shutil.move(src_d, dst_d)
                keys["Exec"] = keys["Exec"].replace("/opt/%s/" % od, "/usr/share/%s/" % od.lower())
                note("/opt/%s carried as share/%s" % (od, od.lower()))
    exec_words = keys["Exec"].replace('"', "").split()
    env_vars = []
    if exec_words and exec_words[0] == "env":
        exec_words.pop(0)
        while exec_words and "=" in exec_words[0]:
            v = exec_words.pop(0)
            # Not one that asks for X11: the WaylandServer is all there is.
            if re.match(r"(GDK_BACKEND|QT_QPA_PLATFORM|SDL_VIDEODRIVER)=(x11|xcb)", v):
                note("entry's %s left out (no X server here)" % v)
                continue
            env_vars.append(v)
    if not exec_words:
        die("entry %s has no program" % entry)
    prog_path = exec_words[0]
    if not prog_path.startswith("/"):
        for d in ("usr/bin", "usr/games", "bin", "usr/sbin"):
            if os.path.lexists(os.path.join(root, d, prog_path)):
                prog_path = "/" + d + "/" + prog_path
                break
    real = resolve(root, os.path.join(root, prog_path.lstrip("/")))
    if real is None:
        die("the entry's program %s is not in the packages" % exec_words[0])
    prog = os.path.basename(prog_path)
    name = a.name
    if not name:
        n = re.sub(r"[^A-Za-z0-9]", "", keys.get("Name", ""))
        name = n if 0 < len(n) <= 10 else re.sub(r"[^A-Za-z0-9]", "", a.package.capitalize())
        if name.lower() in getattr(a, "avoid", ()):
            name += "D"
    A = os.path.join(os.path.abspath(a.out), "!" + name)
    shutil.rmtree(A, ignore_errors=True)
    for d in ("bin", "lib", "share/applications"):
        os.makedirs(os.path.join(A, d))
    note("entry %s: Exec=%s" % (os.path.basename(entry), keys["Exec"]))

    emit("STAGE", "Laying out the application")
    emit("FILE", "!" + name)
    # 4. Layout.  The program in bin: itself, or a script that runs it where
    # it is if it lives in a private directory with its own files.
    relreal = os.path.relpath(real, root)
    interp = None
    with open(real, "rb") as fh:
        head = fh.read(128)
    if head.startswith(b"#!"):
        interp = head[2:].split(b"\n")[0].strip().decode(errors="replace")
        note("the program is a script for %s" % interp)
    priv = re.match(r"usr/lib/(?:aarch64-linux-gnu/)?([^/]+)/(.+)$", relreal)
    share_priv = None if interp else re.match(r"usr/share/([^/]+/.+)$", relreal)
    if share_priv and (share_priv.group(1).split("/")[0] in DROP or head[:4] != b"\x7fELF"):
        share_priv = None
    if priv and priv.group(1) != "aarch64-linux-gnu":
        pdir = re.match(r"(usr/lib/(?:aarch64-linux-gnu/)?[^/]+)/", relreal).group(1)
        inside = os.path.relpath(real, os.path.join(root, pdir))
        with open(os.path.join(A, "bin", prog), "w") as f:
            f.write("#!/bin/sh\n# %s: Debian's %s, run where it is in the application's lib (mkdebapp).\n"
                    'exec "$(dirname "$0")/../lib/%s/%s" "$@"\n' % (prog, "/" + relreal, os.path.basename(pdir), inside))
        os.chmod(os.path.join(A, "bin", prog), 0o755)
    elif share_priv:
        # A program among its own files in /usr/share/<x> (Electron: Visual
        # Studio Code's /usr/share/code/code finds its .pak files, snapshots
        # and resources beside /proc/self/exe): run where it is in share,
        # which is carried whole below, not copied to bin without them.
        with open(os.path.join(A, "bin", prog), "w") as f:
            f.write("#!/bin/sh\n# %s: the package's %s, run where it is in the application's share (mkdebapp).\n"
                    'exec "$(dirname "$0")/../share/%s" "$@"\n' % (prog, "/" + relreal, share_priv.group(1)))
        os.chmod(os.path.join(A, "bin", prog), 0o755)
        note("the program is run where it is, in share/%s" % os.path.dirname(share_priv.group(1)))
    else:
        stage(root, real, os.path.join(A, "bin", prog))
    if terminal and os.path.exists(os.path.join(root, "usr/bin/foot")):
        stage(root, os.path.join(root, "usr/bin/foot"), os.path.join(A, "bin", "foot"))
        note("a terminal program: Debian's foot carried (bin/foot), which the launcher runs it in")
    # The other programs of the application's own packages.
    for n in own:
        for f in files[n]:
            if re.match(r"(usr/)?(bin|games)/[^/]+$", f) and os.path.basename(f) != prog:
                stage(root, os.path.join(root, f), os.path.join(A, "bin", os.path.basename(f)))
    # Libraries by soname; private directories.
    kept, dropped = [], []
    for base in (MULTI, "lib/aarch64-linux-gnu", "usr/lib"):
        d = os.path.join(root, base)
        if not os.path.isdir(d):
            continue
        for fn in sorted(os.listdir(d)):
            p = os.path.join(d, fn)
            if ".so" in fn and not os.path.isdir(p):
                r = resolve(root, p)
                i = elf_info(r) if r else None
                if not i or not i[0]:
                    continue
                so = i[0]
                if os.path.exists(os.path.join(A, "lib", so)):
                    continue
                if so in provided and not (cxx and so in CXX_SONAMES):
                    dropped.append(so)
                    continue
                stage(root, p, os.path.join(A, "lib", so))
                kept.append(so)
    # A library a carried one needs that Debian keeps in a private directory
    # of the multiarch lib, found there through its RUNPATH: libproxy.so.1
    # (0.5) needs libpxbackend-1.0.so from /usr/lib/aarch64-linux-gnu/libproxy,
    # a directory LIB_DROP leaves out (it held 0.4's plug-ins).  Without it
    # every program that loads libproxy ended at once (Falkon on the Pi 5,
    # 14/12/2026: exit 127).  Carried in lib by its soname, where the
    # application's LD_LIBRARY_PATH (and !UnixGUI's shared lib) finds it.
    subs = {}
    for f in glob.glob(os.path.join(root, MULTI, "*", "*.so*")):
        if not os.path.isdir(f):
            r = resolve(root, f)
            i = elf_info(r) if r else None
            if i and i[0]:
                subs.setdefault(i[0], f)
    # From the libraries carried and the programs in bin (Inkscape's
    # libinkscape_base.so, in /usr/lib/aarch64-linux-gnu/inkscape, found by
    # bin/inkscape's RUNPATH: "Error loading shared library", 14/12/2026).
    todo = [os.path.join(A, "lib", so) for so in kept] + \
        [os.path.join(A, "bin", f) for f in os.listdir(os.path.join(A, "bin"))]
    while todo:
        i = elf_info(todo.pop())
        for so in i[1] if i else []:
            if so in subs and so not in provided and not os.path.exists(os.path.join(A, "lib", so)):
                stage(root, subs[so], os.path.join(A, "lib", so))
                kept.append(so)
                todo.append(os.path.join(A, "lib", so))
                note("%s: from %s, which its RUNPATH names" % (so, os.path.dirname(os.path.relpath(subs[so], root))))
    for so, pkg, f in borrowed:
        shutil.copy(f, os.path.join(A, "lib", so))
        kept.append(so)
        note("%s: Debian's, from %s (borrow)" % (so, pkg))
    for so, pkg, f, with_so, sub in paired:
        os.makedirs(os.path.join(A, "lib", sub), exist_ok=True)
        shutil.copy(f, os.path.join(A, "lib", sub, so))
        note("lib/%s/%s: Debian's, from %s, the same build as %s (together)" % (sub, so, pkg, with_so))
    for so, f in sorted(aliases.items()):
        if so in needed and not os.path.exists(os.path.join(A, "lib", so)):
            shutil.copy(f, os.path.join(A, "lib", so))
            note("%s: ours (%s) under Debian's name (aliases)" % (so, os.path.basename(f)))
    # BLAS and LAPACK live in alternatives' subdirectories.
    for alt in glob.glob(os.path.join(root, MULTI, "*/lib*.so.[0-9]*")):
        if os.path.basename(os.path.dirname(alt)) in ("blas", "lapack", "atlas", "openblas-pthread"):
            i = elf_info(resolve(root, alt) or alt)
            if i and i[0] and not os.path.exists(os.path.join(A, "lib", i[0])):
                stage(root, alt, os.path.join(A, "lib", i[0]))
                kept.append(i[0])
    # A program with Python inside it (NEEDED libpython3.N: KiCad's
    # scripting, started with the program) needs Debian's standard library
    # and its packages' modules, or Py_Initialize ends the program ("No
    # module named 'encodings'").  They are carried as lib/python3.N and
    # lib/python3 and found through PYTHONHOME (the Launch, below), never
    # through a UnixFS$ map: /usr/lib/python3.N is our own Python's too.
    pyver = next((m.group(1) for so in sorted(needed) for m in [re.match(r"libpython(3\.\d+)\.so", so)] if m), None)
    privdirs = {}       # "/usr/lib/x" -> path in the app, relative
    for base, kind in ((MULTI, "multi"), ("usr/lib", "lib"), ("usr/libexec", "libexec")):
        d = os.path.join(root, base)
        if not os.path.isdir(d):
            continue
        for fn in sorted(os.listdir(d)):
            p = os.path.join(d, fn)
            if pyver and kind == "lib" and fn in ("python3", "python" + pyver):
                stage(root, p, os.path.join(A, "lib", fn))
                continue
            if fn in ("aarch64-linux-gnu", "debug", "locale", "python3", "python3.13", "mime", "sysusers.d",
                      "tmpfiles.d", "udev", "systemd", "binfmt.d", "modules-load.d", "sysctl.d", "pkgconfig",
                      "os-release", "valgrind", "cgi-bin", "bfd-plugins", "compat-ld", "gold-ld", "dpkg"):
                continue
            if kind == "multi" and fn in LIB_DROP:
                continue
            if not os.path.isdir(resolve(root, p) or "/nonexistent") and kind != "libexec":
                continue
            dest = "lib/" + fn if kind != "libexec" else "libexec/" + fn
            if dest in privdirs.values():
                dest = "lib/usrlib-" + fn
            stage(root, p, os.path.join(A, dest))
            privdirs["/" + base + "/" + fn] = dest
    # Data.
    for d in sorted(os.listdir(os.path.join(root, "usr/share"))) if os.path.isdir(os.path.join(root, "usr/share")) else []:
        if d in DROP or d in ("applications", "glib-2.0", "doc-base"):
            continue
        if d == "icons":
            for t in sorted(os.listdir(os.path.join(root, "usr/share/icons"))):
                if t == "hicolor" or t.lower().startswith(a.package):
                    stage(root, os.path.join(root, "usr/share/icons", t), os.path.join(A, "share/icons", t))
            continue
        stage(root, os.path.join(root, "usr/share", d), os.path.join(A, "share", d))
    # quirks/<package>/drop: files the package carries for other systems,
    # patterns (glob, relative to the application) of what is not carried.
    dropf = os.path.join(HERE, "quirks", a.package, "drop")
    if os.path.exists(dropf):
        for pat in words(dropf):
            for hit in glob.glob(os.path.join(A, pat)):
                shutil.rmtree(hit) if os.path.isdir(hit) and not os.path.islink(hit) else os.remove(hit)
                note("%s: not carried (quirks/%s/drop)" % (os.path.relpath(hit, A), a.package))
    etcdirs = {}
    for n in own:
        for f in files[n]:
            m = re.match(r"etc/([^/]+)", f)
            if m and m.group(1) not in ("alternatives", "apparmor.d", "dbus-1", "xdg", "systemd", "init.d",
                                         "logrotate.d", "cron.d", "default", "sysctl.d", "ld.so.conf.d"):
                etcdirs.setdefault("/etc/" + m.group(1), "etc/" + m.group(1))
    for e, dest in etcdirs.items():
        stage(root, os.path.join(root, e.lstrip("/")), os.path.join(A, dest))
    # The entries, the application's own icons and metainfo.
    for e in entries:
        stage(root, os.path.join(root, e), os.path.join(A, "share/applications", os.path.basename(e)))
    ent = os.path.join(A, "share/applications", os.path.basename(entry))
    if env_vars or exec_words[0] != prog:
        txt = open(ent, encoding="utf-8", errors="replace").read()
        txt = re.sub(r"(?m)^Exec=.*$", lambda m: "Exec=" + " ".join([prog] + exec_words[1:]), txt, count=1)
        os.chmod(ent, 0o644)
        open(ent, "w", encoding="utf-8").write(txt)

    emit("STAGE", "Making its settings, icon and files")
    # GSettings: the schemas of everything carried, compiled with GTK's.
    # With the enumerations they name (*.enums.xml: GNOME Web's), without
    # which glib-compile-schemas leaves the schema out and says nothing
    # unless --strict, and the program aborts at its first g_settings_new
    # ("Settings schema 'org.gnome.Epiphany.state' is not installed", Pi 5,
    # 14/12/2026).
    schemas = glob.glob(os.path.join(root, "usr/share/glib-2.0/schemas/*.gschema.xml")) + \
        glob.glob(os.path.join(root, "usr/share/glib-2.0/schemas/*.enums.xml"))
    if schemas:
        sd = os.path.join(work, "schemas")
        shutil.rmtree(sd, ignore_errors=True)
        os.makedirs(sd)
        extra = [] if "libgtk-4.so.1" in needed and "libgtk-3.so.0" not in needed else ["libgtk-3-common"]
        for n in extra:
            if n in ar.pk:
                x = os.path.join(work, "x-" + n)
                purepy.deb_extract(ar.deb(n), x)
                schemas += glob.glob(os.path.join(x, "usr/share/glib-2.0/schemas/*.gschema.xml")) + \
                    glob.glob(os.path.join(x, "usr/share/glib-2.0/schemas/*.enums.xml"))
        for s in schemas:
            shutil.copy(s, sd)
        for s in glob.glob(os.path.join(root, "usr/share/glib-2.0/schemas/*.override")):
            shutil.copy(s, sd)
        os.makedirs(os.path.join(A, "share/glib-2.0/schemas"), exist_ok=True)
        gcs = os.environ.get("GLIB_COMPILE_SCHEMAS") or shutil.which("glib-compile-schemas") or "glib-compile-schemas"
        r = subprocess.run([gcs, "--strict", "--targetdir=" + os.path.join(A, "share/glib-2.0/schemas"), sd],
                           capture_output=True, text=True)
        if r.returncode:
            # --strict, and an error: a schema left out is a program that
            # aborts at its first g_settings_new, found only on the board.
            die("glib-compile-schemas failed: " + r.stderr.strip()[:300])
        else:
            note("GSettings: %d schema files compiled (GTK's with them)" % len(schemas))

    # The caches the toolkits would otherwise rebuild or do without at every
    # start (tappspeed, 14/12/2026), made here as Debian's triggers would on
    # install; each is only a hint, ignored by its reader once older than
    # what it describes.
    run_caches(A)

    sdk = os.environ.get("SDK") or next((d for d in (os.path.join(TREE, "Sources/Lib/CLib/work/sdk"),
                                                    os.path.join(TREE, "Sources", "Lib", "CLib", "work", "sdk"))
                                         if os.path.exists(os.path.join(d, "riscos64/lib/libc.so"))), None)
    libc = a.libc or (os.path.join(sdk, "riscos64/lib/libc.so") if sdk else None)
    # Compat objects.
    cc = None
    if sdk and os.path.exists(os.path.join(HERE, "compat", "debcompat.c")) and shutil.which(CROSS + "gcc"):
        cc = [CROSS + "gcc", "-B" + sdk + "/", "-specs=riscos64-dynamic.specs", "-O2", "-fPIC", "-shared", "-Wall"]
    preload = []
    prebuilt = os.environ.get("MKDEBAPP_COMPAT")      # !AppStore's lib: the compat objects made on the host
    if not cc and not (prebuilt and os.path.exists(os.path.join(prebuilt, "libdebcompat.so"))):
        cc = None
    if cxx or borrowed:
        if cc:
            run(cc + ["-fasynchronous-unwind-tables", "-Wl,--eh-frame-hdr", "-Wl,-soname=libdebcompat.so", "-o",
                      os.path.join(A, "lib/libdebcompat.so"), os.path.join(HERE, "compat/debcompat.c")])
        elif prebuilt and os.path.exists(os.path.join(prebuilt, "libdebcompat.so")):
            shutil.copy(os.path.join(prebuilt, "libdebcompat.so"), os.path.join(A, "lib/libdebcompat.so"))
        else:
            die("the SDK is needed for the C++ compat object (SDK=... or gmake -C Sources/Lib/CLib sdk)")
        preload = ["$A/lib/libdebcompat.so"] + (["$A/lib/libgcc_s.so.1", "$A/lib/libstdc++.so.6"] if cxx else [])
    if "libcups.so.2" in needed and not os.path.exists(os.path.join(A, "lib/libcups.so.2")):
        if cc:
            run(cc + ["-Wl,-soname=libcups.so.2", "-o", os.path.join(A, "lib/libcups.so.2"), os.path.join(HERE, "compat/cups.c")])
        elif prebuilt and os.path.exists(os.path.join(prebuilt, "libcups.so.2")):
            shutil.copy(os.path.join(prebuilt, "libcups.so.2"), os.path.join(A, "lib/libcups.so.2"))
        note("libcups.so.2: a stub with no printers (compat/cups.c)")
    # 5. Paths compiled in: a directory the application carries that its
    # programs name ("/usr/share/<x>" in the binary) is mapped there by
    # a UnixFS$ variable in !Boot (Kernel c.ospath: the longest set
    # UnixFS$/<a>/<b>... wins).
    app_files = []
    for dp, dn, fn in os.walk(A):
        for f in fn:
            p = os.path.join(dp, f)
            if os.path.isfile(p) and not os.path.islink(p):
                app_files.append(p)
    app_elves = []
    for p in app_files:
        with open(p, "rb") as fh:
            h = fh.read(4)
        if h == b"\x7fELF":
            app_elves.append(p)
    prefixes = ["/usr/share/", "/usr/lib/aarch64-linux-gnu/", "/usr/lib/", "/usr/libexec/", "/etc/"]
    named = set()
    scan = app_elves + [p for p in app_files if p.startswith(os.path.join(A, "bin")) or
                        p.startswith(os.path.join(A, "lib"))]
    for p in set(scan):
        named |= strings_paths(p, prefixes)
    # Directories named after the application's own packages are its own
    # whether the name is in a binary whole or put together at run time
    # (Geany's "/usr" "/share" "/geany").
    ownnames = set(own) | {src, prog, a.package}
    for x in ownnames:
        for pre in prefixes[:4]:
            named.add((pre, x))
    maps = {}
    for pre, x in named:
        posix = pre + x
        if pre == "/usr/share/":
            if x in SHARED or not os.path.isdir(os.path.join(A, "share", x)):
                continue
            maps[posix] = ro_name("share/" + x)
        elif pre in ("/usr/lib/aarch64-linux-gnu/", "/usr/lib/", "/usr/libexec/"):
            dest = privdirs.get(posix)
            if dest and x not in ("qt5", "qt6", "gstreamer-1.0", "gtk-4.0", "aarch64-linux-gnu"):
                maps[posix] = ro_name(dest)
        elif pre == "/etc/" and posix in etcdirs:
            maps[posix] = ro_name(etcdirs[posix])

    # 6. Missing pieces, and the environment.
    app_libs = {os.path.basename(p): p for p in glob.glob(os.path.join(A, "lib", "*.so*"))}
    stubs = []
    checked = bool(ours and shutil.which("readelf")) and not os.environ.get("MKDEBAPP_NOCHECK")
    if checked:
        msos, miss, gver = symbol_check(app_elves, app_libs, ours, libc)
        for so in sorted(msos):
            note("MISSING soname %s (needed by %s)" % (so, ", ".join(sorted(needed.get(so, ["?"])))[:200]))
        # A function our libraries lack is stubbed (it returns 0 and says
        # so once in the log), so the program loads and the call, if it is
        # ever made, is seen.  One glibc names (its reference carries a
        # GLIBC_ version) is CLib's to add: reported as such.
        for s, (typ, who, vers) in sorted(miss.items()):
            g = any(v.startswith("GLIBC_") for v in vers)
            note("MISSING %s %s (%s%s) in %s" % ("glibc symbol" if g else "symbol", s, typ,
                 (" " + " ".join(sorted(vers))) if vers else "", ", ".join(sorted(who))[:160]))
            if stubbable(s, typ):
                stubs.append((s, typ))
        for s, who in sorted(gver.items()):
            note("MISSING glibc version %s (%s)" % (s, ", ".join(sorted(who))[:160]))
        if not msos and not miss and not gver:
            note("symbol check: everything resolves (%d objects)" % len(app_elves))
    else:
        note("symbol check not made (no --ours, or no readelf)")

    flags = {
        "cxx": cxx,
        # SDL 1.2 is sdl12-compat in Debian 13, on our SDL 2: the same
        # video driver choice reaches it; SDL 3 reads the same variable.
        "sdl": any(s.startswith(("libSDL2", "libSDL-1.2", "libSDL3")) for s in needed),
        "webkit": any(s.startswith(("libwebkit2gtk-", "libwebkitgtk-", "libjavascriptcoregtk-")) for s in needed),
        "webengine": any(s.startswith(("libQt5WebEngineCore", "libQt6WebEngineCore")) for s in needed),
        "gl": any(s in needed for s in ("libGL.so.1", "libEGL.so.1", "libGLESv2.so.2", "libepoxy.so.0", "libOpenGL.so.0")),
        "glx": "libGLX.so.0" in needed or "libGL.so.1" in needed,
        "openal": "libopenal.so.1" in needed,
        "qt5": "libQt5Core.so.5" in needed,
        "qt6": "libQt6Core.so.6" in needed,
        "gtk4": "libgtk-4.so.1" in needed,
        "gtk3": "libgtk-3.so.0" in needed,
        "x11": "libX11.so.6" in needed,
        "wayland": "libwayland-client.so.0" in needed,
        "pulse": "libpulse.so.0" in needed,
        "alsa": "libasound.so.2" in needed,
        "dbus": "libdbus-1.so.3" in needed,
        "gst": "libgstreamer-1.0.so.0" in needed,
        "mozilla": os.path.exists(os.path.join(A, "lib", a.package, "omni.ja")) or
                   any(os.path.basename(p) == "libxul.so" for p in app_elves),
        "electron": any(os.path.basename(p) in ("chrome-sandbox", "libffmpeg.so") for p in app_files) or
                    a.package.startswith("chromium"),
    }
    # The program's own NEEDED decides between Qt 5 and Qt 6 when the
    # closure carries both: Krita (Qt 5) was given Qt 6's plug-in paths and
    # found no platform plug-in it could load (Pi 5, 14/12/2026).
    prog_needed = set((elf_info(real) or (None, []))[1]) if head[:4] == b"\x7fELF" else set()
    if flags["qt5"] and flags["qt6"]:
        if "libQt5Core.so.5" in prog_needed and "libQt6Core.so.6" not in prog_needed:
            flags["qt6"] = False
        elif "libQt6Core.so.6" in prog_needed and "libQt5Core.so.5" not in prog_needed:
            flags["qt5"] = False
    x11_only = flags["x11"] and not flags["wayland"] and not (flags["gtk3"] or flags["gtk4"] or flags["qt5"] or
                                                               flags["qt6"] or flags["sdl"])
    # GTK 2 has no Wayland backend: a GTK 2 program is an X program whatever
    # else its closure carries (mtpaint: "cannot open display", 14/12/2026).
    own_elves = sorted(p for p in app_elves if os.path.basename(p) in {os.path.basename(f) for n in own for f in files[n]})
    if any("libgtk-x11-2.0.so.0" in ((elf_info(p) or (None, []))[1]) for p in own_elves):
        x11_only = True
        note("GTK 2: X only, on the WaylandServer's Xwayland (X11=yes)")
    # A Qt program that sets QT_QPA_PLATFORM=xcb itself (Krita) draws on X.
    qt_xcb = (flags["qt5"] or flags["qt6"]) and forces_env(own_elves, "QT_QPA_PLATFORM", "xcb")
    if qt_xcb:
        x11_only = True
        note("%s sets QT_QPA_PLATFORM=xcb itself: X, on the WaylandServer's Xwayland (X11=yes)" % qt_xcb)
    if x11_only:
        note("X11 only: the program draws through Xlib, on the WaylandServer's Xwayland (X11=yes)")
    # GTK 3 on X: a program whose own code sets GDK_BACKEND=x11 (KiCad), or
    # whose quirks ask (quirks/<package>/x11: FreetuxTV hands VLC its window's
    # X id), gets lib/x11 (X11_GTK3, above).  From Debian's packages: each of
    # the three, then what they need that neither we nor the application's
    # lib give (libXcursor, libcloudproviders), by soname.
    own_base = {os.path.basename(f) for n in own for f in files[n]}
    forced = flags["gtk3"] and forces_gdk_x11(sorted(p for p in app_elves if os.path.basename(p) in own_base))
    if forced and os.path.exists(os.path.join(HERE, "quirks", a.package, "no-x11")):
        note("%s names GDK_BACKEND and x11, but quirks/%s/no-x11 says it is Chromium's (Ozone on Wayland): no lib/x11" % (forced, a.package))
        forced = None
    gtk_x11 = bool(forced) or os.path.exists(os.path.join(HERE, "quirks", a.package, "x11"))
    # An X program that draws with cairo (GTK 2's, i3, gbsplay) needs
    # cairo's Xlib and XCB surfaces, which ours (Wayland and images only)
    # has not: Debian's cairo in lib/x11 too, as for GTK 3 on X (abicheck,
    # cairo_xlib_surface_create 190 applications, 14/12/2026).
    x11_seed = list(X11_GTK3) if gtk_x11 else \
        ["libcairo.so.2"] if x11_only and "libcairo.so.2" in needed else []
    if x11_seed:
        X = os.path.join(A, "lib", "x11")
        os.makedirs(X, exist_ok=True)
        todo, seen, xlibs = list(x11_seed), set(), {}
        while todo:
            so = todo.pop(0)
            if so in seen:
                continue
            seen.add(so)
            pkg = next((n for n in sorted(ar.sonames.get(so, ())) if n in ar.pk), None)
            if not pkg:
                note("MISSING soname %s (lib/x11 needs it; no Debian package has it)" % so)
                continue
            x = os.path.join(work, "x11-" + pkg)
            if not os.path.isdir(x):
                purepy.deb_extract(ar.deb(pkg), x)
            f = next((resolve(x, c) for c in sorted(glob.glob(os.path.join(x, "**", so), recursive=True))), None)
            if not f or not os.path.isfile(f):
                note("MISSING soname %s (not in Debian's %s)" % (so, pkg))
                continue
            shutil.copy(f, os.path.join(X, so))
            os.chmod(os.path.join(X, so), 0o644)
            xlibs[so] = os.path.join(X, so)
            if pkg not in order:
                order.append(pkg)
                why[pkg] = "X (lib/x11)"
                files.setdefault(pkg, [])
                cp = os.path.join(x, "usr/share/doc", pkg, "copyright")
                if os.path.exists(cp):
                    os.makedirs(os.path.join(root, "usr/share/doc", pkg), exist_ok=True)
                    shutil.copy(cp, os.path.join(root, "usr/share/doc", pkg, "copyright"))
            for n in (elf_info(f) or (None, []))[1]:
                if n not in provided and n not in CLIB_SONAMES and n not in app_libs and \
                        not any(os.path.exists(os.path.join(d, n)) for d in ours):
                    todo.append(n)
        # The GLX names our libepoxy lacks (compat/epoxyglx.c).
        eg = os.path.join(X, "libepoxyglx.so")
        if cc:
            run(cc + ["-Wl,-soname=libepoxyglx.so", "-o", eg, os.path.join(HERE, "compat/epoxyglx.c")])
        elif prebuilt and os.path.exists(os.path.join(prebuilt, "libepoxyglx.so")):
            shutil.copy(os.path.join(prebuilt, "libepoxyglx.so"), eg)
        else:
            note("MISSING libepoxyglx.so (no compiler and no prebuilt one): Debian's GDK will not load")
        note("%s: lib/x11 has Debian's %s" % (
            "GTK 3 on X (%s)" % ("%s sets GDK_BACKEND=x11 itself" % forced if forced else "quirks/%s/x11" % a.package)
            if gtk_x11 else "cairo on X", " ".join(sorted(xlibs))))
        # What those ask for that nothing gives is stubbed with the rest.
        # What they define is not taken out of the stubs: without X the
        # application's own libraries still import it.  With X the launcher
        # preloads lib/x11's libraries before libdebstubs.so, so theirs win
        # (cairo_xlib_surface_create: a stub of it once hid cairo's).
        if checked and xlibs:
            xl = dict(app_libs)
            xl.update(xlibs)
            if os.path.exists(eg):
                xl["libepoxyglx.so"] = eg
            msos, miss, gver = symbol_check(sorted(xlibs.values()), xl, ours, libc)
            for so in sorted(msos):
                note("MISSING soname %s (needed by lib/x11)" % so)
            have = {x for x, _ in stubs}
            for sname, (typ, who, vers) in sorted(miss.items()):
                note("MISSING symbol %s (%s) in lib/x11's %s" % (sname, typ, ", ".join(sorted(who))[:160]))
                if stubbable(sname, typ) and sname not in have:
                    stubs.append((sname, typ))
            for sname, who in sorted(gver.items()):
                note("MISSING glibc version %s (lib/x11's %s)" % (sname, ", ".join(sorted(who))[:160]))
    if flags["glx"]:
        note("links libGL.so.1: its GL functions work on a context from EGL (SDL on Wayland); GLX only on X, through !UnixGUI's libglxegl.so (the launcher preloads it)")
    if flags["pulse"]:
        note("PulseAudio client (libpulse.so.0): ours in !UnixGUI.lib, on SoundStream (no server)")
    if flags["qt5"] or flags["qt6"]:
        q = "qt5" if flags["qt5"] else "qt6"
        if not os.path.isdir(os.path.join(A, "lib", q, "plugins", "platforms")) or \
                not glob.glob(os.path.join(A, "lib", q, "plugins", "platforms", "*wayland*")):
            note("Qt without its Wayland platform plug-in (add --with %s)" % ("qtwayland5" if q == "qt5" else "qt6-wayland"))
    # (A PIE program over 31 MB is no longer a problem: the kernel puts a
    # PIE too big for application space above 4 GB, Kernel test TestBigPIE.
    # A big non-PIE one is still noted.)
    for p in app_elves:
        with open(p, "rb") as fh:
            h = fh.read(18)
        if h[16] == 2 and os.path.getsize(p) > 31 << 20 and p.startswith(os.path.join(A, "bin")):
            note("program %s is a %d MB non-PIE program: over the 31 MB of application space"
                 % (os.path.relpath(p, A), os.path.getsize(p) >> 20))
    if interp and not re.match(r"(/usr)?/bin/(ba|da)?sh\b", interp):
        note("the program needs the interpreter %s (Debian's; ours is native and its modules differ)" % interp)

    if (not checked or (stubs and not cc)) and prebuilt and os.path.exists(os.path.join(prebuilt, "libdebstubs.so")):
        # No symbol check here (the machine): the stubs the host's checks of
        # the tested applications found, all in one (mkappstore).
        shutil.copy(os.path.join(prebuilt, "libdebstubs.so"), os.path.join(A, "lib/libdebstubs.so"))
        preload.append("$A/lib/libdebstubs.so")
        note("libdebstubs.so: !AppStore's (the stubs the tested applications need)")
    if stubs and cc:
        # compat/glue.c does some properly (newer librsvg and HarfBuzz calls
        # on our older libraries): those are built in, not stubbed.
        glue_c = os.path.join(HERE, "compat", "glue.c")
        glue = set(" ".join(l.split("GLUE:", 1)[1] for l in open(glue_c) if "GLUE:" in l).split())
        glued = sorted(x for x, _ in stubs if x in glue)
        stubs = [(x, t) for x, t in stubs if x not in glue]
        sfile = os.path.join(work, "debstubs.c")
        with open(sfile, "w") as f:
            f.write("/* What our libraries lack that this program imports (mkdebapp's symbol check):\n"
                    "   each returns 0 and says so once on stderr. */\n")
            if glued:
                f.write('#include "%s"\n' % glue_c)
                note("compat/glue.c: %s" % " ".join(glued))
            f.write("#include <stdio.h>\n")
            for s, typ in stubs:
                if typ == "OBJECT":   # a pointer that is never set (epoxy's GLX entry points)
                    f.write("void *%s[4];\n" % s)
                else:
                    f.write("long %s(void) { static int t; if (!t++) fputs(\"debstubs: %s called\\n\", stderr); return 0; }\n" % (s, s))
        run(cc + ["-Wl,-soname=libdebstubs.so", "-o", os.path.join(A, "lib/libdebstubs.so"), sfile])
        preload.append("$A/lib/libdebstubs.so")
        note("libdebstubs.so: %d functions our libraries lack, each returning 0: %s" % (len(stubs), " ".join(x for x, _ in stubs)[:400]))

    # Launch.
    L = ["# !%s.Launch: read by !UnixGUI's launcher (Doc.Plans.Packages 9.1).  Made by" % name,
         "# mkdebapp from %s %s %s, unchanged; the Debian libraries" % (whose, a.package, top["Version"]),
         "# it needs that RiscOS-64 does not give are in lib.", "prepare() {",
         "  export LD_LIBRARY_PATH=$A/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"]
    if preload:
        L += ["  # Debian's C++ runtime (and debcompat, what it needs of the C library) bound",
              "  # first: some of our libraries carry a copy of our own C++ runtime.",
              '  export LD_PRELOAD="%s"' % " ".join(preload)]
    for v in env_vars:
        L.append("  export %s" % v)
    if pyver and os.path.isdir(os.path.join(A, "lib", "python" + pyver)):
        L += ["  # Python inside the program (libpython%s): Debian's standard library and" % pyver,
              "  # modules are the application's (lib/python%s, lib/python3/dist-packages)." % pyver,
              "  export PYTHONHOME=$A"]
        note("Python inside the program (libpython%s): its library carried, PYTHONHOME=$A" % pyver)
    if flags["sdl"]:
        L.append("  export SDL_VIDEODRIVER=wayland")
        if flags["gl"]:
            L.append("  unset SDL_RENDER_DRIVER")
    if flags["openal"]:
        L.append("  export ALSOFT_DRIVERS=port   # openal-soft's PortAudio backend, on SoundStream")
    for q in ("qt5", "qt6"):
        if flags[q]:
            L += ["  export QT_QPA_PLATFORM=wayland QT_PLUGIN_PATH=$A/lib/%s/plugins" % q,
                  "  export QT_QPA_PLATFORM_PLUGIN_PATH=$A/lib/%s/plugins/platforms" % q,
                  "  export QML2_IMPORT_PATH=$A/lib/%s/qml QML_IMPORT_PATH=$A/lib/%s/qml" % (q, q),
                  "  export QT_XKB_CONFIG_ROOT=${XKB_CONFIG_ROOT:-/opt/unixgui/share/xkb} QT_ACCESSIBILITY=0",
                  "  export QT_QUICK_BACKEND=software QT_WAYLAND_DISABLE_WINDOWDECORATION=0"]
    if flags["gtk4"]:
        L.append("  export GSK_RENDERER=cairo GDK_DISABLE=gl,vulkan")
    if flags["alsa"] and os.path.exists(os.path.join(A, "share/alsa/alsa.conf")):
        # Debian's ALSA library reads /usr/share/alsa/alsa.conf, which is not
        # here (share/alsa is not mapped: a system directory); without it
        # Debian's PortAudio asserts as it lists devices (Xournal++ on the
        # Pinebook, 25/11/2026).  !UnixGUI's launcher then adds its own
        # share/alsa/riscos.conf after it, making ALSA's default device the
        # pulse plugin on our libpulse (05/12/2026, LinuxBinaries 6.2).
        L.append("  export ALSA_CONFIG_PATH=$A/share/alsa/alsa.conf ALSA_CONFIG_DIR=$A/share/alsa")
    if terminal:
        L.append("  export TERMINFO_DIRS=$A/share/terminfo${TERMINFO_DIRS:+:$TERMINFO_DIRS}")
    if flags["webkit"]:
        # WebKitGTK sandboxes its web processes with bubblewrap (not here)
        # and composites through GL and DMA-BUF: neither, as Firefox runs.
        L += ["  export WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 WEBKIT_DISABLE_COMPOSITING_MODE=1",
              "  export WEBKIT_DISABLE_DMABUF_RENDERER=1"]
    if flags["webengine"]:
        # Qt WebEngine is Chromium: no sandbox (Chromium's needs Linux
        # namespaces), no GPU process, as !Chromium runs.
        L += ["  export QTWEBENGINE_DISABLE_SANDBOX=1",
              '  export QTWEBENGINE_CHROMIUM_FLAGS="--no-sandbox --disable-gpu --no-zygote"']
        # Its helper program and data where the application carries them:
        # Qt looks in /usr/lib/qt6/libexec and /usr/share/qt6, which are not
        # mapped (Qt's directories go by environment variables), and ended
        # with "could not find QtWebEngineProcess" (Falkon, 14/12/2026).
        for q in ("qt6", "qt5"):
            for lx in ("lib/usrlib-%s/libexec" % q, "lib/%s/libexec" % q, "libexec/%s" % q):
                if os.path.exists(os.path.join(A, lx, "QtWebEngineProcess")):
                    L.append("  export QTWEBENGINEPROCESS_PATH=$A/%s/QtWebEngineProcess" % lx)
                    break
            if os.path.isdir(os.path.join(A, "share", q, "resources")):
                L.append("  export QTWEBENGINE_RESOURCES_PATH=$A/share/%s/resources" % q)
            if os.path.isdir(os.path.join(A, "share", q, "translations", "qtwebengine_locales")):
                L.append("  export QTWEBENGINE_LOCALES_PATH=$A/share/%s/translations/qtwebengine_locales" % q)
    if flags["gst"]:
        L += ["  export GST_PLUGIN_SYSTEM_PATH_1_0=$A/lib/gstreamer-1.0 GST_REGISTRY_1_0=$XDG_CACHE_HOME/gst-registry.bin",
              "  [ -x $A/lib/gstreamer1.0/gstreamer-1.0/gst-plugin-scanner ] && export GST_PLUGIN_SCANNER_1_0=$A/lib/gstreamer1.0/gstreamer-1.0/gst-plugin-scanner"]
    if flags["mozilla"]:
        L += ["  export MOZ_ENABLE_WAYLAND=1 MOZ_CRASHREPORTER_DISABLE=1 MOZ_DISABLE_WAYLAND_PROXY=1",
              "  export MOZ_DISABLE_CONTENT_SANDBOX=1 MOZ_DISABLE_GMP_SANDBOX=1 MOZ_DISABLE_RDD_SANDBOX=1",
              "  export MOZ_DISABLE_SOCKET_PROCESS_SANDBOX=1 MOZ_DISABLE_UTILITY_SANDBOX=1 MOZ_DISABLE_GPU_SANDBOX=1",
              "  export LIBGL_ALWAYS_SOFTWARE=1 MOZ_WEBRENDER=0"]
    # X11 through Xwayland (the WaylandServer starts it at the first X
    # client, Doc.Plans.Wayland 16): for a program with no Wayland toolkit,
    # or one whose quirks say X11=yes (VLC's Qt interface and FreetuxTV's
    # embedded video need X); else no DISPLAY, so a toolkit that can do
    # both takes Wayland.
    L += ["  export NO_AT_BRIDGE=1",
          '  if [ "${X11:-no}" = yes ]; then',
          "    export DISPLAY=${XWAYLAND_DISPLAY:-:0} QT_QPA_PLATFORM=xcb GDK_BACKEND=x11",
          "    # EGL is told its native display is X: our libEGL is Mesa built for",
          "    # Wayland alone, which took the Xlib Display an X program gives",
          "    # eglGetDisplay for a wl_display and crashed in eglInitialize (Qt 5's",
          "    # xcb EGL integration, then VLC's own egl_x11, 08/12/2026).  Told so,",
          "    # eglInitialize fails (no X platform is built) and the program draws",
          "    # without OpenGL.",
          "    export EGL_PLATFORM=x11",
          "    unset SDL_VIDEODRIVER",
          "    # Libraries for X alone (lib/x11: Debian's GTK 3 and cairo), first, and",
          "    # preloaded before everything else: libepoxyglx.so, the GLX names our",
          "    # libepoxy lacks, and the libraries themselves, so that what they define",
          "    # (cairo's Xlib surfaces) is theirs and not libdebstubs.so's stub of it.",
          "    if [ -d $A/lib/x11 ]; then",
          "      export LD_LIBRARY_PATH=$A/lib/x11:$LD_LIBRARY_PATH",
          "      p=; for l in $A/lib/x11/libepoxyglx.so $A/lib/x11/lib*.so.[0-9]*; do [ -f $l ] && p=\"$p $l\"; done",
          '      export LD_PRELOAD="${p# }${LD_PRELOAD:+ $LD_PRELOAD}"',
          "      # lib/x11's own libdebstubs.so, without the stubs of what lib/x11 defines",
          "      # (cairo_xlib_surface_create: the application's, preloaded, hid cairo's).",
          "      if [ -f $A/lib/x11/libdebstubs.so ]; then",
          "        p=; for l in $LD_PRELOAD; do [ \"$l\" = $A/lib/libdebstubs.so ] && l=$A/lib/x11/libdebstubs.so; p=\"$p $l\"; done",
          '        export LD_PRELOAD="${p# }"',
          "      fi",
          "    fi",
          "  else",
          "    unset DISPLAY",
          "  fi", "}"]
    if x11_only:
        L.insert(L.index("prepare() {"), "X11=yes")
    if gtk_x11:
        # Only with an X display (the WaylandServer publishes
        # PosixEnv$XWAYLAND_DISPLAY); the launcher says so in the log if not.
        i = L.index("prepare() {")
        L[i:i] = ["# GTK 3 on X, through the WaylandServer's Xwayland (lib/x11).",
                  '[ -n "$XWAYLAND_DISPLAY" ] && X11=yes']
        if forced:
            L[i + 2:i + 2] = ['[ -n "$XWAYLAND_DISPLAY" ] || echo "%s: the program sets GDK_BACKEND=x11 itself and '
                              'there is no X display (PosixEnv\\$XWAYLAND_DISPLAY): it cannot open a window"' % name]
    if flags["electron"]:
        L += ["start() {", '  "$BIN" --no-sandbox --ozone-platform=wayland --disable-gpu --no-zygote "$@"', "}"]
    q = os.path.join(HERE, "quirks", a.package)
    if os.path.isfile(os.path.join(q, "Prepare")):
        # Lines for the end of prepare(), which the launcher calls with HOME
        # and the XDG places settled (the Launch itself is read before).
        i = L.index("}", L.index("prepare() {"))
        L[i:i] = ["  # quirks/%s/Prepare (mkdebapp)" % a.package] + \
                 ["  " + x if x else x for x in open(os.path.join(q, "Prepare")).read().rstrip("\n").split("\n")]
        note("quirks: quirks/%s/Prepare" % a.package)
    if os.path.isfile(os.path.join(q, "Launch")):
        L += ["", "# quirks/%s (mkdebapp)" % a.package] + open(os.path.join(q, "Launch")).read().rstrip("\n").split("\n")
        note("quirks: quirks/%s/Launch" % a.package)
    if os.path.isdir(os.path.join(q, "files")):
        shutil.copytree(os.path.join(q, "files"), A, dirs_exist_ok=True)
        note("quirks: quirks/%s/files" % a.package)
    open(os.path.join(A, "Launch"), "w").write("\n".join(L) + "\n")

    # 7. !Boot, !Run, !Help, the sprites, Copyright.
    desc = top.get("Description", "")
    comment = keys.get("Comment") or desc
    mt = mime_types()
    types = []
    for m in keys.get("MimeType", "").split(";"):
        t = mt.get(m.strip().lower())
        if t and t not in ("FFF", "FFD", "FFE") and t not in types:
            types.append(t)
    B = ["| !%s.!Boot: its icon, the runtime the Unix desktop programs share" % name,
         "| (!Boot.Resources.!UnixGUI) if the Filer has not seen it yet, and where",
         "| the directories its programs name (Debian's paths) are.  Made by mkdebapp.",
         "Set %s$Dir <Obey$Dir>" % name, purepy.paper_boot_line(),
         'If "<UnixGUI$Dir>" = "" Then IfThere <Boot$Dir>.Resources.!UnixGUI.!Boot Then /<Boot$Dir>.Resources.!UnixGUI.!Boot']
    if maps:
        B.append("| Debian's places for its data, compiled into its programs (Kernel c.ospath).")
        for posix in sorted(maps):
            B.append("Set UnixFS$%s <Obey$Dir>.%s" % (posix, maps[posix]))
    if types:
        B += ["| File types it opens, from its entry's MimeType: claimed only if no other",
              "| application has."]
        for t in types:
            B.append('If "<Alias$@RunType_%s>" = "" Then Set Alias$@RunType_%s Run <%s$Dir>.!Run %%%%*0' % (t, t, name))
    open(os.path.join(A, "!Boot,feb"), "w").write("\n".join(B) + "\n")
    R = ["| !%s.!Run: %s" % (name, comment[:70]),
         "| %s %s %s, unchanged, run on CLib's glibc front door" % (whose[0].upper() + whose[1:], a.package, top["Version"]),
         "| and the shared libraries in !Unix.lib, !UnixGUI.lib and its own lib,",
         "| through !UnixGUI's launcher (its output goes to %s.log).  Made by mkdebapp." % name,
         "/<Obey$Dir>.!Boot",
         'If "<UnixGUI$Dir>" = "" Then Error %s needs !UnixGUI in !Boot.Resources (the Unix desktop runtime).' % name,
         "Set Alias$%s_Start WimpTask Sh /opt/unixgui/launch <%s$Dir> %s %s %%%%*0" % (name, name, name, prog),
         "%s_Start %%*0" % name, "Unset Alias$%s_Start" % name]
    open(os.path.join(A, "!Run,feb"), "w").write("\n".join(R) + "\n")
    ctl = control[0] or purepy.deb_control(ar.deb(a.package))
    long = "\n".join(l[1:] for l in ctl.split("\nDescription:", 1)[-1].split("\n")[1:] if l.startswith(" "))
    long = re.sub(r"(?m)^\.$", "", long).strip()
    H = ["%s" % keys.get("Name", name), "", comment, "", long, "",
         ("This is its maker's own arm64 build (%s %s, from a .deb file, not" if deb else
          "This is Debian 13's own arm64 build (%s %s), unchanged,") % (a.package, top["Version"]),
         "Debian's archive), unchanged, under its maker's licence," if deb else None,
         "with the Debian libraries it needs that RiscOS-64 does not give in its",
         "lib directory.  It runs on the desktop's Wayland server; what it prints",
         "goes to %s.log in your runtime directory." % name, "",
         "Its licences, and those of every Debian package it carries, are in",
         "Copyright."]
    open(os.path.join(A, "!Help,fff"), "w").write("\n".join(l for l in H if l is not None) + "\n")
    png = icon_png(root, keys.get("Icon", a.package), work)
    if png:
        try:
            purepy.sprites("!" + name.lower(), png, A)
            # Paper's family in Modern (purepy.paper_sprites): the theme's
            # tile for a kind of program it draws, else the icon on one.
            purepy.paper_sprites("!" + name.lower(), purepy.png_read(png), A, keys.get("Icon"),
                                 PAPER_THEME if os.path.isdir(PAPER_THEME) else None)
        except Exception as e:  # noqa: BLE001
            note("the icon %s could not be made into sprites: %s" % (png, e))
    else:
        note("no icon found for %s: no sprites" % keys.get("Icon"))
    with open(os.path.join(A, "Copyright,fff"), "w", encoding="utf-8") as f:
        for n in sorted(order):
            p = resolve(root, os.path.join(root, "usr/share/doc", n, "copyright"))
            if p and os.path.isfile(p):
                f.write("==== Debian package %s %s ====\n\n" % (n, ar.pk[n]["Version"]))
                f.write(open(p, encoding="utf-8", errors="replace").read())
                f.write("\n")
    with open(os.path.join(A, "DebianPackages"), "w") as f:
        f.write("# The Debian 13 (trixie) arm64 packages in this application (mkdebapp).\n")
        for n in sorted(order):
            f.write("%s %s\n" % (n, ar.pk[n]["Version"]))
    # x bits: programs and scripts with them in the package keep them
    # (copy2); everything else readable by all.
    for dp, dn, fn in os.walk(A):
        os.chmod(dp, 0o755)
        for f in fn:
            p = os.path.join(dp, f)
            m = os.stat(p).st_mode
            os.chmod(p, 0o755 if m & 0o111 else 0o644)

    # 8. Report and tar.
    size = sum(os.path.getsize(p) for p in app_files if os.path.exists(p)) >> 20
    rep = os.path.join(os.path.abspath(a.out), name + ".report")
    with open(rep, "w") as f:
        f.write("mkdebapp %s -> !%s (%d MB, %d files) %s\n" % (a.package, name, size, len(app_files), time.strftime("%d/%m/%Y %H:%M")))
        for line in notes:
            f.write(line + "\n")
        f.write("flags: %s\n" % " ".join(k for k, v in flags.items() if v))
        f.write("libraries kept (%d): %s\n" % (len(kept), " ".join(sorted(kept))))
        used = sorted((set(needed) & provided) | set(dropped))
        f.write("ours used (%d): %s\n" % (len(used), " ".join(used)))
        f.write("UnixFS$ maps: %s\n" % " ".join("%s=%s" % kv for kv in sorted(maps.items())))
        f.write("packages (%d):\n" % len(order))
        for n in sorted(order):
            f.write("  %s %s <- %s\n" % (n, ar.pk[n]["Version"], why.get(n, "?")))
    say("!%s: %d MB, %d files; report %s" % (name, size, len(app_files), rep))
    for line in notes:
        if line.startswith(("MISSING", "X11", "asks", "Qt without", "program ", "the program needs")):
            say("  " + line[:200])
    if not a.no_tar:
        tx = os.path.join(os.path.abspath(a.out), name + ".txz")
        with open(tx + ".part", "wb") as o:
            t = subprocess.Popen(["tar", "-C", os.path.abspath(a.out), "--owner=0", "--group=0", "-cf", "-", "!" + name],
                                 stdout=subprocess.PIPE)
            run(["xz", "-T0", "-6"], stdin=t.stdout, stdout=o)
            if t.wait():
                die("tar failed")
        os.replace(tx + ".part", tx)
        say("%s: %d MB" % (tx, os.path.getsize(tx) >> 20))
        if not a.keep_tree:
            shutil.rmtree(A)
    if not a.work:
        shutil.rmtree(work, ignore_errors=True)
    private = set(CXX_SONAMES) | {so for so, _, _ in borrowed} | set(aliases) | \
        {"libdebcompat.so", "libdebstubs.so", "libcups.so.2"}
    return {"name": name, "dir": A, "package": a.package, "version": top["Version"], "report": rep,
            "packages": {n: ar.pk[n]["Version"] for n in order},
            "shared": sorted(so for so in kept if so not in private), "flags": flags}


if __name__ == "__main__":
    main()
