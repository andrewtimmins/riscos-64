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
"""appstore.py: !AppStore's worker (Doc.Plans.AppStore), run by its window
(bin/appstore) and usable from a shell.  Every line it prints is one of

  APP <tab> package <tab> version <tab> mark <tab> installed as <tab> installed version <tab> update <tab> summary <tab> size in KB
  INSTALLED <tab> name <tab> package <tab> version
  UPDATE <tab> name <tab> package <tab> installed version <tab> new version
  PROGRESS text       a step, for the window's status line
  ERROR text          the command failed, and why
  DONE text           the command finished

  appstore.py list               the catalogue (packages with a desktop entry)
  appstore.py refresh            fetch Debian's index again, then list
  appstore.py install <package>  make the application into the person's
                                 own Apps.Linux ($HOME/Apps/Linux), or with
                                 --everyone (an administrator) into
                                 $.Apps.Linux for every account
  appstore.py remove <name>      delete it, and shared libraries no app needs
  appstore.py updates            which installed applications have updates
  appstore.py update <name>      install the new version over it
  appstore.py installed          what is installed
  appstore.py inspect <file>     a .deb a person has: what it is and needs
  appstore.py installdeb <file>  make the application from that file

A .deb file (Doc.Plans.DebFiles: double-clicked, type &A4D DebPkg) is
looked at first, and inspect prints

  DEB <tab> package <tab> version <tab> architecture <tab> file bytes <tab> installed KB <tab> summary <tab> more
  DEBFILE <tab> the file's RISC OS name
  DEBMATCH <tab> yes or no: the file is Debian 13's own (its SHA256 is the signed index's)
  DEP <tab> dependency <tab> ours, skip, debian or missing <tab> detail
  NEED <tab> packages from Debian 13 <tab> bytes to download <tab> KB on the disc in all
  SCRIPTS <tab> its maintainer scripts (never run: debcore does not run them)
  INSTALLED <tab> name <tab> version   (installed already: Install replaces it)
  ADMIN <tab> yes or no               (installing for everyone needs an administrator)

or ERROR with the reason it cannot be installed (another architecture, not a
Debian package, damaged, no desktop application in it).

A package named "win:<id>" is a Windows program from wincatalogue
(winstore.py; Doc.Plans.WindowsSubsystem 8.5): installed into Apps.Windows,
the person's own or $.Apps.Windows as for a Linux one.

Who installs where (CardImage 2.6, the same model as macOS's ~/Applications
and Flatpak's --user): an install is the person's own by default, into
$HOME/Apps/Linux or $HOME/Apps/Windows, with its libraries inside it and
its record in their own database; no administrator is needed.  --everyone
(APPSTORE_SCOPE=everyone) installs into $.Apps.Linux or $.Apps.Windows
(root:wheel 2775) for every account, sharing libraries in !UnixGUI's lib,
recorded in the system's database: only an administrator may.  remove and
update find the application in the person's database first, then the
system's.

The packaging is debcore's, the same code the host tool mkdebapp runs (one
code base: Doc.Plans.AppStore 3).  Where things are:

  Apps.Linux APPSTORE_APPS (!AppStore sets it: <Boot$Dir>.^.Apps.Linux);
             the person's own $HOME/Apps/Linux
  shared     /opt/unixgui/lib/aarch64-linux-gnu: a Debian library more
             than one application installed for everyone needs, once (the
             loader looks there, CLib dynlink.c), counted in the database
  database   the system's: /var/lib/appstore/installed.json (APPSTORE_DATA;
             !Boot.Choices.Unix.var.lib.appstore, root:wheel 2775); the
             person's: $HOME/.local/share/appstore/installed.json
             (APPSTORE_USERDATA).  Each with "installed", the same as plain
             lines, which the window reads.  Never in !UnixGUI, which card
             updates replace (it was /opt/unixgui/appstore until 13/12/2026;
             a list left there is read as the system's until it is moved)
  cache      $HOME/.cache/appstore (APPSTORE_CACHE): the index and the
             catalogue; packages while an application is made, deleted after
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.realpath(__file__))
for d in (os.path.join(HERE, "debcore"), os.path.join(HERE, "..", "mkdebapp")):
    if os.path.exists(os.path.join(d, "debcore.py")):
        sys.path.insert(0, d)
        DEBCORE = d
        break

HOME = os.environ.get("HOME", "")
if HOME == "/":
    HOME = ""
DATA = os.environ.get("APPSTORE_DATA", "/var/lib/appstore")          # the system's
LEGACY = "/opt/unixgui/appstore"                                     # before 13/12/2026
USER_DATA = os.environ.get("APPSTORE_USERDATA") or \
    (os.path.join(HOME, ".local", "share", "appstore") if HOME else DATA)
CACHE = os.environ.get("APPSTORE_CACHE") or (os.path.join(HOME, ".cache", "appstore") if HOME else
                                              os.path.join(DATA, "cache"))
SCOPE = "everyone" if os.environ.get("APPSTORE_SCOPE") == "everyone" else "me"
import appstore_paths  # noqa: E402



def stage_dir(apps):
    """Where an application is made before it is renamed into place: the
    AppStore's own data folder when that is on the same disc as apps (so
    the final rename is one step and nothing half-made shows among the
    person's applications), else apps' own hidden .appstore-new."""
    try:
        data = os.environ.get("APPSTORE_DATA", "")
        if data and os.path.isdir(data) and os.stat(data).st_dev == os.stat(apps).st_dev:
            return os.path.join(data, "stage")
    except OSError:
        pass
    return os.path.join(apps, ".appstore-new")

def apps_dir():
    """Apps.Linux: APPSTORE_APPS, which !AppStore sets from the boot disc
    (<Boot$Dir>.^.Apps.Linux); else that name made whole by rostool.  It
    was the Pinebook's ADFS::HardDisc alone, and a Pi, whose boot disc is
    FatFS::HardDisc, installed nowhere (12/12/2026).  $.AppsUnix became
    $.Apps.Linux, and no disc name is written here (CardImage 2.4,
    13/12/2026)."""
    return appstore_paths.boot_apps("Linux")


SYS_APPS = apps_dir()
USER_APPS = appstore_paths.user_apps("Linux")
SHARED = os.environ.get("APPSTORE_SHARED", "/opt/unixgui/lib/aarch64-linux-gnu")
CATALOGUE = os.path.join(CACHE, "catalogue")
os.environ.setdefault("MKDEBAPP_CACHE", CACHE)


def scope_dirs(scope):
    """(applications, database directory) for "everyone" or "me"."""
    if scope == "everyone" or not USER_APPS:
        return SYS_APPS, DATA
    return USER_APPS, USER_DATA


def set_scope(scope):
    """APPS, DB and INSTALLED for the scope the command works in."""
    global APPS, DB, INSTALLED, SCOPE
    SCOPE = scope
    APPS, d = scope_dirs(scope)
    DB = os.path.join(d, "installed.json")
    INSTALLED = os.path.join(d, "installed")


set_scope(SCOPE)
os.environ["MKDEBAPP_PROGRESS"] = "1"
# No symbol check here: readelf over every file is slow on the machine, and
# the stubs it would make need a compiler; the prebuilt ones are used.
os.environ.setdefault("MKDEBAPP_NOCHECK", "1")
os.environ.setdefault("MKDEBAPP_DROP_DEBS", "1")
for k, f in (("MKDEBAPP_KEYRING", "debian-archive-13.gpg"), ("MKDEBAPP_MIMEMAP", "MimeMap"),
             ("MKDEBAPP_COMPAT", "compat"), ("MKDEBAPP_CONTENTS", "contents"),
             ("GLIB_COMPILE_SCHEMAS", "bin/glib-compile-schemas")):
    if not os.environ.get(k) and os.path.exists(os.path.join(HERE, f)):
        os.environ[k] = os.path.join(HERE, f)
if not os.environ.get("MKDEBAPP_OURS"):
    os.environ["MKDEBAPP_OURS"] = "/usr/lib:/opt/unixgui/lib"

import debcore  # noqa: E402


def out(*fields):
    print("\t".join(str(f).replace("\t", " ").replace("\n", " ") for f in fields), flush=True)


def fail(msg):
    out("ERROR " + msg)
    sys.exit(1)


def load_db(scope=None):
    """The installed list (the scope's: the person's or the system's), less
    any application whose directory is not there: a list copied from
    another machine (a !UnixGUI copied whole) or an application deleted by
    hand is not installed (12/12/2026: a Pi 5 with the Pinebook's list said
    Chromium was installed).  Written back when it changed, so the window's
    plain list agrees.  The system's list left in !UnixGUI by an AppStore
    before 13/12/2026 is read while the new place has none."""
    scope = scope or SCOPE
    path = os.path.join(scope_dirs(scope)[1], "installed.json")
    if scope == "everyone" and not os.path.exists(path) and os.path.exists(os.path.join(LEGACY, "installed.json")):
        path = os.path.join(LEGACY, "installed.json")
    try:
        with open(path) as f:
            db = json.load(f)
    except (OSError, ValueError):
        return {"apps": {}, "libs": {}}
    db.setdefault("apps", {})
    db.setdefault("libs", {})
    gone = [k for k, v in db["apps"].items() if not app_present(k, v, scope)]
    if gone:
        for k in gone:
            del db["apps"][k]
        try:
            save_db(db, scope)
        except OSError:
            pass
    return db


def find_installed(name):
    """(scope, db) of the database that has the application: the person's
    first, then the system's; (None, None) if neither."""
    for scope in ("me", "everyone") if USER_APPS else ("everyone",):
        db = load_db(scope)
        if name in db["apps"]:
            return scope, db
    return None, None


def app_present(name, entry, scope=None):
    """Is the application's directory there: Apps.Linux.!name (the scope's)
    on this machine, or where it was recorded?  (A Windows one is
    winstore's.)"""
    if entry.get("package", "").startswith("win:"):
        return True
    return os.path.isdir(os.path.join(scope_dirs(scope or SCOPE)[0], "!" + name)) or \
        bool(entry.get("dir")) and os.path.isdir(entry["dir"])


def make_data_dir(d, scope):
    """The database's directory.  The system's is made root:wheel 2775
    (setgid, so whoever of the administrators writes it, the group stays
    wheel and every administrator can write it); the person's is theirs."""
    if os.path.isdir(d):
        return
    os.makedirs(d, exist_ok=True)
    if scope == "everyone":
        try:
            os.chown(d, -1, 10)
            os.chmod(d, 0o2775)
        except OSError:
            pass


def save_db(db, scope=None):
    scope = scope or SCOPE
    data = scope_dirs(scope)[1]
    make_data_dir(data, scope)
    DB = os.path.join(data, "installed.json")
    INSTALLED = os.path.join(data, "installed")
    with open(DB + ".new", "w") as f:
        json.dump(db, f, indent=1, sort_keys=True)
    os.replace(DB + ".new", DB)
    # And as plain lines, which the window reads at its start without the
    # worker: name <tab> package <tab> version <tab> "file" for one made from
    # a person's .deb (no update from Debian is offered for it) <tab> its
    # summary.
    # A sixth field is where it is (the window opens it there and knows
    # whose it is).
    with open(INSTALLED + ".new", "w") as f:
        for k, v in sorted(db["apps"].items()):
            f.write("%s\t%s\t%s\t%s\t%s\t%s\n" % (k, v["package"], v["version"],
                                                  "file" if v.get("source") == "file" else "",
                                                  v.get("summary", "").replace("\t", " "),
                                                  v.get("dir", "")))
    os.replace(INSTALLED + ".new", INSTALLED)


def marks():
    """package -> (mark, name, note) from the compatibility list."""
    m = {}
    for p in (os.path.join(HERE, "compatibility"),):
        if os.path.exists(p):
            for line in open(p, encoding="utf-8"):
                if line.startswith("#") or not line.strip():
                    continue
                f = line.rstrip("\n").split("\t")
                while len(f) < 4:
                    f.append("")
                m[f[0]] = (f[1], f[2], f[3])
    return m


def ours():
    """package -> our own port's application name (the "ours" list)."""
    m = {}
    p = os.path.join(HERE, "ours")
    if os.path.exists(p):
        for line in open(p, encoding="utf-8"):
            f = line.split()
            if len(f) >= 2 and not line.startswith("#"):
                m[f[0]] = f[1]
    return m


def riscos(posix):
    """/FS/Disc/a/b.c as FS::Disc.$.a.b/c (Kernel c.ospath).  rostool asks
    the kernel first, so a name under /home (or any of the root's other
    links) is the disc's, ADFS::HardDisc.$.Home.<user>...: "home::<user>.$"
    is no filing system's (27/11/2026)."""
    t = os.path.join(HERE, "bin", "rostool")
    if os.path.exists(t):
        try:
            r = subprocess.run([t, "name", posix], capture_output=True, text=True)
            if r.returncode == 0 and r.stdout.strip():
                return r.stdout.strip()
        except OSError:
            pass
    parts = posix.strip("/").split("/")
    sw = lambda c: c.replace(".", "\0").replace("/", ".").replace("\0", "/")  # noqa: E731
    return "%s::%s.$%s" % (parts[0], parts[1], "".join("." + sw(c) for c in parts[2:]))


def rostool(*args):
    t = os.path.join(HERE, "bin", "rostool")
    if not os.path.exists(t):
        out("PROGRESS (no rostool: %s not done)" % " ".join(args))
        return 1
    return subprocess.run([t] + list(args)).returncode


def archive(refresh=False):
    out("STAGE Reading Debian's index%s" % (" (fetching it again)" if refresh else ""))
    out("PROGRESS reading Debian's index%s" % (" (fetching it again)" if refresh else ""))
    return debcore.Archive(refresh)


def write_catalogue(ar):
    """The catalogue the window reads at its start (and !AppStore carries one
    made by mkappstore): package <tab> version <tab> category <tab> size in
    KB <tab> description, for every package with a desktop entry."""
    cats = {}
    p = os.path.join(HERE, "categories")
    if os.path.exists(p):
        for line in open(p, encoding="utf-8"):
            if not line.startswith("#") and "\t" in line:
                k, v = line.rstrip("\n").split("\t", 1)
                cats[k] = v
    shipped = {}
    p = os.path.join(HERE, "catalogue")
    if os.path.exists(p):
        for line in open(p, encoding="utf-8"):
            f = line.rstrip("\n").split("\t")
            if len(f) >= 6:
                shipped[(f[0], f[1])] = (f[3], f[5])
    os.makedirs(CACHE, exist_ok=True)
    skip = ("-data", "-common", "-doc", "-dbg", "-dev")
    n = 0
    with open(CATALOGUE + ".new", "w", encoding="utf-8") as f:
        for name in sorted(ar.apps):
            fi = ar.pk.get(name)
            if not fi or name.endswith(skip) or fi.get("Section", "").endswith(("libs", "libdevel", "kernel")):
                continue
            # The whole install's sizes, as mkappstore worked them out, while
            # the version is the same (the closure is slow to redo here).
            kb, dl = shipped.get((name, fi["Version"]), (fi.get("Installed-Size", "0"),
                                                          int(fi.get("Size", 0)) // 1024))
            f.write("%s\t%s\t%s\t%s\t%s\t%s\n" % (name, fi["Version"], cats.get(name, "Other"),
                                                   kb, fi.get("Description", ""), dl))
            n += 1
    os.replace(CATALOGUE + ".new", CATALOGUE)
    return n


def cmd_refresh():
    """Debian's index fetched again (if it changed), the catalogue written."""
    t = time.time()
    ar = archive(True)
    out("STAGE Writing the catalogue")
    n = write_catalogue(ar)
    out("DONE %d applications, index %s (%.1f s)" % (n, ar.how, time.time() - t))


def cmd_list(refresh):
    ar = archive(refresh)
    mk = marks()
    own = ours()
    inst = {}
    for scope in ("everyone", "me") if USER_APPS else ("everyone",):
        inst.update({v["package"]: (k, v) for k, v in load_db(scope)["apps"].items()})
    skip = ("-data", "-common", "-doc", "-dbg", "-dev")
    for n in ar.apps:
        f = ar.pk.get(n)
        if not f or n.endswith(skip) or f.get("Section", "").endswith(("libs", "libdevel", "kernel")):
            continue
        mark, _, why = mk.get(n, ("", "", ""))
        iname, iv = inst.get(n, ("", None))
        ver = iv["version"] if iv else ""
        upd = "yes" if iv and iv["version"] != f["Version"] else ""
        port = own.get(n)
        if port and not iv:
            # Our own port stands for Debian's build: one entry, Works here,
            # installed when the card's !App is there; never Debian's beside it.
            mark, why = "works", "RiscOS-64's own port, !%s" % port
            if any(os.path.isdir(os.path.join(d, "!" + port)) for d in (SYS_APPS, USER_APPS) if d):
                iname, ver = port, "ours"
        out("APP", n, f["Version"], (mark + (": " + why if why else "")) if mark else "untested",
            iname, ver, upd, f.get("Description", ""), f.get("Installed-Size", "0"))
    try:
        import winstore
        for k, e in sorted(winstore.catalogue().items()):
            pkg = "win:" + k
            mark, _, why = mk.get(pkg, ("", "", ""))
            iname, iv = inst.get(pkg, ("", None))
            out("APP", pkg, e["version"], (mark + (": " + why if why else "")) if mark else "untested",
                iname, iv["version"] if iv else "", "yes" if iv and iv["version"] != e["version"] else "",
                e["summary"], e["size"])
    except (ImportError, ValueError) as ex:
        out("PROGRESS (no Windows catalogue: %s)" % ex)
    out("DONE %d packages, index %s" % (len(ar.apps), ar.how))


def install_windows(package, replace=False):
    """A Windows program from wincatalogue into Apps.Windows (winstore)."""
    import winstore
    cat = winstore.catalogue()
    e = cat.get(package[4:])
    if e is None:
        fail("the AppStore's Windows catalogue has no %s" % package[4:])
    check_scope()
    db = load_db()
    if e["name"] in db["apps"] and not replace:
        fail("%s is installed already, as !%s" % (package, e["name"]))
    out("PROGRESS installing %s %s" % (e["name"], e["version"]))
    where = appstore_paths.user_apps("Windows") if SCOPE == "me" else None
    try:
        os.makedirs(CACHE, exist_ok=True)
        rec = winstore.install(e, db, CACHE, where)
    except (OSError, ValueError, RuntimeError) as ex:
        fail(str(ex))
    db = load_db()
    db["apps"][e["name"]] = rec
    save_db(db)
    out("INSTALLED", e["name"], package, e["version"])
    out("DONE !%s installed in %s" % (e["name"], riscos(os.path.dirname(rec["dir"]))))


def administrator():
    """root, or in group wheel (gid 10: Doc.Plans.Users2 4.1), as Configure's
    pages decide (c.sshsetup caller_admin)."""
    try:
        return os.getuid() == 0 or os.getgid() == 10 or 10 in os.getgroups()
    except (AttributeError, OSError):
        return True


def check_scope():
    """Installing for everyone needs an administrator; for oneself, a home."""
    if SCOPE == "everyone" and not administrator():
        fail("installing for everyone needs an administrator: install it for yourself, or ask one")
    if SCOPE == "me" and not USER_APPS:
        fail("there is no home to install into (HOME is not set): ask an administrator to install it "
             "for everyone")
    if not APPS:
        fail("there is no boot disc's Apps.Linux to install into")


def debfile_mod():
    import debfile
    return debfile


def read_deb(path):
    """debfile.read, with every refusal as an ERROR line."""
    dbf = debfile_mod()
    if not os.path.isfile(path):
        fail("there is no file %s" % riscos(path))
    try:
        info = dbf.read(path)
    except dbf.DebError as e:
        fail(str(e))
    why = dbf.check_arch(info)
    if why:
        fail(why)
    if not info["desktop"]:
        fail("%s %s has no desktop application in it (no .desktop entry), so there is nothing to put in "
             "Apps.Linux. The AppStore installs desktop applications; command-line programs from Debian "
             "packages are not installed this way yet." % (info["package"], info["version"]))
    return dbf, info


def cmd_inspect(path):
    """What the "Install this package" view shows (the module's docstring)."""
    out("STAGE Reading the package")
    dbf, info = read_deb(path)
    ar = archive()
    official = ar.pk.get(info["package"], {}).get("SHA256") == info["sha256"]
    stop, skips = debcore.stops_and_skips(ar)
    stop.discard(info["package"])
    dbf.add_to_archive(ar, info, path)
    deps = dbf.needs(ar, info, stop, skips)
    saved = debcore.notes[:]
    order, _ = debcore.closure(ar, [info["package"]], stop, skips)
    del debcore.notes[len(saved):]
    rest = [n for n in order if n != info["package"]]
    more = next((l for l in info["description"].splitlines() if l.strip()), "")
    out("DEB", info["package"], info["version"], info["arch"], info["size"], info["installed_kb"],
        info["summary"], more)
    out("DEBFILE", riscos(os.path.abspath(path)))
    out("DEBMATCH", "yes" if official else "no")
    for text, state, detail in deps:
        out("DEP", text, state, detail)
    out("NEED", len(rest), sum(int(ar.pk[n].get("Size", 0)) for n in rest),
        sum(int(ar.pk[n].get("Installed-Size", 0) or 0) for n in order))
    if info["scripts"]:
        out("SCRIPTS", " ".join(info["scripts"]))
    for k, v in load_db()["apps"].items():
        if v["package"] == info["package"]:
            out("INSTALLED", k, v["version"])
    out("ADMIN", "yes" if administrator() else "no")
    out("DONE %s %s" % (info["package"], info["version"]))


def install_deb(path):
    """The application made from a person's .deb (Doc.Plans.DebFiles): the
    same as a Debian 13 install (debcore.build, into Apps.Linux, shared
    libraries counted, the database), its dependencies from Debian 13; one
    already installed from either is replaced."""
    check_scope()
    dbf, info = read_deb(path)
    ar = archive()
    stop, skips = debcore.stops_and_skips(ar)
    stop.discard(info["package"])
    dbf.add_to_archive(ar, info, path)
    missing = [(t, d) for t, st, d in dbf.needs(ar, info, stop, skips) if st == "missing"]
    if missing:
        fail("%s needs %s, which Debian 13 does not have (%s), so it cannot be installed here" %
             (info["package"], missing[0][0], missing[0][1]))
    return install(info["package"], replace=True, deb=path, ar=ar)


def install(package, name=None, replace=False, deb=None, ar=None):
    if package.startswith("win:"):
        return install_windows(package, replace)
    ar = ar or archive()
    if package not in ar.pk:
        fail("Debian 13 has no package %s" % package)
    check_scope()
    mk = marks()
    name = name or (mk.get(package, ("", "", ""))[1] or None)
    db = load_db()
    port = ours().get(package)
    if port and not deb and not any(v["package"] == package for v in db["apps"].values()):
        if any(os.path.isdir(os.path.join(d, "!" + port)) for d in (SYS_APPS, USER_APPS) if d):
            out("DONE !%s is RiscOS-64's own port of %s, installed already" % (port, package))
            return
        fail("%s is RiscOS-64's own port, !%s, which comes with the card (Apps.Linux); the AppStore does "
             "not install Debian's build of it" % (package, port))
    # A name Apps.Linux already has for an application the AppStore did not
    # install (our own port, say) gets "D" for Debian's (InkscapeD), as the
    # sweep named them (debcore, avoid).
    avoid = {n[1:].lower() for n in os.listdir(APPS) if n.startswith("!") and n[1:] not in db["apps"]} \
        if os.path.isdir(APPS) else set()
    for k, v in db["apps"].items():
        if v["package"] == package and not replace:
            fail("%s is installed already, as !%s" % (package, k))
        if v["package"] == package and replace and not name:
            name = k                    # the same application, made again
    work = os.path.join(CACHE, "work")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(APPS, exist_ok=True)
    stage = stage_dir(APPS)
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage, exist_ok=True)
    a = argparse.Namespace(package=package, name=name, out=stage, entry=None, with_=[], without=[], ours=[],
                           libc=None, work=work, no_tar=True, keep_tree=True, refresh=False, avoid=avoid,
                           deb=deb)
    out("PROGRESS making %s %s%s" % (package, ar.pk[package]["Version"], " from the file" if deb else ""))
    try:
        info = debcore.build(a)
    except SystemExit as e:
        shutil.rmtree(stage, ignore_errors=True)
        msg = str(e.code) if e.code not in (None, 0, 1) else "making the application failed"
        fail(msg[len("mkdebapp: "):] if msg.startswith("mkdebapp: ") else msg)
    finally:
        shutil.rmtree(work, ignore_errors=True)
        # The packages are not kept: the next install fetches what it needs.
        cache = os.environ["MKDEBAPP_CACHE"]
        for f in os.listdir(cache) if os.path.isdir(cache) else []:
            if f.endswith(".deb"):
                os.remove(os.path.join(cache, f))
    name = info["name"]
    dest = os.path.join(APPS, "!" + name)
    if os.path.exists(dest):
        if replace or name in db["apps"]:
            remove(name, quiet=True, scope=SCOPE)
            db = load_db()
        else:
            shutil.rmtree(stage, ignore_errors=True)
            fail("Apps.Linux already has a !%s that the AppStore did not install" % name)
    out("STAGE Installing !%s into %s" % (name, "Apps.Linux" if SCOPE == "everyone" else "your Apps.Linux"))
    out("FILE " + riscos(dest))
    os.rename(info["dir"], dest)
    shutil.rmtree(stage, ignore_errors=True)
    # Shared libraries: once, in !UnixGUI's lib, counted, for an install for
    # everyone.  One for a person alone keeps its libraries in its own lib:
    # !UnixGUI is the administrators' (CardImage 2.6).
    shared = []
    if SCOPE == "everyone":
        os.makedirs(SHARED, exist_ok=True)
    for so in info["shared"] if SCOPE == "everyone" else []:
        src = os.path.join(dest, "lib", so)
        if not os.path.exists(src):
            continue
        tgt = os.path.join(SHARED, so)
        if os.path.exists(tgt):
            os.remove(src)
        else:
            shutil.move(src, tgt)
        db["libs"].setdefault(so, [])
        if name not in db["libs"][so]:
            db["libs"][so].append(name)
        shared.append(so)
    out("PROGRESS typing its files and running its !Boot")
    rostool("types", dest)
    rostool("cli", "Filer_Boot " + riscos(dest))
    db["apps"][name] = {"package": package, "version": info["version"], "packages": info["packages"],
                        "shared": shared, "dir": dest, "installed": time.strftime("%d/%m/%Y %H:%M"),
                        "summary": ar.pk[package].get("Description", "")}
    if deb:
        db["apps"][name].update({"source": "file", "file": riscos(os.path.abspath(deb)),
                                 "sha256": ar.pk[package]["SHA256"]})
    save_db(db)
    out("INSTALLED", name, package, info["version"])
    out("DONE !%s installed in %s (%d shared libraries)" % (name, riscos(APPS), len(shared)))


def remove(name, quiet=False, scope=None):
    name = name.lstrip("!")
    if scope:
        db = load_db(scope)
        db = db if name in db["apps"] else None
    else:
        scope, db = find_installed(name)
    if db is None:
        fail("!%s was not installed by the AppStore" % name)
    if scope == "everyone" and not administrator():
        fail("!%s is installed for everyone: only an administrator can remove it" % name)
    set_scope(scope)
    app = db["apps"][name]
    d = app.get("dir") or os.path.join(APPS, "!" + name)
    boot = os.path.join(d, "!Boot")
    if os.path.exists(boot):
        for line in open(boot, encoding="latin-1"):
            w = line.split()
            if len(w) >= 2 and w[0] == "Set" and w[1].startswith("UnixFS$"):
                rostool("cli", "Unset " + w[1])
    rostool("cli", "Unset %s$Dir" % name)
    out("STAGE Removing !%s" % name)
    out("FILE " + riscos(d))
    # Only what the AppStore made is deleted: a Debian application has its
    # DebianPackages list.  An application in its place that has none (our
    # own port, put there after: !AbiWord and !GIMP on the Pi 5 were
    # deleted so, 14/12/2026) is left, and only the record goes.
    if app.get("package", "").startswith("win:") or os.path.exists(os.path.join(d, "DebianPackages")) \
            or not os.path.exists(d):
        out("PROGRESS deleting !%s" % name)
        shutil.rmtree(d, ignore_errors=True)
    else:
        out("PROGRESS !%s there now is not the AppStore's (no DebianPackages): kept, only its record removed" % name)
    for so in app.get("shared", []):
        users = [u for u in db["libs"].get(so, []) if u != name]
        if users:
            db["libs"][so] = users
        else:
            db["libs"].pop(so, None)
            try:
                os.remove(os.path.join(SHARED, so))
            except OSError:
                pass
    del db["apps"][name]
    save_db(db)
    if not quiet:
        out("DONE !%s removed" % name)


def updates():
    ar = archive(True)
    db = {"apps": {}}
    for scope in ("everyone", "me") if USER_APPS else ("everyone",):
        db["apps"].update(load_db(scope)["apps"])
    n = 0
    try:
        import winstore
        wcat = winstore.catalogue()
    except (ImportError, ValueError):
        wcat = {}
    for name, app in sorted(db["apps"].items()):
        if app.get("source") == "file":
            continue                    # made from a person's .deb: not Debian's to update
        if app["package"].startswith("win:"):
            e = wcat.get(app["package"][4:])
            if e and e["version"] != app["version"]:
                n += 1
                out("UPDATE", name, app["package"], app["version"], e["version"])
            continue
        changed = [(p, v, ar.pk[p]["Version"]) for p, v in app.get("packages", {}).items()
                   if p in ar.pk and ar.pk[p]["Version"] != v]
        if changed:
            n += 1
            top = ar.pk.get(app["package"], {}).get("Version", app["version"])
            out("UPDATE", name, app["package"], app["version"], top)
    out("DONE %d of %d installed applications have updates" % (n, len(db["apps"])))


def cancelled(signum, frame):
    """Cancel in the window (SIGTERM): what was half made is deleted."""
    for d in (stage_dir(APPS), os.path.join(CACHE, "work")):
        shutil.rmtree(d, ignore_errors=True)
    out("ERROR cancelled: nothing was installed")
    sys.exit(1)


def main():
    import signal
    signal.signal(signal.SIGTERM, cancelled)
    ap = argparse.ArgumentParser(prog="appstore")
    ap.add_argument("command", choices=["list", "refresh", "install", "remove", "updates", "update", "installed",
                                        "inspect", "installdeb"])
    ap.add_argument("arg", nargs="?")
    ap.add_argument("--name")
    ap.add_argument("--everyone", action="store_true",
                    help="install for every account, into $.Apps.Linux (an administrator only)")
    a = ap.parse_args()
    if a.everyone:
        set_scope("everyone")
    os.makedirs(os.environ["MKDEBAPP_CACHE"], exist_ok=True)
    try:
        if a.command == "list":
            cmd_list(False)
        elif a.command == "refresh":
            cmd_refresh()
        elif a.command == "install":
            install(a.arg, a.name)
        elif a.command == "remove":
            remove(a.arg)
        elif a.command == "inspect":
            cmd_inspect(a.arg or "")
        elif a.command == "installdeb":
            install_deb(a.arg or "")
        elif a.command == "updates":
            updates()
        elif a.command == "update":
            n = (a.arg or "").lstrip("!")
            scope, db = find_installed(n)
            if db is None:
                fail("!%s was not installed by the AppStore" % n)
            set_scope(scope)
            if db["apps"][n].get("source") == "file":
                fail("!%s was installed from a package file, not from Debian 13: install a newer file to "
                     "update it" % n)
            install(db["apps"][n]["package"], n, replace=True)
        elif a.command == "installed":
            for scope in ("everyone", "me") if USER_APPS else ("everyone",):
                for k, v in sorted(load_db(scope)["apps"].items()):
                    out("INSTALLED", k, v["package"], v["version"], scope)
            out("DONE")
    except SystemExit:
        raise
    except Exception as e:  # noqa: BLE001: said, for the window
        fail("%s: %s" % (type(e).__name__, e))


if __name__ == "__main__":
    main()
