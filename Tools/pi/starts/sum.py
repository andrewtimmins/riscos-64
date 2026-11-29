#!/usr/bin/env python3
"""Tools.pi.starts.sum.py <result dir>: one start's timeline from t.sh's files;
with the Pinebook's serial log ($PBP_SERIAL, if set) the kernel's lines for it."""
import os, re, sys
d = sys.argv[1]
def rd(n):
    p = os.path.join(d, n)
    return open(p, errors='replace').read() if os.path.exists(p) else ''
pre, post, wl, app = rd('pre.txt'), rd('post.txt'), rd('wl.txt'), rd('app.txt')
def num(pat, s):
    m = re.search(pat, s)
    return float(m.group(1)) if m else None
t0 = num(r't0 ([0-9.]+)', pre)
ev = []
lb = num(r'tstart: launch began ([0-9.]+)', app); ev.append(('launch script began', lb))
pr = num(r'tstart: program run at ([0-9.]+)', app); ev.append(('program run', pr))
le = num(r'loader entered at ([0-9.]+)', app); ev.append(('loader entered', le))
mn = num(r'main\(\) at ([0-9.]+)', app); ev.append(('main() (ctors done)', mn))
win = None
for m in re.finditer(r'client (\S+): a window shown, (\d+)x(\d+), at ([0-9.]+) s', wl):
    win = float(m.group(4)); break
ev.append(('first window shown', win))
print('== %s' % d)
if t0 is None:
    print('no t0'); sys.exit()
for name, t in ev:
    if t is not None:
        print('  %-24s +%7.0f ms' % (name, (t - t0) * 1000))
m = re.search(r'loading (\d+) us, relocating (\d+) us', app)
if m: print('  loader: loading %d ms, relocating %d ms' % (int(m.group(1)) / 1000, int(m.group(2)) / 1000))
m = re.search(r'constructors (\d+) us', app)
if m: print('  constructors %d ms' % (int(m.group(1)) / 1000))
for l in app.splitlines():
    if l.startswith('ld.so statistics: loaded:') or l.startswith('ld.so statistics: constructors:'):
        print('  ' + l[18:])
def disk(s):
    out = {}
    for l in s.splitlines():
        f = l.split()
        if len(f) >= 14 and f[0].isdigit():
            out[f[2]] = [int(x) for x in f[3:14]]
    return out
a, b = disk(pre), disk(post)
for k in b:
    if k in a:
        dl = [y - x for x, y in zip(a[k], b[k])]
        if dl[0] or dl[4]:
            print('  disk %s: %d reads, %d KB, %d ms reading; %d writes, %d KB' %
                  (k, dl[0], dl[2] // 2, dl[3], dl[4], dl[6] // 2))
if win is None and 'error' in app.lower():
    print('  app log tail:\n    ' + '\n    '.join(app.splitlines()[-8:]))
# The kernel's lines for the start, from the Pinebook's serial log.
SER = os.environ.get('PBP_SERIAL', '')
t1 = num(r't1 ([0-9.]+)', post)
if t1 and SER and os.path.exists(SER):
    import subprocess
    tail = subprocess.run(['tail', '-c', '30000000', SER], capture_output=True).stdout.decode('latin-1')
    keep = ('an ELF program', 'its interpreter', 'holds Linux code', 'ended with', 'a window shown', 'connected')
    b = tail.rfind('Kernel: RiscOS-64 kernel')
    if b > 0: tail = tail[b:]
    inr = False
    for l in tail.splitlines():
        m = re.match(r'^\[\s*([0-9]+\.[0-9]+)\]', l)
        if m:
            inr = t0 - 0.01 <= float(m.group(1)) <= t1
        if not inr:
            continue
        if any(k in l for k in keep) and not re.search(r', (sh|id|awk|tr|date|rm|mkdir|cp|mv|grep|sed|tail|cat|wc|sleep|tstamp|bash): ', l):
            print('   ', (('+%6.0f ms ' % ((float(m.group(1)) - t0) * 1000)) if m else '           ') + (l[l.find(']') + 2:] if m else l)[:150])
