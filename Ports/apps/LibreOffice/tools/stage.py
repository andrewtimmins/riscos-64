#!/usr/bin/env -S python3 -I
"""stage.py <root> <src rel> <dst>: copy <root>/<src> to <dst>, every symbolic
link resolved inside <root> (absolute targets are taken as <root>/...)."""
import os, shutil, sys
root, src, dst = sys.argv[1], sys.argv[2], sys.argv[3]
def resolve(p, depth=0):
    while os.path.islink(p):
        t = os.readlink(p)
        p = os.path.join(root, t.lstrip('/')) if t.startswith('/') else os.path.normpath(os.path.join(os.path.dirname(p), t))
        depth += 1
        if depth > 40: return None
    # resolve links in parent components too
    parts = os.path.relpath(p, root).split(os.sep)
    cur = root
    for c in parts:
        cur = os.path.join(cur, c)
        if os.path.islink(cur): return resolve(cur, depth + 1)
    return p if os.path.exists(p) else None
def copy(s, d):
    r = resolve(s)
    if r is None: print('dangling', s, file=sys.stderr); return
    if os.path.isdir(r):
        os.makedirs(d, exist_ok=True)
        for n in sorted(os.listdir(r)): copy(os.path.join(r, n), os.path.join(d, n))
    else:
        shutil.copy2(r, d)
copy(os.path.join(root, src), dst)
