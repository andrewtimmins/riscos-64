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
"""debfetch.py <cache dir> <package>...: the newest Debian 13 (trixie)
arm64 .deb of each name, from trixie-security if it has one, else trixie,
into the cache directory, its SHA256 checked against the package index
(Packages-trixie.xz and Packages-trixie-security.xz, which must be in the
cache, fetched by mkfirefox).  Prints each file's path and version."""
import hashlib
import lzma, sys, os, urllib.request
d=sys.argv[1]; want=sys.argv[2:]
idx={}
for s,base in (("trixie","http://deb.debian.org/debian"),("trixie-security","http://security.debian.org/debian-security")):
    for para in lzma.open(os.path.join(d,"Packages-%s.xz"%s),"rt").read().split("\n\n"):
        f={}
        for l in para.split("\n"):
            if l and not l[0].isspace() and ":" in l:
                k,v=l.split(":",1); f[k]=v.strip()
        if "Package" in f: idx[f["Package"]]=(base,f)
for p in want:
    if p not in idx: print("MISSING",p); continue
    base,f=idx[p]; fn=os.path.join(d,os.path.basename(f["Filename"]))
    if not os.path.exists(fn):
        urllib.request.urlretrieve(base+"/"+f["Filename"],fn+".part")
        os.rename(fn+".part",fn)
    if hashlib.sha256(open(fn,"rb").read()).hexdigest()!=f["SHA256"]:
        sys.exit("debfetch: %s does not match the index's SHA256" % fn)
    print(fn, f.get("Version"))
