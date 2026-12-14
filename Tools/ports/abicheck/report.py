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
"""Report.md and the per-package results from a run's results-*.json.

  abicheck.py report RUNDIR [OUTDIR] [--runtime R.json]"""

import json
import os
import sys
import time

CLIB = ("libc.so.6", "libm.so.6", "libpthread.so.0", "libdl.so.2", "librt.so.1", "libutil.so.1",
        "libanl.so.1", "libresolv.so.2", "ld-linux-aarch64.so.1")

MODE_TITLE = {"current": "today's runtime (CLib, !Unix.lib, !UnixGUI.lib with the AppStore's shared "
                         "libraries, the AppStore's compat objects and stubs)",
              "debian": "CLib with Debian 13's own shared libraries for everything else"}


# A feature of our build that exports the name: turn it on (Debian's configure option).
FEATURE = [
    (r"xmlNanoHTTP", "libxml2", "turn on HTTP in our libxml2 build (--with-http, as Debian)"),
    (r"xmlNanoFTP", "libxml2", "turn on FTP in our libxml2 build (--with-ftp, as Debian)"),
    (r"(xmlTextReader|xmlReader)", "libxml2", "turn on the reader in our libxml2 build (--with-reader)"),
    (r"xmlSchematron", "libxml2", "turn on Schematron in our libxml2 build (--with-schematron)"),
    (r"(xmlCatalog|xmlLoadCatalog)", "libxml2", "turn on catalogues in our libxml2 build (--with-catalog)"),
    (r"(xmlXInclude)", "libxml2", "turn on XInclude in our libxml2 build (--with-xinclude)"),
    (r"htmlDoc|htmlRead|htmlParse|htmlCtxt", "libxml2", "turn on HTML in our libxml2 build (--with-html)"),
    (r"hb_graphite2_", "harfbuzz", "turn on Graphite in our HarfBuzz build (-Dgraphite2=enabled, as Debian)"),
    (r"hb_icu_", "harfbuzz", "turn on ICU in our HarfBuzz build (-Dicu=enabled, as Debian)"),
    (r"hb_ft_", "harfbuzz", "turn on FreeType in our HarfBuzz build (-Dfreetype=enabled)"),
    (r"hb_glib_", "harfbuzz", "turn on GLib in our HarfBuzz build (-Dglib=enabled)"),
    (r"hb_gobject_|hb_gobject", "harfbuzz", "build HarfBuzz's GObject library (-Dgobject=enabled)"),
    (r"cairo_xlib_", "cairo", "turn on Xlib in our cairo build (-Dxlib=enabled, as Debian)"),
    (r"cairo_xcb_", "cairo", "turn on XCB in our cairo build (-Dxcb=enabled, as Debian)"),
    (r"cairo_(ps|pdf|svg|script)_", "cairo", "turn on that surface in our cairo build (as Debian)"),
    (r"gdk_x11_|gdk_x11", "gtk", "turn on the X11 backend in our GTK build (-Dx11-backend=true, as Debian)"),
    (r"gdk_wayland_", "gtk", "turn on the Wayland backend in our GTK build"),
    (r"pango_xft_", "pango", "turn on Xft in our Pango build (as Debian)"),
    (r"FcConfig|FcPattern|FcFont", "fontconfig", "check our fontconfig build matches Debian's version"),
    (r"g_unix_|g_desktop_app_info", "gio", "turn on the Unix parts of our GIO build (as Debian)"),
    (r"(SSL|TLS|DTLS|EVP|OSSL)_", "ssl", "turn on that OpenSSL feature in our build (Debian's Configure options)"),
    (r"curl_", "curl", "turn on that feature in our curl build (Debian's configure options)"),
    (r"archive_", "archive", "turn on that format or filter in our libarchive build (as Debian)"),
    (r"sqlite3_", "sqlite", "turn on that SQLite option in our build (Debian's -DSQLITE_ENABLE_* set)"),
    (r"png_", "png", "turn on that libpng feature in our build (as Debian)"),
    (r"(TIFF|_TIFF)", "tiff", "turn on that libtiff codec in our build (as Debian)"),
    (r"(jpeg_|jpeg)", "jpeg", "match Debian's libjpeg-turbo build (jpeg8 ABI, TurboJPEG)"),
    (r"(xkb_x11|xkb_)", "xkbcommon", "build libxkbcommon's X11 part (as Debian)"),
    (r"(gst_)", "gst", "turn on that GStreamer feature in our build (as Debian)"),
]


def feature_fix(name, owner):
    import re
    for rx, lib, fix in FEATURE:
        if lib in owner and re.match(rx, name):
            return fix
    return None


def fix_for(g, ours, stubs):
    k = g["kind"]
    if k == "glibcver":
        return "CLib: define version %s (and the symbols glibc gives at it)" % g["what"]
    if k == "symbol":
        o = g.get("owner") or "?"
        if o in CLIB:
            if g["what"] in stubs:
                return "CLib: add the glibc-compat symbol (libdebstubs has a stub today)"
            return "CLib: add the glibc-compat symbol"
        if o in ours:
            f = feature_fix(g["what"], o)
            return f or ("turn on the feature that exports it in our %s build (rebuild with Debian's configure "
                         "options); else a stub that fails cleanly" % o)
        if o == "?":
            return "unknown owner: add a stub that fails cleanly, or find which library exports it"
        return "%s: library is Debian's here; check its build" % o
    if k == "soname":
        return "add a library to the runtime, or carry it in the application (no package found by path)"
    if k == "skipped":
        return "carry %s (debcore's skip list leaves it out) or add it to the runtime" % g.get("pkg")
    if k == "private":
        return "carry the private directory %s of %s" % (g["what"], g.get("pkg"))
    return "?"


def key_of(g):
    if g["kind"] == "symbol":
        return ("symbol", g["what"], g.get("owner") or "?")
    return (g["kind"], g["what"], g.get("pkg") or "")


def label(k, g):
    kind, what, extra = k
    if kind == "symbol":
        v = ("@" + g.get("ver")) if g.get("ver") else ""
        return "symbol %s%s (%s, %s)" % (what, v, extra, g.get("type", "").lower())
    if kind == "glibcver":
        return "glibc version %s" % what
    if kind == "soname":
        return "soname %s" % what
    if kind == "skipped":
        return "soname %s (Debian package %s, skipped)" % (what, extra)
    if kind == "private":
        return "private directory %s (%s)" % (what, extra)
    return what


def rank(results, stubs, ours, only_start=False):
    agg = {}
    for p, r in results.items():
        for g in r["gaps"]:
            if only_start and not g["start"]:
                continue
            k = key_of(g)
            a = agg.setdefault(k, {"g": g, "pkgs": set(), "start": set()})
            a["pkgs"].add(p)
            if g["start"]:
                a["start"].add(p)
    out = sorted(agg.items(), key=lambda kv: (-len(kv[1]["start"]), -len(kv[1]["pkgs"]), kv[0]))
    return [(k, a["g"], a["pkgs"], a["start"], fix_for(a["g"], ours, stubs)) for k, a in out]


def only_blocker(results):
    """Gaps that are a package's only start blocker: fixing that one gap makes it start."""
    one = {}
    for p, r in results.items():
        ks = {key_of(g) for g in r["gaps"] if g["start"]}
        if len(ks) == 1:
            one.setdefault(ks.pop(), set()).add(p)
    return one


def pct(a, b):
    return "%.1f%%" % (100.0 * a / b) if b else "n/a"


def write_pkg_file(path, results, mode):
    with open(path, "w") as f:
        f.write("# abicheck per-package results, %s\n# mode: %s\n# status: ok (no static gap) | partial "
                "(gaps only in plug-ins or helpers) | blocked (a gap in what a program loads at start)\n\n"
                % (time.strftime("%d/%m/%Y %H:%M"), MODE_TITLE.get(mode, mode)))
        for p in sorted(results):
            r = results[p]
            f.write("%s %s [%s] %s; %d programs, %d ELF objects loaded\n" % (
                p, r["version"], r["section"], r["status"].upper(), r["programs"], r["objects"]))
            for g in sorted(r["gaps"], key=lambda g: (not g["start"], g["kind"], g["what"])):
                f.write("  %s %s; by %s\n" % ("START" if g["start"] else "later", label(key_of(g), g),
                                             ", ".join(g["by"][:2])))
            if r.get("stubbed"):
                f.write("  relies on libdebstubs for: %s\n" % " ".join(r["stubbed"][:20]))
            for n in r["notes"]:
                f.write("  note: %s\n" % n)
            if r.get("toolkits") or r.get("features"):
                f.write("  uses: %s\n" % ", ".join(r.get("toolkits", []) + r.get("features", [])))


def summary_lines(results, pop, mode, stubs, ours, top=40):
    L = []
    n = len(results)
    ok = [p for p, r in results.items() if r["status"] == "ok"]
    part = [p for p, r in results.items() if r["status"] == "partial"]
    blk = [p for p, r in results.items() if r["status"] == "blocked"]
    popn = [x[0] for x in pop if x[0] in results]
    pok = [p for p in popn if results[p]["status"] == "ok"]
    pblk = [p for p in popn if results[p]["status"] == "blocked"]
    L.append("- Packages checked: %d (the AppStore catalogue plus Debian's popular desktop applications)" % n)
    L.append("- No static gap: %d (%s); gaps only in plug-ins or helpers: %d (%s); blocked at start: %d (%s)"
             % (len(ok), pct(len(ok), n), len(part), pct(len(part), n), len(blk), pct(len(blk), n)))
    if popn:
        L.append("- Popular %d (popcon by installs, desktop sections): no static gap %d (%s), blocked %d (%s)"
                 % (len(popn), len(pok), pct(len(pok), len(popn)), len(pblk), pct(len(pblk), len(popn))))
    if mode == "current":
        st = [p for p, r in results.items() if r.get("stubbed")]
        L.append("- Packages that start only because libdebstubs stubs a name: %d" % len(st))
    # X11 programs have a path: Xwayland, rootless, in !UnixGUI since
    # 27/11/2026 (Doc.Plans.Wayland 16); GLX through libglxegl.so.  Only a
    # program with Vulkan and no GL or EGL at all has none.
    x11 = [p for p in ok if any(n.startswith(("X11 toolkit", "X11 program")) for n in results[p]["notes"])]
    vk = [p for p in ok if any(n.startswith("Vulkan only") for n in results[p]["notes"])]
    L.append("- Of those with no static gap, %d are X11 programs, which run through our Xwayland (rootless, "
             "!UnixGUI.xwayland), and %d use Vulkan with no GL or EGL; with a display path we have: %d (%s)"
             % (len(x11), len(vk), len(ok) - len(vk), pct(len(ok) - len(vk), n)))
    L.append("")
    L.append("Grouped by fix (packages blocked at start / with the gap in all):")
    L.append("")
    grp = {}
    for k, g, pk, stp, fix in rank(results, stubs, ours):
        a = grp.setdefault(fix if "turn on" in fix or "carry" in fix else label(k, g) + ": " + fix, [set(), set(), []])
        a[0] |= stp
        a[1] |= pk
        a[2].append(k[1])
    for fix, (stp, pk, names) in sorted(grp.items(), key=lambda kv: (-len(kv[1][0]), -len(kv[1][1])))[:25]:
        L.append("1. %s: %d at start, %d in all (%s). For example: %s" % (
            fix, len(stp), len(pk), ", ".join(sorted(set(names))[:6]) + (" and %d more" % (len(set(names)) - 6) if len(set(names)) > 6 else ""),
            ", ".join(sorted(stp or pk)[:5])))
    one = only_blocker(results)
    L.append("")
    L.append("Ranked by packages blocked at start (then by all packages with the gap); "
             "\"alone\" counts packages for which it is the only start blocker:")
    L.append("")
    for k, g, pk, stp, fix in rank(results, stubs, ours)[:top]:
        eg = sorted(stp or pk, key=lambda p: popn.index(p) if p in popn else 9999)[:5]
        L.append("1. %s: blocks %d at start, %d in all, alone %d. Fix: %s. For example: %s" % (
            label(k, g), len(stp), len(pk), len(one.get(k, ())), fix, ", ".join(eg)))
    return L


def glibc_lines(results, stubs, top=80):
    """Every CLib gap: symbols owned by glibc's sonames and versions."""
    L = []
    rows = [x for x in rank(results, stubs, set()) if x[0][0] == "glibcver" or
            (x[0][0] == "symbol" and x[0][2] in CLIB)]
    if not rows:
        L.append("- none: every symbol and version these packages import from glibc's libraries is in CLib")
    for k, g, pk, stp, fix in rows[:top]:
        s = " (libdebstubs has a stub)" if k[1] in stubs else ""
        L.append("1. %s: blocks %d at start, %d in all%s. For example: %s" % (
            label(k, g), len(stp), len(pk), s, ", ".join(sorted(stp or pk)[:4])))
    return L


def main(args):
    run = args[0]
    out = args[1] if len(args) > 1 and not args[1].startswith("--") else run
    rt = None
    if "--runtime" in args:
        rt = json.load(open(args[args.index("--runtime") + 1]))
    stubs, ours = set(), set()
    if rt:
        for so, o in rt["objects"].items():
            if o["role"] == "compat" and "debstubs" in o["path"]:
                stubs |= set(o["defs"])
            elif o["role"] != "clib":
                ours.add(so)
    pop = json.load(open(os.path.join(run, "popcon.json"))) if os.path.exists(os.path.join(run, "popcon.json")) else []
    os.makedirs(out, exist_ok=True)
    R = ["# Debian 13 ABI coverage on RiscOS-64", "",
         "Made %s by Tools/ports/abicheck (abicheck.py run, then report).  A static check: each package's ELF "
         "files and what they load are resolved as our loader would, and every NEEDED soname, glibc version and "
         "undefined (non-weak) symbol is looked for.  It cannot see dlopen() or what a program does once running, "
         "so \"no static gap\" means the package passes this check, not that it works." % time.strftime("%d/%m/%Y %H:%M"),
         ""]
    if rt:
        R.append("Runtime index made %s from: %s" % (rt.get("made"), "; ".join(rt.get("dirs", []))))
        R.append("")
    for mode in ("debian", "current"):
        p = os.path.join(run, "results-%s.json" % mode)
        if not os.path.exists(p):
            continue
        res = json.load(open(p))
        write_pkg_file(os.path.join(out, "packages-%s.txt" % mode), res, mode)
        R.append("## Mode %s: %s" % (mode, MODE_TITLE[mode]))
        R.append("")
        R += summary_lines(res, pop, mode, stubs, ours)
        R.append("")
        R.append("### CLib's glibc ABI gaps in this mode")
        R.append("")
        R += glibc_lines(res, stubs)
        R.append("")
        tk = {}
        for q, r in res.items():
            for n in r["notes"]:
                key = n.split(";")[0].split(":")[0]
                tk.setdefault(key, set()).add(q)
        R.append("### Toolkit and interpreter needs")
        R.append("")
        for key, ps in sorted(tk.items(), key=lambda kv: -len(kv[1])):
            R.append("- %s: %d packages (for example %s)" % (key, len(ps), ", ".join(sorted(ps)[:6])))
        R.append("")
        R.append("Per-package results: packages-%s.txt beside this report." % mode)
        R.append("")
    open(os.path.join(out, "Report.md"), "w").write("\n".join(R) + "\n")
    print(os.path.join(out, "Report.md"))
