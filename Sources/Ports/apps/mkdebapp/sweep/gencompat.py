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
import json, sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
o=json.load(open("final.json"))
C=COMPAT
lines=open(C).read().split("\n")
mark=lines.index("# tsweep catalogue sweep") if "# tsweep catalogue sweep" in lines else None
if mark is not None: lines=lines[:mark]
while lines and not lines[-1]: lines.pop()
have={l.split("\t")[0] for l in lines if l and not l.startswith("#")}
out=lines+["# tsweep catalogue sweep",
"# The rest of the catalogue, from the host check of 25/11/2026 (every ELF",
"# file in each install closure against what RiscOS-64 gives: Doc.Plans.",
"# DebianApps-Compat 6).  \"no\" is only for what cannot work here today: an",
"# X11-only toolkit (there is no X server), a program in Debian's Python,",
"# Perl or another interpreter, a library nobody gives; the rest is untested,",
"# with the toolkit it draws with."]
def xwhy(r):
    t=r.split(": ",1)[1] if ": " in r else r
    return "needs an X server (%s): none here yet" % t
for a in sorted(o):
    if a in have: continue
    v=o[a]; rs=v["reasons"]
    if v["class"]=="x":
        out.append("%s\tno\t\t%s" % (a, xwhy(rs[0])))
    elif v["class"]=="gap":
        r=rs[0]
        if r.startswith("too big"):
            out.append("%s\tuntested\t\thost check: %s for most cards" % (a, r))
        else:
            if r.startswith("program over 31 MB"):
                r = "its program is over 31 MB, more than a program may be here yet" + r[r.rindex(" ("):]
            elif r.startswith("LibreOffice"):
                r = "install !LibreOffice instead: the same Debian LibreOffice, made for RiscOS-64 (mklibreoffice)"
            elif (" program" in r or "Python" in r) and not r.startswith("no program"):
                k = r.split(" program")[0].split(" extension")[0]
                r = "a %s program for Debian's interpreter (ours is native; its modules differ)" % k
            elif r.startswith("C library: "):
                r = "needs %s, which the C library lacks" % r[11:]
            r = r.replace("library nobody gives:", "needs a library nobody gives:")
            out.append("%s\tno\t\t%s" % (a, r))
    else:
        tk=v["tk"]
        if rs:
            note=rs[0]
        elif tk=="terminal":
            note="host check: a terminal program (no window of its own)"
        else:
            extra=", ".join(v["rt"])
            note="host check: likely to start (%s%s; %s)" % (tk, ", "+extra if extra else "",
                  "toolkit proven here" if v["conf"]=="proven" else "toolkit not yet proven here")
        out.append("%s\tuntested\t\t%s" % (a, note))
open(C,"w").write("\n".join(out)+"\n")
print(len(out))
