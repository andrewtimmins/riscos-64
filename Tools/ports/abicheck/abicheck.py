#!/usr/bin/env python3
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
"""abicheck: static ABI coverage of Debian 13 arm64 packages on RiscOS-64's
Linux runtime (Debian 13 trixie arm64, as the AppStore installs it).

Two modes: "current" resolves against a runtime index (CLib, !Unix.lib,
!UnixGUI.lib and its shared lib/aarch64-linux-gnu, the AppStore's compat
objects and libdebstubs) with debcore's skip list; "debian" takes Debian's
own shared object for everything but glibc's sonames, which are CLib's, so
what remains is CLib's glibc ABI alone.  Symbols are found by name in the
whole load set (our loader's lookup ignores versions), and every GLIBC_x
version an object needs from glibc's sonames must be one CLib defines (the
loader refuses the object otherwise: dynlink.c check_glibc_versions).

  abicheck.py runtime OUT.json ROLE=DIR...    index a runtime (ELF ABI + manifest)
  abicheck.py manifest DIR...                 md5 size name, one file a line
  abicheck.py compare A B                     two manifests (or runtime indexes); exit 1 if they differ
  abicheck.py run --runtime R.json --out DIR [--catalogue] [--popcon N] [PKG...]
  abicheck.py report DIR                      Report.md from a run's results

Nothing downloaded is ever run: .debs are read as data (Python's tarfile
and lzma, our ELF reader), each package's ABI kept as JSON in its own
directory under the cache, the .deb deleted."""

import gzip
import hashlib
import io
import json
import os
import re
import sys
import tarfile
import time
import urllib.request
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import elfabi  # noqa: E402

TREE = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(TREE, "Tools", "build"))
import r64home  # noqa: E402
MKDEB = os.path.join(TREE, "Ports", "apps", "mkdebapp")
PORTS_CACHE = r64home.ports_cache(TREE)
CACHE = os.environ.get("ABICHECK_CACHE") or os.path.join(PORTS_CACHE, "debian-abi")
DEBCACHE = os.path.join(PORTS_CACHE, "debian-trixie-arm64")
CACHE_LIMIT = int(os.environ.get("ABICHECK_CACHE_GB", "20")) << 30

CLIB_SONAMES = ("libc.so.6", "libm.so.6", "libpthread.so.0", "libdl.so.2", "librt.so.1", "libutil.so.1",
                "libanl.so.1", "libresolv.so.2", "ld-linux-aarch64.so.1", "libc.so")
CXX_SONAMES = ("libstdc++.so.6", "libgcc_s.so.1")
STD_DIRS = ("/lib/aarch64-linux-gnu", "/usr/lib/aarch64-linux-gnu", "/lib", "/usr/lib")
PROG_DIRS = ("usr/bin/", "usr/games/", "usr/sbin/", "bin/", "sbin/", "usr/libexec/")
SECTIONS = ("x11", "gnome", "kde", "graphics", "sound", "video", "editors", "games", "web", "utils",
            "office", "devel", "net", "science", "math", "text", "misc", "education", "electronics", "hamradio")


def say(*a):
    print(*a, file=sys.stderr, flush=True)


def debcore():
    sys.path.insert(0, MKDEB)
    import debcore as d
    return d


# ---- runtime index and manifests --------------------------------------------

def host_name(leaf):
    """A RISC OS leaf as fetched (",xxx" type, "/" for ".") as its Linux name."""
    leaf = re.sub(r",[0-9a-fA-F]{3}$", "", leaf)
    return leaf.replace("/", ".")


def walk(d):
    for dp, dn, fns in os.walk(d):
        dn.sort()
        for f in sorted(fns):
            p = os.path.join(dp, f)
            if os.path.isfile(p) and not os.path.islink(p) and not f.endswith(".part"):
                yield p, os.path.relpath(p, d)


def md5(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def manifest(dirs):
    out = []
    for d in dirs:
        tag = ""
        if "=" in d:
            tag, d = d.split("=", 1)
            tag += ":"
        for p, rel in walk(d):
            out.append((tag + "/".join(host_name(x) for x in rel.split(os.sep)), os.path.getsize(p), md5(p)))
    return out


def cmd_manifest(args):
    for name, size, h in manifest(args):
        print("%s %d %s" % (h, size, name))


def read_manifest(path):
    if path.endswith(".json"):
        return {m[0]: (m[1], m[2]) for m in json.load(open(path))["manifest"]}
    out = {}
    for line in open(path):
        f = line.rstrip("\n").split(" ", 2)
        if len(f) == 3:
            out[f[2]] = (int(f[1]), f[0])
    return out


def cmd_compare(args):
    a, b = read_manifest(args[0]), read_manifest(args[1])
    diff = 0
    for n in sorted(set(a) | set(b)):
        if n not in b:
            print("only in %s: %s" % (args[0], n)); diff += 1
        elif n not in a:
            print("only in %s: %s" % (args[1], n)); diff += 1
        elif a[n] != b[n]:
            print("differs: %s (%d %s, %d %s)" % (n, a[n][0], a[n][1], b[n][0], b[n][1])); diff += 1
    print("%d files compared, %d differences" % (len(set(a) | set(b)), diff))
    return 1 if diff else 0


def cmd_runtime(args):
    """OUT.json ROLE=DIR...: role clib (CLib's libc.so), unix, unixgui,
    shared (the AppStore's lib/aarch64-linux-gnu), compat (libdebstubs and
    the AppStore's compat objects).  The first file to give a soname wins,
    so name newer copies first."""
    out, objs, man = args[0], {}, []
    for spec in args[1:]:
        role, d = spec.split("=", 1)
        files = [(d, os.path.basename(d))] if os.path.isfile(d) else [(p, r) for p, r in walk(d)]
        for p, rel in files:
            name = "/".join(host_name(x) for x in rel.split(os.sep))
            man.append(("%s:%s" % (role, name), os.path.getsize(p), md5(p)))
            with open(p, "rb") as f:
                if f.read(4) != b"\x7fELF":
                    continue
            e = elfabi.parse(open(p, "rb").read())
            if not e or e["type"] != "DYN":
                continue
            leaf = os.path.basename(name)
            for key in {e["soname"] or leaf, leaf}:
                if key not in objs:
                    objs[key] = {"role": role, "path": p, "soname": e["soname"], "needed": e["needed"],
                                 "verdef": e["verdef"], "defs": sorted(e["defs"]),
                                 "undefs": e["undefs"], "runpath": e["runpath"] + e["rpath"]}
    json.dump({"made": time.strftime("%d/%m/%Y %H:%M"), "dirs": args[1:], "objects": objs, "manifest": man},
              open(out, "w"))
    say("%d shared objects, %d files" % (len(objs), len(man)))


# ---- Debian packages: fetch once, keep the ABI ------------------------------

def pkg_json(fi):
    n = fi["Package"]
    return os.path.join(CACHE, "pkg", n, os.path.basename(fi["Filename"]) + ".json")


def read_deb(data):
    """{files: {path: abi}, links: {path: target}, all: [paths], scripts: {path: shebang}}."""
    if data[:8] != b"!<arch>\n":
        raise ValueError("not a .deb")
    o, files, links, allp, scripts = 8, {}, {}, [], {}
    while o + 60 <= len(data):
        h = data[o:o + 60]
        name = h[:16].decode("ascii", "replace").strip().rstrip("/")
        size = int(h[48:58].decode().strip())
        body = data[o + 60:o + 60 + size]
        o += 60 + size + (size & 1)
        if not name.startswith("data.tar"):
            continue
        if name.endswith(".xz"):
            mode = "r:xz"
        elif name.endswith(".gz"):
            mode = "r:gz"
        elif name.endswith(".tar"):
            mode = "r:"
        else:
            raise ValueError("cannot read " + name)
        with tarfile.open(fileobj=io.BytesIO(body), mode=mode) as t:
            for m in t:
                p = m.name.lstrip("./")
                if not p or m.isdir():
                    continue
                allp.append(p)
                if m.issym():
                    links[p] = m.linkname
                elif m.islnk():
                    links[p] = "/" + m.linkname.lstrip("./")
                elif m.isfile():
                    f = t.extractfile(m)
                    head = f.read(4)
                    if head == b"\x7fELF":
                        e = elfabi.parse(head + f.read())
                        if e:
                            e["defs"] = sorted(e["defs"])
                            files[p] = e
                    elif head[:2] == b"#!" and p.startswith(PROG_DIRS):
                        scripts[p] = (head + f.read(200)).split(b"\n")[0][2:].decode("utf-8", "replace").strip()
    return {"files": files, "links": links, "all": allp, "scripts": scripts}


def fetch_one(item):
    """(package, url, sha256, json path): the .deb fetched (or taken from
    mkdebapp's cache), checked, read, deleted."""
    n, url, sha, out = item
    if os.path.exists(out):
        return n, "cached"
    os.makedirs(os.path.dirname(out), exist_ok=True)
    local = os.path.join(DEBCACHE, os.path.basename(url))
    data = None
    if os.path.exists(local):
        data = open(local, "rb").read()
        if hashlib.sha256(data).hexdigest() != sha:
            data = None
    err = None
    for attempt in range(3):
        if data is not None:
            break
        try:
            with urllib.request.urlopen(url, timeout=300) as r:
                data = r.read()
            if hashlib.sha256(data).hexdigest() != sha:
                err, data = "SHA256 mismatch", None
        except Exception as e:  # noqa: BLE001 (network: try again)
            err, data = repr(e)[:200], None
            time.sleep(2 + attempt * 5)
    if data is None:
        return n, "fetch failed: %s" % err
    try:
        r = read_deb(data)
    except Exception as e:  # noqa: BLE001 (untrusted data)
        r = {"error": repr(e)[:300], "files": {}, "links": {}, "all": [], "scripts": {}}
    r["size"] = len(data)
    json.dump(r, open(out + ".part", "w"))
    os.replace(out + ".part", out)
    return n, "ok %d ELF" % len(r["files"])


def cache_size():
    t = 0
    for dp, dn, fns in os.walk(CACHE):
        for f in fns:
            try:
                t += os.path.getsize(os.path.join(dp, f))
            except OSError:
                pass
    return t


class Debian:
    def __init__(self):
        self.dc = debcore()
        self.ar = self.dc.Archive()
        self.stop, self.skips = self.dc.stops_and_skips(self.ar)
        self.pats = [re.compile(x) for x in self.skips]
        self._pk = {}
        self.sopaths = self.load_contents()

    def skipped(self, n):
        return any(p.fullmatch(n) for p in self.pats)

    def load_contents(self):
        """Every shared object path in trixie main -> its packages (from
        Contents-arm64, kept as JSON)."""
        idx = os.path.join(CACHE, "index")
        os.makedirs(idx, exist_ok=True)
        out = os.path.join(idx, "sopaths.json")
        if os.path.exists(out) and time.time() - os.path.getmtime(out) < 7 * 86400:
            return json.load(open(out))
        sums, _ = self.dc.release("trixie", self.dc.MIRROR, False)
        p = os.path.join(idx, "Contents-arm64.gz")
        self.dc.fetch("%s/dists/trixie/main/Contents-arm64.gz" % self.dc.MIRROR, p)
        if self.dc.sha256(p) != sums.get("main/Contents-arm64.gz"):
            raise SystemExit("Contents-arm64.gz does not match trixie's InRelease")
        m = {}
        rx = re.compile(r"^(\S+\.so(?:\.[0-9][^/\s]*)?)\s+(\S+)$")
        with gzip.open(p, "rt", encoding="utf-8", errors="replace") as f:
            for line in f:
                if ".so" not in line:
                    continue
                r = rx.match(line)
                if r:
                    path = "/" + r.group(1)
                    m.setdefault(os.path.basename(path), []).append(
                        [path, [x.split("/")[-1] for x in r.group(2).split(",")]])
        json.dump(m, open(out, "w"))
        os.remove(p)
        return m

    def fi(self, n):
        return self.ar.pk.get(n)

    def item(self, n):
        fi = self.ar.pk[n]
        return (n, self.ar.base[n] + "/" + fi["Filename"], fi["SHA256"], pkg_json(fi))

    def have(self, n):
        fi = self.ar.pk.get(n)
        return fi is None or fi["Filename"].endswith("_all.deb") or os.path.exists(pkg_json(fi))

    def pkg(self, n):
        """The package's scanned ABI, None if not scanned yet; {} for an
        architecture-independent one."""
        if n in self._pk:
            return self._pk[n]
        fi = self.ar.pk.get(n)
        if fi is None or fi["Filename"].endswith("_all.deb"):
            r = {"files": {}, "links": {}, "all": [], "scripts": {}}
        elif os.path.exists(pkg_json(fi)):
            r = json.load(open(pkg_json(fi)))
            for e in r["files"].values():
                e["defs"] = frozenset(e["defs"])
        else:
            return None
        self._pk[n] = r
        return r

    def fetch(self, names, jobs=8):
        todo = sorted({n for n in names if not self.have(n)},
                      key=lambda n: -int(self.ar.pk[n].get("Size", 0)))
        if not todo:
            return
        mb = sum(int(self.ar.pk[n].get("Size", 0)) for n in todo) >> 20
        say("fetching %d packages (%d MB, read and deleted)" % (len(todo), mb))
        if cache_size() > CACHE_LIMIT:
            raise SystemExit("cache %s is over its limit" % CACHE)
        done = 0
        with Pool(jobs) as pool:
            for n, st in pool.imap_unordered(fetch_one, [self.item(n) for n in todo]):
                done += 1
                if not st.startswith(("ok", "cached")) or done % 100 == 0:
                    say("  %d/%d %s %s" % (done, len(todo), n, st))

    def depends(self, n):
        out = []
        fi = self.ar.pk.get(n)
        if not fi:
            return out
        for d in re.split(r",\s*", fi.get("Pre-Depends", "") + "," + fi.get("Depends", "")):
            alts = [a.strip().split()[0].split(":")[0] for a in d.split("|") if a.strip()]
            if alts:
                out.append(alts)
        return out

    def source(self, n):
        fi = self.ar.pk.get(n) or {}
        return (fi.get("Source") or n).split()[0]


# ---- one package, one mode ---------------------------------------------------

X_ONLY = {"libgtk-x11-2.0.so.0": "GTK 2", "libgdk-x11-2.0.so.0": "GTK 2", "libXm.so.4": "Motif",
          "libXaw.so.7": "Xaw", "libXt.so.6": "Xt", "libfltk.so.1.3": "FLTK 1.3", "libtk8.6.so": "Tk",
          "libforms.so.2": "XForms", "libgnustep-gui.so.0.32": "GNUstep", "liballeg.so.4.4": "Allegro 4",
          "libwx_gtk2u_core-3.2.so.0": "wxGTK 2", "libglut.so.3.12": "freeglut (GLX)", "libglut.so.3": "freeglut (GLX)"}
WAYLAND_OK = {"libgtk-3.so.0": "GTK 3", "libgtk-4.so.1": "GTK 4", "libQt5Gui.so.5": "Qt 5", "libQt6Gui.so.6": "Qt 6",
              "libSDL2-2.0.so.0": "SDL 2", "libSDL3.so.0": "SDL 3", "libelementary.so.1": "EFL",
              "libfltk.so.1.4": "FLTK 1.4", "libwayland-client.so.0": "Wayland", "libglfw.so.3": "GLFW"}
GL_ANY = ("libEGL.so.1", "libGL.so.1", "libGLESv2.so.2", "libOpenGL.so.0", "libGLX.so.0", "libepoxy.so.0")
FEATURES = (("libvulkan.so.1", "Vulkan"), ("libpython3.13.so.1.0", "embedded Python 3.13"),
            ("libQt5WebEngineCore.so.5", "Qt WebEngine"), ("libQt6WebEngineCore.so.6", "Qt WebEngine"),
            ("libwebkit2gtk-4.1.so.0", "WebKitGTK"), ("libwebkitgtk-6.0.so.4", "WebKitGTK 6"),
            ("libgstreamer-1.0.so.0", "GStreamer"), ("libmozjs-128.so.0", "SpiderMonkey"),
            ("libgjs.so.0", "GJS"), ("libjvm.so", "Java"), ("libmonosgen-2.0.so.1", "Mono"))


class Checker:
    def __init__(self, deb, runtime, mode):
        self.deb, self.mode = deb, mode
        self.rt = runtime["objects"]
        clib = [o for o in self.rt.values() if o["role"] == "clib"]
        if not clib:
            raise SystemExit("the runtime index has no clib=libc.so")
        self.clib = clib[0]
        self.clib_defs = frozenset(self.clib["defs"])
        self.clib_vers = set(self.clib["verdef"])
        self.stubs = set()
        self.compat_defs = set()
        for o in self.rt.values():
            if o["role"] == "compat":
                (self.stubs if "debstubs" in o["path"] else self.compat_defs).update(o["defs"])
        self._rtdefs = {}
        self.missing_pkgs = set()

    # The sonames our runtime has (current mode), by name; Debian's own
    # C++ runtime goes with a C++ program (mkdebapp).
    def ours(self, so):
        if self.mode != "current" or so in CXX_SONAMES:
            return None
        o = self.rt.get(so)
        return o if o and o["role"] != "clib" else None

    def candidates(self, path):
        """Packages that ship this file path, by Contents."""
        out = []
        for p, pk in self.deb.sopaths.get(os.path.basename(path), []):
            if p == path:
                out += pk
        return out

    def resolve(self, so, obj_path, rpath, loaded, closure):
        """(kind, where): clib | ours | (pkg, path) | None, and a note."""
        if so in CLIB_SONAMES:
            return (("clib", so), None)
        o = self.ours(so)
        if o:
            return (("ours", so), None)
        dirs = []
        for r in rpath:
            dirs.append(os.path.normpath(r.replace("$ORIGIN", os.path.dirname("/" + obj_path))
                                         .replace("${ORIGIN}", os.path.dirname("/" + obj_path))))
        private = set(dirs) - set(STD_DIRS)
        for d in dirs + list(STD_DIRS):
            path = os.path.join(d, so)
            # already loaded packages first, then the application's closure
            for n in loaded:
                pk = self.deb.pkg(n)
                if pk and (path.lstrip("/") in pk["files"] or path.lstrip("/") in pk["links"]):
                    return ((n, path), "private" if d in private else None)
            c = self.candidates(path)
            if c:
                inc = [p for p in c if p in closure]
                n = (inc or sorted(c))[0]
                return ((n, path), "private" if d in private else None)
        # Our loader finds by name in the application's lib (mkdebapp puts
        # private libraries in lib/<x> with LD_LIBRARY_PATH): one in a
        # loaded package anywhere counts.
        for n in loaded:
            pk = self.deb.pkg(n)
            if pk:
                for p in list(pk["files"]) + list(pk["links"]):
                    if os.path.basename(p) == so:
                        return ((n, "/" + p), "private-any")
        return (None, None)

    def file_of(self, n, path):
        """The ELF entry of path in package n, following links."""
        pk = self.deb.pkg(n)
        p = path.lstrip("/")
        for _ in range(8):
            if p in pk["files"]:
                return p, pk["files"][p]
            if p in pk["links"]:
                t = pk["links"][p]
                p = os.path.normpath(os.path.join(os.path.dirname(p), t) if not t.startswith("/") else t.lstrip("/"))
                continue
            break
        return None, None

    def closure(self, app):
        seen, stack = set(), [app]
        while stack:
            n = stack.pop()
            if n in seen or n == "libc6":
                continue
            if n not in self.deb.ar.pk:
                alts = self.deb.ar.prov.get(n, [])
                if not alts:
                    continue
                n = alts[0]
                if n in seen:
                    continue
            seen.add(n)
            for alts in self.deb.depends(n):
                if not any(a in seen for a in alts):
                    stack.append(alts[0])
        return seen

    def own(self, app, closure):
        src = self.deb.source(app)
        return sorted({app} | {n for n in closure if self.deb.source(n) == src})

    def check(self, app):
        """The result, or a set of packages to fetch first."""
        deb = self.deb
        closure = self.closure(app)
        own = self.own(app, closure)
        need = {n for n in own if not deb.have(n)}
        if need:
            return need
        roots, progs, other_progs = [], set(), set()
        for n in own:
            for p, e in deb.pkg(n)["files"].items():
                if e["type"] not in ("DYN", "EXEC") or e.get("machine") not in (183, None):
                    continue
                roots.append((n, p))
                if p.startswith(PROG_DIRS):
                    progs.add((n, p))
                elif e["type"] == "EXEC" or (e["interp"] and not e["soname"] and ".so" not in os.path.basename(p)):
                    other_progs.add((n, p))
        # Programs on the path are what starts; helpers and plug-ins in
        # /usr/lib/<x> only when there is nothing else (Firefox's, LibreOffice's).
        if not progs:
            progs = other_progs
        loaded = list(own)
        objs = {}            # (pkg, path) -> entry
        edges = {}           # (pkg, path) -> [(pkg,path) or ("ours"/"clib", so)]
        missing_so, private_dirs, skipped = {}, {}, {}
        todo = list(roots)
        fetch = set()
        while todo:
            key = todo.pop()
            if key in objs:
                continue
            n, p = key
            pk = deb.pkg(n)
            if pk is None:
                fetch.add(n)
                continue
            rp, e = self.file_of(n, p)
            if e is None:
                continue
            key = (n, rp)
            if key in objs:
                continue
            objs[key] = e
            edges[key] = []
            rpath = e["runpath"] or e["rpath"]
            for so in e["needed"]:
                where, note = self.resolve(so, rp, rpath, loaded, closure)
                if where is None:
                    missing_so.setdefault(so, set()).add(key)
                    continue
                if where[0] in ("clib", "ours"):
                    edges[key].append(where)
                    continue
                m, path = where
                if self.mode == "current" and m not in own and deb.skipped(m):
                    skipped.setdefault(so, (m, set()))[1].add(key)
                if note == "private" and self.mode == "current" and m in deb.stop and m not in own:
                    private_dirs.setdefault(os.path.dirname(path), (m, set()))[1].add(key)
                if m not in loaded:
                    loaded.append(m)
                if deb.pkg(m) is None:
                    fetch.add(m)
                    continue
                edges[key].append((m, path))
                todo.append((m, path))
        if fetch:
            return fetch
        # What a program's start loads: reachable from progs
        start = set()
        stack = [k for k in objs if k in progs]
        while stack:
            k = stack.pop()
            if k in start:
                continue
            start.add(k)
            for t in edges.get(k, []):
                if t[0] in ("clib", "ours"):
                    continue
                rk = (t[0], self.file_of(t[0], t[1])[0])
                if rk in objs:
                    stack.append(rk)
        ours_used = set()
        for k, es in edges.items():
            for t in es:
                if t[0] == "ours":
                    ours_used.add(t[1])
        # the runtime's own dependencies
        stack = list(ours_used)
        while stack:
            so = stack.pop()
            for x in (self.rt.get(so) or {}).get("needed", []):
                if x not in ours_used and self.ours(x):
                    ours_used.add(x)
                    stack.append(x)
        defined = set(self.clib_defs)
        for so in ours_used:
            defined |= set(self.rt[so]["defs"])
        for e in objs.values():
            defined |= e["defs"]
        if self.mode == "current":
            defined |= self.compat_defs
        miss_sym, glibc_ver, stubbed = {}, {}, set()
        for k, e in objs.items():
            for name, ver, vfile, typ, weak in e["undefs"]:
                if weak or name in defined:
                    continue
                if self.mode == "current" and name in self.stubs:
                    stubbed.add(name)
                    continue
                owner = vfile or self.owner_of(name, e["needed"], ours_used)
                miss_sym.setdefault((name, ver or "", owner, typ), set()).add(k)
            for f, vs in e["verneed"].items():
                if f in CLIB_SONAMES:
                    for v in vs:
                        if v not in self.clib_vers and v != "GLIBC_ABI_DT_RELR":
                            glibc_ver.setdefault(v, set()).add(k)
        all_so = {os.path.basename(p) for (_, p) in objs} | {so for (n, p), e in objs.items() for so in e["needed"]}
        tk_x = sorted({v for s, v in X_ONLY.items() if s in all_so})
        tk_w = sorted({v for s, v in WAYLAND_OK.items() if s in all_so})
        x11 = bool({"libX11.so.6", "libxcb.so.1"} & all_so)
        feats = sorted({v for s, v in FEATURES if s in all_so})
        vulkan_only = "libvulkan.so.1" in all_so and not (set(GL_ANY) & all_so)
        qt = [v for v in tk_w if v.startswith("Qt")]
        notes = []
        if tk_x and not tk_w:
            notes.append("X11 toolkit, through Xwayland: " + ", ".join(tk_x))
        elif tk_x:
            notes.append("also loads X11 libraries, through Xwayland: " + ", ".join(tk_x))
        elif x11 and not tk_w:
            notes.append("X11 program, no Wayland toolkit: through Xwayland")
        if vulkan_only:
            notes.append("Vulkan only (no GL/EGL)")
        if qt:
            pl = {"Qt 5": "qtwayland5", "Qt 6": "qt6-wayland"}
            notes.append("Qt: needs the Wayland platform plug-in (%s)" % ", ".join(pl[q] for q in qt))
        deps = {a for alts in deb.depends(app) for a in alts}
        for n in own:
            deps |= {a for alts in deb.depends(n) for a in alts}
        interp = set()
        for n in own:
            for p, sb in deb.pkg(n).get("scripts", {}).items():
                w = sb.split()
                prog = os.path.basename(w[1] if w and w[0].endswith("/env") and len(w) > 1 else (w[0] if w else ""))
                if prog and prog not in ("sh", "bash", "dash"):
                    interp.add(re.sub(r"[0-9.]+$", "", prog) or prog)
        pymods = sorted(d for d in deps if d.startswith("python3-"))
        if "python" in interp or "python3" in deps or pymods:
            notes.append("Python program; Debian modules: %s" % (", ".join(pymods) or "none named"))
        for i in sorted(interp - {"python"}):
            notes.append("script interpreter: %s" % i)
        if not progs:
            notes.append("no ELF program of its own" + (" (scripts only)" if interp else ""))
        def blocks(keys):
            return bool(set(keys) & start)
        gaps = []
        for so, keys in missing_so.items():
            gaps.append({"kind": "soname", "what": so, "start": blocks(keys), "by": sorted("%s:%s" % k for k in keys)[:4]})
        for so, (m, keys) in skipped.items():
            gaps.append({"kind": "skipped", "what": so, "pkg": m, "start": blocks(keys), "by": sorted("%s:%s" % k for k in keys)[:4]})
        for d, (m, keys) in private_dirs.items():
            gaps.append({"kind": "private", "what": d, "pkg": m, "start": blocks(keys), "by": sorted("%s:%s" % k for k in keys)[:4]})
        for v, keys in glibc_ver.items():
            gaps.append({"kind": "glibcver", "what": v, "start": blocks(keys), "by": sorted("%s:%s" % k for k in keys)[:4]})
        for (name, ver, owner, typ), keys in miss_sym.items():
            gaps.append({"kind": "symbol", "what": name, "ver": ver, "owner": owner, "type": typ,
                         "start": blocks(keys), "by": sorted("%s:%s" % k for k in keys)[:4]})
        st = "ok"
        if gaps:
            st = "blocked" if any(g["start"] for g in gaps) else "partial"
        return {"package": app, "version": deb.fi(app)["Version"], "section": deb.fi(app).get("Section", ""),
                "status": st, "programs": len(progs), "objects": len(objs), "ours": sorted(ours_used),
                "packages": sorted(loaded), "gaps": gaps, "stubbed": sorted(stubbed), "notes": notes,
                "toolkits": tk_w + tk_x, "features": feats}

    def owner_of(self, name, needed, ours_used):
        """Which library should give an unversioned name: one of ours
        that is Debian's soname (Debian's copy defines it), else ?."""
        for so in needed:
            if so in CLIB_SONAMES:
                continue
            if so in ours_used:
                d = self.debian_defs(so)
                if d is not None and name in d:
                    return so
        for so in sorted(ours_used):
            d = self.debian_defs(so)
            if d is not None and name in d:
                return so
        return "?"

    def debian_defs(self, so):
        if so in self._rtdefs:
            return self._rtdefs[so]
        pk = sorted(self.deb.ar.sonames.get(so, ()))
        r = None
        if pk:
            p = self.deb.pkg(pk[0])
            if p is None:
                self.missing_pkgs.add(pk[0])
                return None
            r = set()
            for path, e in p["files"].items():
                if e["soname"] == so or os.path.basename(path) == so:
                    r |= e["defs"]
        self._rtdefs[so] = r
        return r


# ---- the run -----------------------------------------------------------------

def catalogue(deb):
    skip = ("-data", "-common", "-doc", "-dbg", "-dev")
    out = []
    for name in sorted(deb.ar.apps):
        fi = deb.ar.pk.get(name)
        if not fi or name.endswith(skip) or fi.get("Section", "").endswith(("libs", "libdevel", "kernel")):
            continue
        out.append(name)
    return out


def popcon(deb, count):
    p = os.path.join(CACHE, "index", "popcon-by_inst.gz")
    if not os.path.exists(p) or time.time() - os.path.getmtime(p) > 7 * 86400:
        with urllib.request.urlopen("https://popcon.debian.org/by_inst.gz", timeout=120) as r:
            open(p + ".part", "wb").write(r.read())
        os.replace(p + ".part", p)
    apps = set(deb.ar.apps)
    out = []
    for line in gzip.open(p, "rt", encoding="utf-8", errors="replace"):
        f = line.split()
        if len(f) < 3 or line.startswith("#") or not f[0].isdigit():
            continue
        n = f[1]
        fi = deb.ar.pk.get(n)
        if not fi or n not in apps or fi["Filename"].endswith("_all.deb") and False:
            continue
        sec = fi.get("Section", "").split("/")[-1]
        if sec not in SECTIONS:
            continue
        if n.endswith(("-data", "-common", "-doc", "-dbg", "-dev")):
            continue
        out.append((n, int(f[0]), int(f[2])))
        if len(out) >= count:
            break
    return out


def cmd_run(args):
    import argparse
    ap = argparse.ArgumentParser(prog="abicheck.py run")
    ap.add_argument("--runtime", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--catalogue", action="store_true")
    ap.add_argument("--popcon", type=int, default=0)
    ap.add_argument("--modes", default="current,debian")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("packages", nargs="*")
    a = ap.parse_args(args)
    deb = Debian()
    rt = json.load(open(a.runtime))
    os.makedirs(a.out, exist_ok=True)
    pop = popcon(deb, a.popcon) if a.popcon else []
    json.dump(pop, open(os.path.join(a.out, "popcon.json"), "w"))
    want = list(a.packages)
    if a.catalogue:
        want += catalogue(deb)
    want += [n for n, _, _ in pop]
    want = sorted(set(w for w in want if w in deb.ar.pk))
    json.dump(want, open(os.path.join(a.out, "packages.json"), "w"))
    say("%d packages" % len(want))
    for mode in a.modes.split(","):
        ch = Checker(deb, rt, mode)
        for rnd in range(14):
            results, fetch = {}, set()
            ch.missing_pkgs, ch._rtdefs = set(), {}
            for n in want:
                r = ch.check(n)
                if isinstance(r, set):
                    fetch |= r
                else:
                    results[n] = r
            fetch |= ch.missing_pkgs
            say("%s round %d: %d done, %d packages to fetch" % (mode, rnd, len(results), len(fetch)))
            if not fetch:
                break
            deb.fetch(fetch, a.jobs)
        # attribution packages fetched late: redo owner where "?"
        json.dump(results, open(os.path.join(a.out, "results-%s.json" % mode), "w"), indent=0)
    say("cache %d MB" % (cache_size() >> 20))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    c, rest = sys.argv[1], sys.argv[2:]
    if c == "manifest":
        cmd_manifest(rest)
    elif c == "compare":
        sys.exit(cmd_compare(rest))
    elif c == "runtime":
        cmd_runtime(rest)
    elif c == "run":
        cmd_run(rest)
    elif c == "report":
        import report
        report.main(rest)
    else:
        print(__doc__)
        sys.exit(2)
