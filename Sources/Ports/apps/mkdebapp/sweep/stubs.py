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
# The catalogue stub list: names our libraries lack that non-X apps' start-up
# chains import, never defined by a Debian library any non-X app carries.
import json, os, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
import debcore
ar = debcore.Archive()
r=json.load(open("analysis.json")); cl=json.load(open("closures.json")); c=json.load(open("classes.json"))
nonx=[a for a in r if c[a][0]!="x" and not r[a]["missing_so"] and not (r[a]["noprog"] and r[a]["interp"])]
D=collections.defaultdict(set)
cache={}
for a in nonx:
    for p in cl[a]:
        if p in cache: continue
        cache[p]=1
        f=os.path.join(SYMS, os.path.basename(ar.pk[p]["Filename"])+".json")
        if os.path.exists(f):
            for e in json.load(open(f)):
                for n in e["def"]: D[n].add(p)
need=collections.Counter(); typ={}; who=collections.defaultdict(set)
for a in nonx:
    v=r[a]
    for n,src in v["miss_func"].items(): need[n]+=1; typ[n]="FUNC"; who[n].add(src)
    for n,src in v["miss_obj"].items(): need[n]+=1; typ.setdefault(n,"OBJECT"); who[n].add(src)
import re
XBACK=re.compile(r"^(gdk_x11_|gtk_plug_|gtk_socket_|gdk_broadway_)")
ok=sorted(n for n in need if (n not in D or XBACK.match(n)) and not n.startswith("_Z") and not debcore.NEVER_STUB.match(n))
bad=sorted((n for n in need if n in D and not XBACK.match(n)), key=lambda n:-need[n])
print(len(need),"names,",len(ok),"stubbable,",len(bad),"defined by a carried library")
for n in bad[:25]: print("  ", n, need[n], sorted(D[n])[:3])
left=collections.Counter()
for a in nonx:
    v=r[a]; l=[n for n in list(v["miss_func"])+list(v["miss_obj"]) if n not in ok]
    if l: left[a]=l
print("non-X apps with names no stub may cover:", len(left))
for a,l in list(left.items())[:40]: print("  ",a,l[:4])
with open("stubs.txt","w") as f:
    for n in ok:
        f.write("%s %s %d %s\n"%(n,typ[n],need[n],",".join(sorted(x for x in who[n]))))
json.dump({a:l for a,l in left.items()}, open("unstubbable.json","w"))
