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
import json, collections, re, sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
r = json.load(open("analysis.json"))
BIG = 1000 * 1024
cls = {}
unst = json.load(open("unstubbable.json")) if os.path.exists("unstubbable.json") else {}
gap = collections.Counter()   # gap -> apps blocked (primary reason)
gap_any = collections.Counter()
for a, v in r.items():
    reasons = []
    if v["noprog"] and v["interp"]:
        reasons.append(("interp", "%s program" % v["interp"][0]))
    elif v["noelf"]:
        reasons.append(("other", "no program of its own (scripts or data only)"))
    for so in [x for x in v["missing_so"] if x not in ("libgegl-npd-0.4.so",)]:   # aliases
        reasons.append(("lib", "library nobody gives: %s" % so))
    if v["xtk"]:
        reasons.append(("x", "X11 toolkit: %s" % v["xtk"][0]))
    wl = [t for t in v["wtk"] if t != "Wayland"]
    if v["x11"] and not v["wtk"] and not v["xtk"]:
        reasons.append(("x", "X11 toolkit: Xlib/XCB only"))
    if v["glx"] and not v["egl"] and not v["xtk"]:
        reasons.append(("x", "X11 toolkit: GLX only"))
    for n, ver in v["miss_glibc"].items():
        reasons.append(("clib", "C library: %s" % n))
    objs = [n for n, s in v["miss_obj"].items() if not n.startswith("epoxy_glX")]
    if objs:
        reasons.append(("data", "data symbols missing (%s)" % ", ".join(sorted(objs)[:3])))
    if a in unst and not any(k == "interp" for k, _ in reasons):
        py = any(n.startswith(("Py", "_Py")) for n in unst[a])
        reasons.append(("interp" if py else "data", "Python extension modules (Debian's Python)" if py else
                        "names no stub can stand for (%s)" % ", ".join(unst[a][:2])[:60]))
    if v["size_kb"] > BIG:
        reasons.append(("big", "too big (%d MB)" % (v["size_kb"] >> 10)))
    for k, why in reasons:
        gap_any[why] += 1
    if not reasons:
        c = "likely"
    elif reasons[0][0] == "x" or (any(k == "x" for k, _ in reasons) and reasons[0][0] in ("big",)):
        c = "x"
    else:
        c = "gap"
    if reasons:
        gap[reasons[0][1]] += 1
    cls[a] = (c, reasons)
cnt = collections.Counter(c for c, _ in cls.values())
print(cnt)
print("PRIMARY"); [print(" %4d %s" % (n, k)) for k, n in gap.most_common(40)]
print("ANY"); [print(" %4d %s" % (n, k)) for k, n in gap_any.most_common(40)]
json.dump({a: [c, [w for _, w in rs]] for a, (c, rs) in cls.items()}, open("classes.json", "w"))
