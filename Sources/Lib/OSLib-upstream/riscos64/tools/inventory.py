#!/usr/bin/env python3
"""inventory.py: every SWI RiscOS-64 provides that OSLib 7.00 has no definition for,
made by machine from the tree's own sources (not from memory).

Sources read:
  Sources/**/cmhg/*Hdr    swi-chunk-base-number and swi-decoding-table of every module
  Sources/Kernel/SWIs     the kernel's SWI table (swigen format)
  Sources/**/SWIs         swigen SWI definitions (registers; used by mkswi.py)
OSLib's numbers come from upstream/Source/*/oslib/*.swi.

  inventory.py TREE            print the counts and the list
  inventory.py TREE --json F   also write the list as JSON
Part of RiscOS-64 (Apache-2.0)."""
import glob, json, os, re, subprocess, sys

def cmhg_swis(tree):
    out = {}   # number -> (module, name)
    files = subprocess.run(['git', '-C', tree, 'ls-files', 'Sources'], capture_output=True, text=True).stdout.split()
    for f in files:
        if '/cmhg/' not in f or f.split('/')[-1].startswith('._') or '/Ports/' in f or '/test/' in f or 'Skeleton' in f:
            continue
        t = open(os.path.join(tree, f), errors='replace').read()
        t = re.sub(r';[^\n]*', '', t)                    # cmhg comments
        m = re.search(r'swi-chunk-base-number:\s*(0x[0-9A-Fa-f]+|&[0-9A-Fa-f]+|\d+)', t)
        d = re.search(r'swi-decoding-table:\s*(\w+)\s*,((?:[^\n]*\n)+?)(?=\S+:|\s*\w+\(|\Z)', t)
        if not (m and d):
            continue
        base = int(m.group(1).replace('&', '0x'), 0)
        names = []
        for line in d.group(2).split('\n'):
            if re.match(r'\s*[\w-]+\s*(\(|:)', line) and not re.match(r'^\s+\w+(\s+\w+)*\s*$', line):
                break
            names += [w.strip(',') for w in line.split() if w.strip(',')]
        prefix = d.group(1)
        for i, n in enumerate(names):
            if n != '*' and not re.match(r'(Reserved\d+|[0-9A-F]{2})$', n):
                out[base + i] = (prefix, n)
    return out

def kernel_swis(tree):
    out = {}
    for l in open(os.path.join(tree, 'Sources/Kernel/SWIs')):
        m = re.match(r'swi &([0-9A-Fa-f]+) (\w+)', l)
        if m:
            out[int(m.group(1), 16)] = ('OS', m.group(2))
    return out

def oslib_numbers(tree):
    nums = {}
    for f in glob.glob(os.path.join(tree, 'Sources/Lib/OSLib-upstream/upstream/Source/*/oslib/*.swi')):
        t = re.sub(r'//[^\n]*', '', open(f, errors='replace').read())
        for m in re.finditer(r'(\w+)\s*=\s*\(\s*NUMBER\s+(&|0x)?([0-9A-Fa-f]+)', t):
            try:
                n = int(m.group(3), 16) if m.group(2) else int(m.group(3))
            except ValueError:
                continue
            nums[n & 0xFFFDFFFF] = m.group(1)
    return nums

def main():
    tree = os.path.abspath(sys.argv[1])
    ours = cmhg_swis(tree)
    ours.update(kernel_swis(tree))
    have = oslib_numbers(tree)
    missing = {n: v for n, v in sorted(ours.items()) if n not in have}
    mods = {}
    for n, (p, nm) in missing.items():
        mods.setdefault(p, []).append((n, nm))
    print('RiscOS-64 SWIs found: %d (kernel %d)' % (len(ours), len(kernel_swis(tree))))
    print('with an OSLib 7.00 definition (same number): %d' % (len(ours) - len(missing)))
    print('WITHOUT one: %d, in %d modules' % (len(missing), len(mods)))
    for p, l in sorted(mods.items()):
        print('  %-16s %3d  %s' % (p, len(l), ' '.join('%s' % x[1] for x in l)))
    if '--json' in sys.argv:
        json.dump({str(n): list(v) for n, v in missing.items()}, open(sys.argv[sys.argv.index('--json') + 1], 'w'))

if __name__ == '__main__':
    main()
