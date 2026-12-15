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
# Stage B: per-deb ELF symbol data for every arch-specific package in any
# closure, cached in debsyms/ (sweepenv); debs deleted after.
import json, os, sys, tempfile, shutil, urllib.request, hashlib
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
import debcore, purepy
import subprocess
def _dynsyms(path):
    r = subprocess.run(["readelf", "-W", "--dyn-syms", path], capture_output=True)
    out = r.stdout.decode("utf-8", "replace")
    d, u = {}, []
    for line in out.splitlines():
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
    return d, u
debcore.dynsyms = _dynsyms
HERE = W
DL = os.path.join(HERE, "dl"); os.makedirs(DL, exist_ok=True)

def work(item):
    fn, url, sha = item
    key = os.path.join(SYMS, fn + ".json")
    if os.path.exists(key):
        return fn, "cached"
    path = os.path.join(DL, fn)
    root = tempfile.mkdtemp(prefix="sw-", dir=HERE)
    try:
        for attempt in range(3):
            try:
                urllib.request.urlretrieve(url, path)
                h = hashlib.sha256(open(path, "rb").read()).hexdigest()
                if h == sha:
                    break
            except Exception as e:
                err = e
        else:
            return fn, "fetch failed"
        purepy.deb_extract(path, root, lambda x: None)
        out = []
        for dp, dn, fns in os.walk(root):
            for fl in fns:
                p = os.path.join(dp, fl)
                if os.path.islink(p) or not os.path.isfile(p):
                    continue
                with open(p, "rb") as fh:
                    if fh.read(4) != b"\x7fELF":
                        continue
                info = debcore.elf_info(p)
                d, u = debcore.dynsyms(p)
                out.append({"f": os.path.relpath(p, root), "so": info[0] if info else None,
                            "needed": info[1] if info else [],
                            "def": sorted(d), "und": [x for x in u if not x[3]]})
        json.dump(out, open(key + ".part", "w"))
        os.replace(key + ".part", key)
        return fn, "ok %d" % len(out)
    except Exception as e:
        return fn, ("error %r" % (e,))[:200]
    finally:
        shutil.rmtree(root, ignore_errors=True)
        if os.path.exists(path):
            os.remove(path)

if __name__ == "__main__":
    ar = debcore.Archive()
    res = json.load(open(os.path.join(HERE, "closures.json")))
    extra = sys.argv[1:]
    allp = set(p for o in res.values() for p in o) | set(x for x in extra if x in ar.pk)
    items = []
    for p in sorted(allp, key=lambda p: -int(ar.pk[p].get("Size", 0))):
        f = ar.pk[p]["Filename"]
        if f.endswith("_all.deb"):
            continue
        items.append((os.path.basename(f), ar.base[p] + "/" + f, ar.pk[p]["SHA256"]))
    print(len(items), "packages", flush=True)
    n = 0
    with Pool(10) as pool:
        for fn, st in pool.imap_unordered(work, items):
            n += 1
            if not st.startswith(("ok", "cached")) or n % 100 == 0:
                print(n, fn, st, flush=True)
    print("done", flush=True)
