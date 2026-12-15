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
#
"""pkgstub: TEMPORARY.  A minimal installer for a host root, standing in
for pkg (Doc.Plans.Packages 3; steps P3 and P4, built separately) until
pkg is built for the host.  mkrepo uses pkg instead as soon as there is
one ($PKG, or pkg on PATH).  Delete this file then.

  python3 -I pkgstub.py --root <dir> --repo <dir> --keys <dir> [--partial]
                        install <package | @group> ...
  python3 -I pkgstub.py --root <dir> verify

install: reads the repository's Index (checking Index.sig with the
keys), resolves the names and their Depends (versions, alternatives,
Provides), checks each package's sha256 against the Index and its
signature, and unpacks each payload into <root>, writing the database as
pkg lays it out: usr/lib/pkg/installed/<name>, the Control paragraph
with "Status: installed", a blank line, then the Files lines; and
etc/pkg/world (what was asked for by name).  No transactions, conffile
merging, triggers or scripts: an empty root only.
verify: every installed package's every object is there, of its kind,
with its size, sha256, mode and link target; exit 1 naming each one
that is not.  (Types are not on a host's disc: Tools.mkboot reads them
from the database.)"""
import functools, lzma, os, sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rpk                              # noqa: E402

DB = "usr/lib/pkg/installed"


def say(m):
    print("pkg (stub): " + m, flush=True)


def read_index(repo, keys):
    xz = open(os.path.join(repo, "Index"), "rb").read()
    sig = os.path.join(repo, "Index.sig")
    if keys:
        if not os.path.exists(sig):
            sys.exit("pkg (stub): the repository's Index is not signed")
        s = open(sig, "rb").read()
        if not any(rpk.verify_sig(os.path.join(keys, k), xz, s) for k in sorted(os.listdir(keys))
                   if k.endswith(".pub")):
            sys.exit("pkg (stub): Index.sig is not by a trusted key")
    paras = lzma.decompress(xz).decode("utf-8").split("\n\n")
    pk, groups = {}, {}
    for k, v in rpk.parse_control(paras[0].encode("utf-8")).items():
        if k.startswith("Group-"):
            groups[k[6:]] = v.replace(",", " ").split()
    for p in paras[1:]:
        c = rpk.parse_control(p.encode("utf-8"))
        if "Package" in c:
            pk.setdefault(c["Package"], []).append(c)
            for g in c.get("Groups", "").replace(",", " ").split():
                groups.setdefault(g, []).append(c["Package"])
    for n in pk:
        pk[n].sort(key=functools.cmp_to_key(lambda a, b: rpk.vercmp(a["Version"], b["Version"])),
                   reverse=True)
    return pk, groups


def resolve(pk, names):
    prov = {}
    for n, cs in pk.items():
        c = cs[0]
        prov.setdefault(n, []).append((n, c["Version"]))
        for alts in rpk.relations(c.get("Provides", "")):
            for name, op, ver in alts:
                prov.setdefault(name, []).append((n, ver or c["Version"]))
    out, seen = [], set()
    def visit(n, why):
        if n in seen:
            return
        seen.add(n)
        for alts in rpk.relations(pk[n][0].get("Depends", "")):
            got = None
            for name, op, ver in alts:
                for p, pv in prov.get(name, []):
                    if rpk.satisfies(pv, op, ver):
                        got = p
                        break
                if got:
                    break
            if not got:
                sys.exit("pkg (stub): %s needs %s, which the repository has not" % (n, alts[0][0]))
            visit(got, n)
        out.append(n)
    for n in names:
        visit(n, None)
    return out


def install(root, repo, keys, partial, names):
    pk, groups = read_index(repo, keys)
    want = []
    for n in names:
        if n.startswith("@"):
            g = groups.get(n[1:])
            if g is None:
                sys.exit("pkg (stub): no group %s in the repository" % n)
            for m in g:
                if m in pk:
                    want.append(m)
                elif partial:
                    say("%s: %s is not in the repository (--partial: left out)" % (n, m))
                else:
                    sys.exit("pkg (stub): %s: %s is not in the repository" % (n, m))
        elif n in pk:
            want.append(n)
        else:
            sys.exit("pkg (stub): no package %s" % n)
    if partial:                 # a member whose Depends cannot be met is left out
        ok = []
        for m in want:
            try:
                resolve(pk, [m])
                ok.append(m)
            except SystemExit as e:
                say("--partial: %s left out (%s)" % (m, str(e).replace("pkg (stub): ", "")))
        want = ok
    todo = resolve(pk, want)
    for n in todo:
        c = pk[n][0]
        f = os.path.join(repo, c["Filename"])
        h = rpk.sha256_file(f)
        if h != c["SHA256"] or os.path.getsize(f) != int(c["Size"]):
            sys.exit("pkg (stub): %s is not the file the Index describes" % c["Filename"])
        for e in rpk.parse_files(rpk.read_package(f)[1]):
            if e[1].startswith(".pkg/"):
                continue
            dest = os.path.join(root, e[1])
            if e[0] != "d" and os.path.lexists(dest):
                sys.exit("pkg (stub): %s: %s is already there" % (n, e[1]))
        control, files = rpk.extract(f, root, keys)
        os.makedirs(os.path.join(root, DB), exist_ok=True)
        with open(os.path.join(root, DB, n), "wb") as d:
            d.write(control.rstrip(b"\n") + b"\nStatus: installed\n\n" + files)
        say("installed %s %s" % (n, c["Version"]))
    os.makedirs(os.path.join(root, "etc", "pkg"), exist_ok=True)
    with open(os.path.join(root, "etc", "pkg", "world"), "w") as w:
        for n in sorted(set(want)):
            w.write(n + "\n")
    say("%d packages in %s" % (len(todo), root))


def verify(root):
    bad = 0
    db = os.path.join(root, DB)
    names = sorted(os.listdir(db))
    for n in names:
        entry = open(os.path.join(db, n), "rb").read()
        for e in rpk.parse_files(entry.split(b"\n\n", 1)[1]):
            if e[1].startswith(".pkg/"):
                continue
            p = os.path.join(root, e[1])
            why = None
            if e[0] == "d":
                if not os.path.isdir(p) or os.path.islink(p):
                    why = "not a directory"
                elif os.stat(p).st_mode & 0o7777 != int(e[2], 8):
                    why = "mode %04o, not %s" % (os.stat(p).st_mode & 0o7777, e[2])
            elif e[0] in "fc":
                if not os.path.isfile(p) or os.path.islink(p):
                    why = "missing"
                elif os.path.getsize(p) != int(e[4]):
                    why = "size %d, not %s" % (os.path.getsize(p), e[4])
                elif rpk.sha256_file(p) != e[5]:
                    why = "its sha256 differs"
                elif os.stat(p).st_mode & 0o7777 != int(e[2], 8):
                    why = "mode %04o, not %s" % (os.stat(p).st_mode & 0o7777, e[2])
            elif e[0] == "l":
                if not os.path.islink(p) or os.readlink(p) != e[2]:
                    why = "not a link to %s" % e[2]
            elif e[0] == "h":
                q = os.path.join(root, e[2])
                if not os.path.exists(p) or not os.path.samefile(p, q):
                    why = "not a hard link to %s" % e[2]
            if why:
                bad += 1
                print("pkg (stub): %s: %s: %s" % (n, e[1], why))
    say("verify: %d packages, %s" % (len(names), "all clean" if not bad else "%d faults" % bad))
    return 1 if bad else 0


def main(argv):
    root = repo = keys = None
    partial = False
    args = []
    i = 0
    while i < len(argv):
        if argv[i] in ("--root", "--repo", "--keys"):
            v = argv[i + 1]
            if argv[i] == "--root":
                root = v
            elif argv[i] == "--repo":
                repo = v
            else:
                keys = v
            i += 2
            continue
        if argv[i] == "--partial":
            partial = True
        else:
            args.append(argv[i])
        i += 1
    if not root or not args:
        sys.exit(__doc__)
    if args[0] == "install" and repo:
        install(root, repo, keys, partial, args[1:])
        return 0
    if args[0] == "verify":
        return verify(root)
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
