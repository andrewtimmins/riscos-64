#!/usr/bin/env python3
"""licences.py <pkgs dir> <recipes dir> <ports-cache> <out.txt>: every
third-party component on the demo card or linked into a program on it,
from the packages' Control (Licence, Version, Homepage, Origin) and the
recipes' makedepends (static linking: a program carries its libraries),
with each recipe's source archive and whether it is in the ports cache."""
import glob, os, re, subprocess, sys

pkgs, recipes, cache, out = sys.argv[1:5]

ROOTS = """mousepad gtk3 gtk3-theme-riscos gtksourceview4 foot chocolate-doom freedoom blasphemer
font-dejavu xkeyboard-config geany evince gnumeric abiword hicolor-icon-theme adwaita-icon-theme
lite-xl neovim webkitgtk claws-mail ca-certificates glgears gimp mypaint-brushes inkscape mpv audacity
unix-app pkg-keys tzdata clib clib-dev coreutils sed grep gawk findutils diffutils patch m4 tar gzip
bzip2 xz pkgconf make bash ncurses less nano procps openssl curl git openssh-client vim mandoc
git-manpages sqlite python3 perl gcc binutils poppler-data""".split()


def vkey(f):
    return [int(x) if x.isdigit() else x for x in re.split(r"(\d+)", os.path.basename(f))]


def control(f):
    t = subprocess.run(["tar", "-xJOf", f, ".pkg/Control"], capture_output=True, text=True).stdout
    d = {}
    for line in t.splitlines():
        if ":" in line and not line.startswith(" "):
            k, v = line.split(":", 1)
            d[k.strip()] = v.strip()
    return d


ctl = {}
for f in glob.glob(os.path.join(pkgs, "*.rpk")):
    m = re.match(r"(.+?)-(\d[^-]*)-(\d+)\.rpk$", os.path.basename(f))
    if not m:
        continue
    n = m.group(1)
    if n not in ctl or vkey(f) > vkey(ctl[n][0]):
        ctl[n] = (f, None)
for n in ctl:
    ctl[n] = (ctl[n][0], control(ctl[n][0]))


def recipe_field(origin, field):
    p = os.path.join(recipes, origin, "Recipe")
    if not os.path.exists(p):
        return None
    t = open(p).read()
    m = re.search(r"^%s=(\"[^\"]*\"|\S*)" % field, t, re.M)
    return m.group(1).strip('"') if m else None


def recipe_of(n, c):
    for cand in (re.sub(r"-(dev|doc)$", "", n), n, c.get("Origin", n)):
        if os.path.exists(os.path.join(recipes, cand, "Recipe")):
            return cand
    return c.get("Origin", n)


origin_of = {n: recipe_of(n, c[1]) for n, c in ctl.items()}
seen, todo = set(), [origin_of.get(r, r) for r in ROOTS]
inkscape_note = "inkscape" not in ctl
while todo:
    o = todo.pop()
    if o in seen:
        continue
    seen.add(o)
    for field in ("makedepends", "depends"):
        for d in (recipe_field(o, field) or "").split():
            d = re.split(r"[<>=]", d)[0]
            todo.append(origin_of.get(d, re.sub(r"-dev$", "", d)))

rows = []
for o in sorted(seen):
    lic = recipe_field(o, "licence") or "?"
    ver = recipe_field(o, "version") or "?"
    home = recipe_field(o, "homepage") or ""
    src = (recipe_field(o, "source") or "").split()
    arch = [s.split("::")[0] if "::" in s else os.path.basename(s) for s in src]
    have = all(os.path.exists(os.path.join(cache, a)) for a in arch) if arch else False
    sums = (recipe_field(o, "sha256") or "").split()
    rows.append((o, ver, lic, home, " ".join(arch) or "(in the tree)", "yes" if have else "no", " ".join(sums)))

with open(out, "w") as f:
    for r in rows:
        f.write("\t".join(r) + "\n")
print("licences: %d recipes" % len(rows))
for r in rows:
    if r[5] == "no" or r[2] == "?":
        print("CHECK", "\t".join(r))
