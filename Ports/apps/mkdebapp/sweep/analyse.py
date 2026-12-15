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
# Stage C: per-app classification over closures.json and debsyms/ (sweepenv).
import json, os, re, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
import debcore
HERE = W
ar = debcore.Archive()
stop, skips = debcore.stops_and_skips(ar)
pats = [re.compile(x) for x in skips]
provided = set(debcore.words(os.path.join(MK, "provided")))
COMPAT = {"libcups.so.2"} | {l.split()[0] for l in debcore.words(os.path.join(MK, "borrow"))}
closures = json.load(open(os.path.join(HERE, "closures.json")))
LIBC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "ours-libc.so")
cdef, _ = debcore.dynsyms(LIBC)
CLIBSO = set(debcore.CLIB_SONAMES)

_cache = {}
def deb(n):
    if n in _cache:
        return _cache[n]
    f = ar.pk[n]["Filename"]
    k = os.path.join(SYMS, os.path.basename(f) + ".json")
    r = json.load(open(k)) if os.path.exists(k) else (None if not f.endswith("_all.deb") else [])
    _cache[n] = r
    return r

# What we provide: host copies, else Debian's own package for that soname.
ours_def = {}          # symbol -> soname
ours_needed = {}
for p in sorted(os.listdir(OURS)):
    d, _ = debcore.dynsyms(os.path.join(OURS, p))
    for s in d:
        ours_def.setdefault(s, p)
proxy = []
for so in provided:
    if so in CLIBSO or os.path.exists(os.path.join(OURS, so)):
        continue
    for pk in sorted(ar.sonames.get(so, ())):
        e = deb(pk) or []
        for x in e:
            if x["so"] == so:
                for s in x["def"]:
                    ours_def.setdefault(s, so)
                proxy.append(so)
# compat/cups.c's names (libcups.so.2, printerless)
for m in re.finditer(r"\b((?:cups|ipp|http|ppd)[A-Za-z0-9_]*)\s*\(", open(os.path.join(MK, "compat", "cups.c")).read()):
    ours_def.setdefault(m.group(1), "libcups.so.2")
# Debian's definition of each symbol in provided sonames (attribution only).
deb_prov_def = {}
for so in provided:
    for pk in sorted(ar.sonames.get(so, ())):
        for x in deb(pk) or []:
            if x["so"] == so:
                for s in x["def"]:
                    deb_prov_def.setdefault(s, so)

def own_pkgs(root, order):
    return [n for n in order if n == root or n.startswith(root + "-") or root.startswith(n.split("-")[0] + "-")]

X_TOOLKITS = [("libgtk-x11-2.0.so.0", "GTK 2"), ("libXm.so.4", "Motif"), ("libXaw.so.7", "Xaw"),
              ("libfltk.so.1.3", "FLTK 1.3"), ("libtk8.6.so", "Tk"), ("libgnustep-gui.so.0.32", "GNUstep"),
              ("libgnustep-gui.so.0.31", "GNUstep"), ("liballeg.so.4.4", "Allegro 4"), ("libglut.so.3", "freeglut (GLX)"),
              ("libXt.so.6", "Xt"), ("libforms.so.2", "XForms"), ("libwx_gtk2u_core-3.2.so.0", "wxGTK 2")]
WAYLAND_TK = {"libgtk-3.so.0": "GTK 3", "libgtk-4.so.1": "GTK 4", "libQt5Gui.so.5": "Qt 5", "libQt6Gui.so.6": "Qt 6",
              "libSDL2-2.0.so.0": "SDL 2", "libSDL3.so.0": "SDL 3", "libSDL-1.2.so.0": "SDL 1.2 (sdl12-compat)",
              "libelementary.so.1": "EFL", "libfltk.so.1.4": "FLTK 1.4", "libwayland-client.so.0": "Wayland"}
INTERP = [(re.compile(r"python3(\.\d+)?(-minimal)?$|python3-gi$|python3-tk$"), "Python"),
          (re.compile(r"perl$|lib.*-perl$"), "Perl"), (re.compile(r"ruby(\d|\.)*$"), "Ruby"),
          (re.compile(r"default-jre.*|openjdk-.*-jre.*|java\d*-runtime.*"), "Java"),
          (re.compile(r"mono-runtime.*|libmono-.*|cli-common"), "Mono/.NET"), (re.compile(r"gjs$"), "GJS (JavaScript)"),
          (re.compile(r"nodejs$|electron.*"), "Node/Electron"), (re.compile(r"tk8\.\d|tcl8\.\d|wish"), "Tcl/Tk"),
          (re.compile(r"guile-\d.*"), "Guile"), (re.compile(r"racket$"), "Racket"), (re.compile(r"lua\d.*"), "Lua")]

def depends_names(n):
    out = []
    for d in re.split(r",\s*", ar.pk[n].get("Depends", "")):
        for a in d.split("|"):
            a = a.strip()
            if a:
                out.append(a.split()[0].split(":")[0])
    return out

def analyse(app):
    order = list(closures[app])
    missing_scan = [n for n in order if deb(n) is None]
    # soname pass, as debcore does
    for _ in range(3):
        have = set(provided)
        need = set()
        for n in order:
            for e in deb(n) or []:
                if e["so"]:
                    have.add(e["so"])
                have.add(os.path.basename(e["f"]))
                need |= set(e["needed"])
        more = []
        for so in sorted(need - have - CLIBSO):
            pk = [p for p in sorted(ar.sonames.get(so, set())) if p not in order and p not in stop
                  and not any(x.fullmatch(p) for x in pats)]
            if pk:
                more.append(pk[0])
        if not more:
            break
        o2, _ = debcore.closure(ar, sorted(set(more)), stop | set(order), skips)
        debcore.notes.clear()
        order += o2
        missing_scan += [n for n in o2 if deb(n) is None]
    elves = [(n, e) for n in order for e in (deb(n) or [])]
    sonames = {}
    for n, e in elves:
        if e["so"]:
            sonames.setdefault(e["so"], e)
        sonames.setdefault(os.path.basename(e["f"]), e)
    own = own_pkgs(app, order)
    def is_prog(e):
        f = e["f"]
        b = os.path.basename(f)
        if e["so"] or ".so" in b:
            return False
        if f.startswith(("usr/bin/", "usr/games/", "bin/", "usr/sbin/")):
            return True
        return f.startswith("usr/lib/") and not any(x in f for x in ("plug", "/modules/", "/helpers/", "/backends/"))
    progs = [e for n, e in elves if n in own and is_prog(e)]
    roots = progs or [e for n, e in elves if n in own and not e["so"]]
    own_needed = {x for n, e in elves if n in own for x in e["needed"]}
    seen, stack, trans = set(), [x for e in roots for x in e["needed"]], set()
    core = list(roots)
    while stack:
        so = stack.pop()
        if so in seen:
            continue
        seen.add(so)
        trans.add(so)
        if so in provided or so in CLIBSO:
            continue
        e = sonames.get(so)
        if e:
            core.append(e)
            stack += e["needed"]
    # Qt Wayland plug-in, C++ runtime, as build() adds
    if "libQt5Core.so.5" in trans and "qtwayland5" not in order:
        o2, _ = debcore.closure(ar, ["qtwayland5"], stop | set(order), skips); order += o2
    if "libQt6Core.so.6" in trans and "qt6-wayland" not in order:
        o2, _ = debcore.closure(ar, ["qt6-wayland"], stop | set(order), skips); order += o2
    debcore.notes.clear()
    size = sum(int(ar.pk[n].get("Installed-Size", 0)) for n in order)
    deps = set(depends_names(app))
    for n in own:
        deps |= set(depends_names(n))
    interp = sorted({lab for d in deps for rx, lab in INTERP if rx.fullmatch(d)})
    # also embedded interpreters
    if any(so.startswith("libpython3") for so in trans):
        interp.append("embedded Python")
    if any(so.startswith("libmono") for so in trans):
        interp.append("Mono/.NET")
    if "libjvm.so" in trans:
        interp.append("Java")
    xtk = sorted({lab for so, lab in X_TOOLKITS if so in trans})
    wtk = sorted({lab for so, lab in WAYLAND_TK.items() if so in trans or so in own_needed})
    x11 = "libX11.so.6" in trans or "libxcb.so.1" in trans
    # GLX use by the app's own code
    und_root = {s[0] for e in roots for s in e["und"]}
    glx = any(s.startswith("glX") for s in und_root)
    egl = any(s.startswith("egl") for s in und_root) or "libEGL.so.1" in trans or "libSDL2-2.0.so.0" in trans \
        or "libQt5Gui.so.5" in trans or "libQt6Gui.so.6" in trans or "libgtk-3.so.0" in trans or "libgtk-4.so.1" in trans
    # symbol check over every ELF in the closure
    defined = set(cdef) | set(ours_def)
    for e in core:
        defined |= set(e["def"])
    miss_glibc, miss_func, miss_obj, badver = {}, {}, {}, set()
    for e in core:
        for name, ver, typ, weak in e["und"]:
            if ver and ver.startswith("GLIBC_"):
                if name not in cdef:
                    if name not in defined:
                        (miss_obj if typ == "OBJECT" else miss_glibc)[name] = ver
                elif ver not in cdef[name] and None not in cdef[name]:
                    badver.add(name + "@" + ver)
                continue
            if name in defined:
                continue
            src = deb_prov_def.get(name) or (ver or "?")
            if typ == "OBJECT":
                miss_obj[name] = src
            else:
                miss_func[name] = src
    missing_so = sorted(s for s in trans
                        if s not in sonames and s not in provided and s not in CLIBSO and s not in COMPAT)
    tk_extra = sorted({lab for so, lab in (("libwebkit2gtk-4.1.so.0", "WebKitGTK"), ("libwebkit2gtk-4.0.so.37", "WebKitGTK"),
        ("libwebkitgtk-6.0.so.4", "WebKitGTK 6"), ("libQt5WebEngineCore.so.5", "Qt WebEngine"), ("libQt6WebEngineCore.so.6", "Qt WebEngine"),
        ("libgjs.so.0", "GJS"), ("libmozjs-128.so.0", "SpiderMonkey"), ("libpython3.13.so.1.0", "embedded Python"),
        ("libgstreamer-1.0.so.0", "GStreamer"), ("libpulse.so.0", "PulseAudio"), ("libasound.so.2", "ALSA"),
        ("libdbus-1.so.3", "D-Bus"), ("libvte-2.91.so.0", "VTE"), ("libvte-2.91-gtk4.so.0", "VTE"), ("libKF6CoreAddons.so.6", "KDE Frameworks 6"),
        ("libKF5CoreAddons.so.5", "KDE Frameworks 5"), ("libwx_gtk3u_core-3.2.so.0", "wxWidgets"), ("libadwaita-1.so.0", "libadwaita"),
        ("libgtk-4.so.1", "GTK 4"), ("libvulkan.so.1", "Vulkan"), ("libopenal.so.1", "OpenAL")) if so in trans})
    return {"tkx": tk_extra, "size_kb": size, "packages": len(order), "interp": interp, "xtk": xtk, "wtk": wtk, "x11": x11,
            "glx": glx, "egl": egl, "miss_glibc": miss_glibc, "miss_func": miss_func, "miss_obj": miss_obj,
            "badver": sorted(badver), "missing_so": missing_so, "unscanned": sorted(set(missing_scan)),
            "noelf": not roots, "noprog": not progs, "core": len(core), "plugin_missing_so": sorted(s for s in set(x for n, e in elves for x in e["needed"]) if s not in sonames and s not in provided and s not in CLIBSO and s not in COMPAT and s not in trans), "section": ar.pk[app].get("Section", ""),
            "desc": ar.pk[app].get("Description", ""), "version": ar.pk[app]["Version"]}

if __name__ == "__main__":
    want = sys.argv[2:] or sorted(closures)
    res = {}
    for i, a in enumerate(want):
        res[a] = analyse(a)
        if i % 200 == 0:
            print(i, a, flush=True)
    json.dump(res, open(os.path.join(HERE, "analysis.json" if not sys.argv[2:] else "analysis-part.json"), "w"), indent=0)
