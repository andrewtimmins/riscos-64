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
# Final classification with overrides; writes final.json and compat-gen.txt
import json, collections
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
r=json.load(open("analysis.json")); c=json.load(open("classes.json"))
UNPROVEN_RT={"Qt WebEngine","WebKitGTK","WebKitGTK 6","GJS","embedded Python","SpiderMonkey"}
over = {
 "chromium": ("likely", "Chromium's own Wayland (ozone); in progress (tchrome)"),
 "tilix": ("likely", "GTK 3 through GtkD (loaded at run time)"),
 "polari": ("gap", "GJS (JavaScript) program"),
 "frozen-bubble": ("gap", "Perl program (Debian's Perl modules)"),
}
for a in r:
    if a.startswith("libreoffice-") and c[a][0] == "x":
        over[a] = ("gap", "LibreOffice: made as !LibreOffice by mklibreoffice (its GTK 3 plug-in, paths and compat), not by the store")
def main_tk(v):
    w=set(v["wtk"])
    for t in ("Qt 6","Qt 5","GTK 4","GTK 3","SDL 2"):
        if t in w: return t
    if any("SDL 1.2" in t for t in w): return "SDL 1.2"
    for t in ("SDL 3","FLTK 1.4","EFL","Wayland"):
        if t in w: return t
    return "terminal"
out={}
for a,(cl,rs) in c.items():
    v=r[a]
    if a in over:
        cl, why = over[a]; rs=[why]
    tk=main_tk(v)
    rt=sorted(set(v["tkx"]) & UNPROVEN_RT)
    if cl=="likely":
        conf = "proven" if tk in ("GTK 3","SDL 2","Wayland") and not rt else "unproven"
    else:
        conf = ""
    out[a]={"class":cl,"reasons":rs,"tk":tk,"conf":conf,"rt":rt,"mb":v["size_kb"]>>10,"desc":v["desc"],"tkx":v["tkx"]}
json.dump(out,open("final.json","w"),indent=0)
print(collections.Counter(o["class"] for o in out.values()))
print(collections.Counter((o["class"],o["conf"]) for o in out.values()))
print(collections.Counter(o["tk"] for o in out.values() if o["class"]=="likely"))
