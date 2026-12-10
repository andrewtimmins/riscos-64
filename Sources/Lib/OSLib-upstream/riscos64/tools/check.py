#!/usr/bin/env python3
"""check.py: every SWI RiscOS-64 provides must have an OSLib definition (OSLib 7.00's,
or one of ours: made by mkswi.py or written in riscos64/swi), or be named in
riscos64/swi/UNDEFINED with a reason.  A new SWI in a cmhg header or the kernel's
table without one fails.  So does a name in UNDEFINED that has been defined, or that
no longer exists, so that the list cannot go stale.  Part of RiscOS-64 (Apache-2.0).

  check.py TREE WORK            check, print the counts
  check.py TREE WORK --write    rewrite riscos64/swi/UNDEFINED from what is undefined now
"""
import glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import inventory

def own_numbers(dirs):
    nums = {}
    for d in dirs:
        for f in glob.glob(os.path.join(d, '*.swi')):
            t = re.sub(r'//[^\n]*', '', open(f).read())
            for m in re.finditer(r'(\w+)\s*=\s*\(\s*NUMBER\s+(0x|&)?([0-9A-Fa-f]+)', t):
                nums.setdefault(int(m.group(3), 16), []).append(m.group(1))
    return nums

def main():
    tree, work = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    rs = os.path.join(tree, 'Sources/Lib/OSLib-upstream/riscos64/swi')
    ours = inventory.cmhg_swis(tree)
    ours.update(inventory.kernel_swis(tree))
    have = inventory.oslib_numbers(tree)
    mine = own_numbers([os.path.join(work, 'swi'), rs])
    undefined_file = os.path.join(rs, 'UNDEFINED')
    missing = {n: v for n, v in ours.items() if n not in have and n not in mine}
    key = lambda n: '%s_%s' % ours[n]
    notes = {}
    if os.path.exists(undefined_file):
        for l in open(undefined_file):
            if l.strip() and not l.startswith('#'):
                p = l.split(None, 2)
                notes[int(p[1], 16)] = p[2].strip() if len(p) > 2 else ''
    if '--write' in sys.argv:
        with open(undefined_file, 'w') as o:
            o.write('# SWIs RiscOS-64 provides that have no OSLib definition yet: \'Prefix_Name  number\'.\n'
                    '# check.py fails a SWI that is in neither OSLib 7.00, riscos64/swi, mkswi.py\'s output\n'
                    '# nor this list, and a name here that has been defined or has gone.  To take one off:\n'
                    '# write its definition (riscos64/swi/<Module>.swi) from the module\'s SWI handler.\n'
                    '# A third column is why it stays: the code does nothing with it, or its registers are unclear.\n'
                    '# TODO: OS_Hypervisor is on branch thyp2, not in this tree: add it (the kernel\'s SWIs file, mkswi does\n'
                    '# the rest) when it merges; OS_VM\'s reasons come from the kernel file as they are added.\n')
            for n in sorted(missing):
                o.write(('%s %#x %s\n' % (key(n), n, notes.get(n, ''))).rstrip() + '\n')
        print('check: wrote %d names' % len(missing))
        return 0
    exempt = {}
    if os.path.exists(undefined_file):
        for l in open(undefined_file):
            if l.strip() and not l.startswith('#'):
                a, b = l.split()[:2]
                exempt[int(b, 16)] = a
    bad = []
    # a definition's name must be its SWI's (a reason's: the SWI's name then the reason's)
    for n, names in sorted(mine.items()):
        if n not in ours:
            bad.append('%#x is defined (%s) but no module has that SWI' % (n, names[0]))
            continue
        pre, nm = ours[n]
        for d in names:
            want = (pre + nm).lower()
            if pre == 'OS':
                want = 'os' + nm.lower()
            if not d.lower().replace('_', '').startswith(want):
                bad.append('%#x is %s_%s in the tree but %s in the definitions' % (n, pre, nm, d))
    for n in sorted(missing):
        if n not in exempt:
            bad.append('%s (%#x) has no OSLib definition: add riscos64/swi/%s.swi or a SWIs file for swigen' % (key(n), n, ours[n][0]))
    for n, a in sorted(exempt.items()):
        if n not in ours:
            bad.append('%s (%#x) is in riscos64/swi/UNDEFINED but no module has it any more' % (a, n))
        elif n not in missing:
            bad.append('%s (%#x) is defined now: take it off riscos64/swi/UNDEFINED' % (a, n))
    covered = len(ours) - len(missing)
    print('check: %d SWIs in the tree (kernel table and cmhg headers); %d have an OSLib definition '
          '(%d OSLib 7.00, %d RiscOS-64\'s own); %d are listed in riscos64/swi/UNDEFINED'
          % (len(ours), covered, sum(1 for n in ours if n in have),
             sum(1 for n in ours if n not in have and n in mine), len(missing)))
    for b in bad:
        print('check: FAIL ' + b)
    return 1 if bad else 0

sys.exit(main())
