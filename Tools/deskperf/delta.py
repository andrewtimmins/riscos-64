#!/usr/bin/env python3
"""delta.py A B: what the desktop did between two snap.sh snapshots."""
import re, sys
def nums(path):
    t = open(path).read().splitlines()
    d = {'wall': float(t[0])}
    s = "\n".join(t[1:])
    def g(name, pat, conv=int):
        m = re.search(pat, s)
        if m: d[name] = conv(m.group(1))
    g('composites', r'put together (\d+) times')
    g('asked', r'asked (\d+)')
    g('comp_ms', r'(\d+) ms of it')
    g('kpixels', r'(\d+) thousand pixels put down')
    g('flips', r'pages flipped (\d+) times')
    g('copy_kpix', r'(\d+) thousand pixels copied to the hidden page')
    g('copy_us', r'hidden page in (\d+) us')
    g('furn_us', r'furniture (\d+) us')
    g('furn_n', r'over (\d+) paints')
    g('font_calls', r'Font_Paint (\d+) calls')
    g('font_us', r'calls, (\d+) us')
    g('polls', r'polls (\d+)')
    g('wakeups', r'wakeups (\d+)')
    g('lock_sleeps', r'lock sleeps (\d+)')
    g('swis_in_polls', r'SWIs in polls (\d+)')
    g('wlock_over5', r'longest hold \d+ us.*?, (\d+) over 5 ms')
    g('wlock_over20', r'longest hold \d+ us.*?over 5 ms, (\d+) over 20 ms')
    g('wwait_over5', r'longest wait \d+ us.*?, (\d+) over 5 ms')
    g('wwait_over20', r'longest wait \d+ us.*?over 5 ms, (\d+) over 20 ms')
    g('rlock_holds', r'(\d+) holds, held')
    g('rlock_waits', r'; (\d+) waits, ')
    g('rlock_wait_ms', r'waits, (\d+) ms waited')
    return d
a, b = nums(sys.argv[1]), nums(sys.argv[2])
import re as _re
_l = _re.search(r'lock: longest hold.*', open(sys.argv[2]).read())
print('Wimp lock since the first snapshot (taken with -reset):', _l.group(0)[6:] if _l else '?')
dd = {k: b[k] - a[k] for k in b if k in a}
w = dd['wall']
print(f"wall {w:.2f} s")
for k in ['composites','asked','comp_ms','kpixels','flips','copy_kpix','copy_us','furn_n','furn_us','font_calls','font_us','polls','wakeups','lock_sleeps','swis_in_polls','rlock_holds','rlock_waits','rlock_wait_ms']:
    if k in dd: print(f"  {k:14s} {dd[k]}")
if dd.get('composites'):
    c = dd['composites']
    print(f"  per composite: {dd.get('comp_ms',0)*1000/c:.0f} us, {dd.get('kpixels',0)/c:.0f} kpix")
if dd.get('flips'):
    print(f"  per flip copy: {dd.get('copy_us',0)/dd['flips']:.0f} us, {dd.get('copy_kpix',0)/dd['flips']:.0f} kpix")
if dd.get('furn_n'):
    print(f"  per furniture paint: {dd['furn_us']/dd['furn_n']:.0f} us")
if dd.get('font_calls'):
    print(f"  per Font_Paint: {dd['font_us']/dd['font_calls']:.1f} us")
