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
# Stage A: install closure (debcore's rules, plus the soname pass by Contents)
# for every catalogue app. Output closures.json.
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sweepenv import MK, W, SYMS, OURS, COMPAT
import debcore
ar = debcore.Archive()
stop, skips = debcore.stops_and_skips(ar)
skip = ("-data", "-common", "-doc", "-dbg", "-dev")
apps = []
for name in sorted(ar.apps):
    fi = ar.pk.get(name)
    if not fi or name.endswith(skip) or fi.get("Section", "").endswith(("libs", "libdevel", "kernel")):
        continue
    apps.append(name)
print(len(apps), "apps")
res = {}
for n in apps:
    order, _ = debcore.closure(ar, [n], stop - {n}, skips)
    res[n] = order
    debcore.notes.clear()
allp = set(p for o in res.values() for p in o)
print(len(allp), "unique packages")
sz = sum(int(ar.pk[p].get("Size", 0)) for p in allp)
cached = set(os.listdir(SYMS))
unc = [p for p in allp if os.path.basename(ar.pk[p]["Filename"]) + ".json" not in cached]
print("download MB total", sz >> 20, "uncached", len(unc), sum(int(ar.pk[p].get("Size", 0)) for p in unc) >> 20)
json.dump(res, open("closures.json", "w"))
