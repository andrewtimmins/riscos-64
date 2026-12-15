#!/usr/bin/env -S python3 -I
"""closure.py <Packages> <ours-file> <skip-file> pkg...: Debian dependency closure,
stopping at packages we provide (ours) or deliberately leave out (skip)."""
import re, sys
pk = {}; prov = {}
cur = {}
def flush():
    if cur.get('Package'):
        pk[cur['Package']] = dict(cur)
        for p in re.split(r',\s*', cur.get('Provides', '')):
            if p: prov.setdefault(p.split()[0], cur['Package'])
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    line = line.rstrip('\n')
    if not line:
        flush(); cur = {}; continue
    if line[0] in ' \t': continue
    k, _, v = line.partition(':'); cur[k] = v.strip()
flush()
def words(f): return {l.split('#')[0].strip() for l in open(f) if l.split('#')[0].strip()}
ours, skip = words(sys.argv[2]), words(sys.argv[3])
pats = [re.compile(s) for s in skip if any(c in s for c in '*^$[')]
def skipped(n): return n in skip or any(p.fullmatch(n) for p in pats)
seen, order, why = set(), [], {}
stack = [(p, 'root') for p in sys.argv[4:]]
while stack:
    n, w = stack.pop()
    n = n.split(':')[0]
    if n in seen or n in ours or skipped(n): continue
    if n not in pk:
        if n in prov: n = prov[n]
        else: print('MISSING', n, 'from', w, file=sys.stderr); continue
        if n in seen or n in ours or skipped(n): continue
    seen.add(n); order.append(n); why[n] = w
    deps = pk[n].get('Pre-Depends', '') + ',' + pk[n].get('Depends', '')
    for d in re.split(r',\s*', deps):
        if not d.strip(): continue
        alts = [a.strip().split()[0] for a in d.split('|')]
        if any(a.split(':')[0] in ours or a.split(':')[0] in seen for a in alts): continue
        pick = next((a for a in alts if not skipped(a.split(':')[0]) and (a.split(':')[0] in pk or a.split(':')[0] in prov)), None)
        if pick: stack.append((pick, n))
        elif not all(skipped(a.split(':')[0]) for a in alts):
            print('UNRESOLVED', d, 'from', n, file=sys.stderr)
tot = inst = 0
for n in sorted(order):
    p = pk[n]; tot += int(p.get('Size', 0)); inst += int(p.get('Installed-Size', 0))
    print(n, p['Version'], p.get('Size'), p.get('Installed-Size'), p['Filename'], '<-', why[n])
print('TOTAL', len(order), 'packages', tot // 1048576, 'MB download', inst // 1024, 'MB installed', file=sys.stderr)
