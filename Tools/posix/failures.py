#!/usr/bin/env -S python3 -I
"""Tools/posix/failures.py OUT [RESULT...]: for each test not PASS (or only the
given RESULT words), its result and the last line of its output, from
OUT/results/*.txt and *.log.  The first column is the test, then RESULT, then text."""
import glob, os, sys
out = sys.argv[1]; want = set(sys.argv[2:])
res = {}
for f in glob.glob(os.path.join(out, 'results', '*.txt')):
    for l in open(f):
        w = l.split()
        if len(w) >= 4 and not w[0].startswith('posixrun'): res[w[0]] = w[1:3]
txt = {}
for f in glob.glob(os.path.join(out, 'results', '*.log')):
    cur = None
    for l in open(f, errors='replace'):
        if l.startswith('== '): cur = l[3:].strip(); txt[cur] = []
        elif cur: txt[cur].append(l.strip())
for t in sorted(res):
    r = res[t][0]
    if r == 'PASS' or (want and r not in want): continue
    lines = [x for x in txt.get(t, []) if x]
    print(t, r, res[t][1], '|', ' / '.join(lines[-2:])[:200])
