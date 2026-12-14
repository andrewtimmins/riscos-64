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
"""winstore: !AppStore's Windows section (Doc.Plans.WindowsSubsystem 8.5),
used by appstore.py for packages named "win:<id>".

The catalogue is wincatalogue beside appstore.py (its header says the
format).  Installing fetches the program from its maker's own address,
checks its SHA-256 (nothing is installed on a mismatch), lays it out and
makes $.Apps.Windows.!<Name> with !Win's winappcore (bin/winappcore.py, the
code bin/winapps and mkwinapp use), so every Windows application is made
the same way.  Its files carry ",xxx" names and are typed by rostool
(tar and Python do not type them on the machine: WindowsSubsystem finding
13).  A "setup" program's installer is run silently under Wine, told to
install into the application, so the program is shared like a portable
one (8.4).
"""
import hashlib
import os
import shutil
import subprocess
import sys
import time
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.realpath(__file__))
WIN = os.environ.get("WIN_DIR", "/opt/win")
sys.path.insert(0, HERE)
import appstore_paths  # noqa: E402

# $.Apps.Windows beside Apps.Linux on the boot disc (CardImage 2.4): never a
# disc name of its own, which failed on a FatFS card.
APPSWIN = appstore_paths.boot_apps("Windows")
FIELDS = ("id", "version", "category", "size", "summary", "download", "kind", "url", "sha256",
          "program", "name", "licence", "arguments", "homepage")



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

def catalogue(path=None):
    """{id: entry} from wincatalogue; an entry is a dict of FIELDS."""
    out = {}
    path = path or os.path.join(HERE, "wincatalogue")
    if not os.path.exists(path):
        return out
    with open(path, encoding="utf-8") as fh:
        lines = fh.readlines()
    for line in lines:
        if line.startswith("#") or not line.strip():
            continue
        f = line.rstrip("\n").split("\t")
        if len(f) < len(FIELDS) - 1:
            raise ValueError("wincatalogue: a line with %d fields: %s" % (len(f), f[0]))
        f += [""] * (len(FIELDS) - len(f))
        e = dict(zip(FIELDS, f))
        if e["kind"] not in ("exe", "zip", "setup"):
            raise ValueError("wincatalogue: %s: unknown kind %s" % (e["id"], e["kind"]))
        if len(e["sha256"]) != 64:
            raise ValueError("wincatalogue: %s: no SHA-256" % e["id"])
        if not e["url"].startswith("https://"):
            raise ValueError("wincatalogue: %s: not an HTTPS address" % e["id"])
        out[e["id"]] = e
    return out


def core():
    """!Win's winappcore, imported from where !Win is (or the tree)."""
    for d in (os.path.join(WIN, "bin"), os.path.join(HERE, "..", "Win", "bin")):
        if os.path.exists(os.path.join(d, "winappcore.py")):
            if d not in sys.path:
                sys.path.insert(0, d)
            import winappcore
            return winappcore
    raise RuntimeError("Windows programs need !Win in !Boot.Resources")


def emit(kind, *v):
    print(kind + " " + " ".join(str(x) for x in v), flush=True)


def fetch(url, dest, sha256):
    """The file, with BYTES progress lines, checked against sha256."""
    h = hashlib.sha256()
    tmp = dest + ".part"
    with urllib.request.urlopen(url, timeout=120) as r, open(tmp, "wb") as f:
        total = int(r.headers.get("Content-Length") or 0)
        done = told = 0
        while True:
            b = r.read(1 << 18)
            if not b:
                break
            f.write(b)
            h.update(b)
            done += len(b)
            if done - told >= 1 << 19 or done == total:
                emit("BYTES", done, total)
                told = done
    if h.hexdigest() != sha256.lower():
        os.remove(tmp)
        raise ValueError("the download's SHA-256 is %s, not the catalogue's %s: nothing installed"
                         % (h.hexdigest(), sha256))
    os.replace(tmp, dest)


def windows_name(posix):
    """A POSIX name as Wine's Z: drive names it."""
    return "Z:" + posix.replace("/", "\\")


def rostool(*args):
    t = os.path.join(HERE, "bin", "rostool")
    if not os.path.exists(t):
        t = os.path.join(WIN, "bin", "rostool")
    if os.path.exists(t):
        return subprocess.run([t] + list(args)).returncode
    emit("PROGRESS", "(no rostool: %s not done)" % " ".join(args))
    return 1


def type_tree(d):
    for root, _dirs, _files in os.walk(d):
        rostool("types", root)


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


def lay_out(e, download, prog):
    """The program's files into prog (the application's prog directory)."""
    if e["kind"] == "exe":
        shutil.copyfile(download, os.path.join(prog, e["program"] + ",fd9"))
    elif e["kind"] == "zip":
        with zipfile.ZipFile(download) as z:
            names = z.namelist()
            # A zip with everything in one top directory: that directory's
            # contents.
            tops = {n.split("/", 1)[0] for n in names}
            strip = tops.pop() + "/" if len(tops) == 1 and all("/" in n for n in names) else ""
            for info in z.infolist():
                n = info.filename[len(strip):]
                if not n or n.endswith("/"):
                    continue
                if os.path.basename(n).lower() == "dolocalconf.xml":
                    continue              # settings in each person's own prefix (3.3)
                if ".." in n.split("/"):
                    raise ValueError("the zip names a file outside itself: %s" % info.filename)
                dest = os.path.join(prog, n)
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                with z.open(info) as src, open(dest, "wb") as out:
                    shutil.copyfileobj(src, out)
        exe = os.path.join(prog, e["program"])
        if os.path.exists(exe):
            os.rename(exe, exe + ",fd9")
    else:
        args = e["arguments"].replace("{dir}", windows_name(prog)).split()
        emit("STAGE", "Running %s's installer under Wine" % e["name"])
        r = subprocess.run(["/bin/sh", os.path.join(WIN, "bin", "wine"), download] + args,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        exe = os.path.join(prog, e["program"])
        if not os.path.exists(exe):
            raise RuntimeError("the installer did not put %s in the application (exit %d)"
                               % (e["program"], r.returncode))
        os.rename(exe, exe + ",fd9")


def install(e, db, data, appswin=None):
    """$.Apps.Windows.!<name> (or appswin.!<name>: the person's own
    $HOME/Apps/Windows for an install for them alone, CardImage 2.6) for
    catalogue entry e; returns the database record."""
    APPSWIN = appswin or globals()["APPSWIN"]
    if not APPSWIN:
        raise RuntimeError("there is no boot disc's Apps.Windows to install into")
    wc = core()
    work = os.path.join(data, "winwork")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    os.makedirs(APPSWIN, exist_ok=True)
    stage = stage_dir(APPSWIN)
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)
    try:
        emit("STAGE", "Fetching %s %s from its maker" % (e["name"], e["version"]))
        emit("FILE", e["url"])
        download = os.path.join(work, os.path.basename(e["url"]))
        fetch(e["url"], download, e["sha256"])
        emit("STAGE", "Making !%s" % e["name"])
        d = os.path.join(stage, "!" + e["name"])
        prog = os.path.join(d, "prog")
        os.makedirs(prog)
        lay_out(e, download, prog)
        exe = os.path.join(prog, e["program"] + ",fd9")
        image = wc.icon_of(exe, 0)
        info = {"Source": "portable", "Program": e["program"], "Owner": "AppStore",
                "Package": "win:" + e["id"], "Version": e["version"], "Licence": e["licence"],
                "Made": time.strftime("%d/%m/%Y %H:%M")}
        wc.make_app(stage, e["name"], image, info, "%s %s, from %s.  Licence: %s."
                    % (e["name"], e["version"], e["homepage"], e["licence"]))
        # Typed, dated, given $.Apps.Windows's group and its sprites while still
        # under the hidden staging name, so the Filer never shows it untyped.
        type_tree(d)
        for root, dirs, _files in os.walk(d):
            for x in [root] + [os.path.join(root, y) for y in dirs]:
                try:
                    os.utime(x, None)
                except OSError:
                    pass
        rostool("share", d)
        rostool("cli", "IconSprites " + riscos(os.path.join(d, "!Sprites")))
        dest = os.path.join(APPSWIN, "!" + e["name"])
        if os.path.exists(dest):
            old = wc.read_winapp(dest)
            if old.get("Package") != "win:" + e["id"]:
                raise RuntimeError("Apps.Windows already has a !%s that the AppStore did not install" % e["name"])
            shutil.rmtree(dest)
        emit("STAGE", "Installing !%s into Apps.Windows" % e["name"])
        emit("FILE", riscos(dest))
        os.rename(d, dest)
        rostool("cli", "Filer_Boot " + riscos(dest))
    finally:
        shutil.rmtree(stage, ignore_errors=True)
        shutil.rmtree(work, ignore_errors=True)
    return {"package": "win:" + e["id"], "version": e["version"], "packages": {}, "shared": [],
            "dir": dest, "installed": time.strftime("%d/%m/%Y %H:%M")}
