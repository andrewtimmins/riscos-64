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
#
# Adds "returns Rn" (or "returns -") after each "c <name>" line of a SWI
# definitions file that has none, from which output register OSLib's plain
# function of that name returns (a fact of the interface; swigen -o makes the
# plain veneer from it).  Run once, then read the result; OSLIB_DIR is the
# folder with Core, Computer, User ... below which are oslib/h.
#
#   OSLIB_DIR=... addreturns.py <defs file> [...]       (rewrites in place)

import glob, os, re, sys

text = ''
for f in glob.glob(os.environ['OSLIB_DIR'] + '/*/oslib/h/*'):
    if os.path.isfile(f) and not os.path.basename(f).startswith('.'):
        text += open(f, encoding='latin-1').read()

ret = {}
for m in re.finditer(r'/\* -{20,}\n \* Function:\s+(\w+)\(\)\n(.*?)\*/', text, re.S):
    r = re.search(r'Returns:\s+(R\d+|psr)', m.group(2))
    ret[m.group(1)] = r.group(1) if r else None

for path in sys.argv[1:]:
    lines = open(path).read().split('\n')
    out, i = [], 0
    while i < len(lines):
        l = lines[i]
        out.append(l)
        m = re.match(r'(\s*)c (\w+)\s*$', l)
        if m and not (i + 1 < len(lines) and lines[i + 1].strip().startswith('returns')):
            r = ret.get(m.group(2))
            # Is that register one of the veneer's outputs?
            j, outs = i + 1, set()
            while j < len(lines) and re.match(r'\s+(in|out) ', lines[j]):
                mm = re.match(r'\s+out (R\d+) ', lines[j])
                if mm:
                    outs.add(mm.group(1))
                j += 1
            out.append('%sreturns %s' % (m.group(1), r if r in outs else '-'))
        i += 1
    open(path, 'w').write('\n'.join(out))
