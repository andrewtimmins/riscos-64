#!/usr/bin/env -S python3 -I
"""Tools/posix/summary.py OUT: totals per area from OUT/tests.txt, build.txt and
results/*.txt (name RESULT code secs), as a table, and the build failures by class."""
import collections, glob, os, sys
out = sys.argv[1]
area_of = {}
for line in open(os.path.join(out, 'areas.txt')) if False else []:
    pass
tests = {}
for l in open(os.path.join(out, 'tests.txt')):
    i, kind, src = l.split()
    p = src.split('/')
    if p[0] == 'conformance' and p[1] == 'interfaces': a = p[2]
    elif p[0] == 'conformance': a = p[1] + '_' + p[2]
    else: a = p[0] + '_' + p[1]
    tests[i] = (a, kind)
build = {}
for l in open(os.path.join(out, 'build.txt')):
    f = l.split(None, 3)
    build[f[0]] = f[1:]
res = {}
for f in glob.glob(os.path.join(out, 'results', '*.txt')):
    for l in open(f):
        w = l.split()
        if len(w) >= 4 and not w[0].startswith('posixrun'): res[w[0]] = w[1]
cols = ['PASS', 'FAIL', 'UNRESOLVED', 'UNSUPPORTED', 'UNTESTED', 'HUNG', 'CRASHED', 'EXECFAIL', 'EXITED', 'NOTRUN']
rows = collections.defaultdict(collections.Counter)
for i, (a, kind) in tests.items():
    r = rows[a]
    if kind == 'buildonly':
        r['bo_built' if build.get(i, ['?'])[0] == 'OK' else 'bo_failed'] += 1
        continue
    if build.get(i, ['?'])[0] == 'OK':
        r['built'] += 1
        r[res.get(i, 'NOTRUN')] += 1
    else:
        r['buildfail'] += 1
hdr = ['area', 'built', 'bfail'] + [c[:5] for c in cols] + ['bo_ok', 'bo_bad']
print(' '.join(h.ljust(6) if n else h.ljust(28) for n, h in enumerate(hdr)))
tot = collections.Counter()
for a in sorted(rows):
    r = rows[a]; tot.update(r)
    vals = [r['built'], r['buildfail']] + [r[c] for c in cols] + [r['bo_built'], r['bo_failed']]
    print(a.ljust(28) + ' ' + ' '.join(str(v).ljust(6) for v in vals))
vals = [tot['built'], tot['buildfail']] + [tot[c] for c in cols] + [tot['bo_built'], tot['bo_failed']]
print('TOTAL'.ljust(28) + ' ' + ' '.join(str(v).ljust(6) for v in vals))
