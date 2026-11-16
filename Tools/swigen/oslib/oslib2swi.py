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
# A first draft of a module's SWI definitions (Tools.ReadMe, "swigen") from
# OSLib's C header for it, which says for every SWI and reason which
# register each argument is in and its C type (the "Input:", "Output:"
# and "Other notes: Calls SWI ... with R0 = ..." of each function's
# comment, and its x prototype).  The module's own SWI names (its cmhg
# decoding table) decide which are there.  Only facts are taken (which
# register holds what, the reason codes, the C names of the interface, so
# that code written for OSLib ports), never OSLib's text.  The draft
# is then read against the module's code and corrected by hand; it is not
# run by the build.
#
#   oslib2swi.py <OSLib h file[,more]> <prefix> <chunk> <cmhg file> > SWIs

import re, sys

h, prefix, chunk, cmhg = sys.argv[1], sys.argv[2], int(sys.argv[3], 0), sys.argv[4]
text = ''.join(open(f, encoding='latin-1').read() for f in h.split(','))

# The module's SWIs, in its decoding table's order.
c = open(cmhg).read()
m = re.search(r'swi-decoding-table:\s*\w+,\s*(.*?)(?:\n\s*\n|\n[a-z-]+:)', c, re.S)
names = m.group(1).split()

# SWI numbers by name from OSLib's #defines.
number = {}
for n, v in re.findall(r'#define\s+(' + prefix + r'_\w+)\s+0x([0-9A-Fa-f]+)\b', text):
    number.setdefault(int(v, 16), n.split('_', 1)[1])

def width(ctype, out):
    t = ' '.join(ctype.replace('const', '').replace('*', ' *').split()).replace('* *', '**')
    if out:                                   # an output: what it points to
        t = t[:-1].strip() if t.endswith('*') else t
    if t in ('char *', 'char*'):
        return 'string'
    if t.endswith('*') or t in ('os_error', 'byte const', 'void'):
        return 'pointer'
    if t in ('osbool', 'bool'):
        return 'bool'
    if t in ('byte', 'char'):
        return 'byte'
    if t in ('int', 'os_t', 'os_coord', 'font_scan_flags') or t.startswith('wimp_priority'):
        return 'int32'
    if re.search(r'(_w|_i|_t|_f|_menu_handle|_handle|_h|_key_no|_event_no|_message_list)$', t) \
            and not t.endswith('_list'):
        return 'handle'
    if re.search(r'(flags|bits|mask|_colour|_gcol|_action|_type|_style|_plot_code|_join|_cap)$', t) \
            or t == 'bits':
        return 'bits32'
    if t in ('os_mode', 'osspriteop_id', 'osspriteop_area'):
        return 'any'
    return 'int32'

funcs = []
for block in re.finditer(r'/\* -{20,}\n \* Function:\s+(\w+)\(\)\n(.*?)\*/\s*\n(extern os_error \*x\w+ \((.*?)\);)', text, re.S):
    fn, body, proto, args = block.group(1), block.group(2), block.group(3), block.group(4)
    calls = re.search(r'Calls SWI 0x([0-9A-Fa-f]+)(?: with (.*?))?\.\s*\n', body)
    if not calls:
        continue
    swi = int(calls.group(1), 16)
    fixed = calls.group(2) or ''
    # Only facts are taken from OSLib (registers, numbers, the interface's
    # names), none of its prose: the summary is the function's own name.
    desc = ' '.join(fn.split('_')[1:]).capitalize() or fn
    regs = {}
    for name, reg, way in re.findall(r'(\w+) - value of (R\d+) on (entry|exit)', body):
        regs[name] = (reg, way)
    # A block the SWI fills in: always R1 in these modules (the Wimp's).
    for name in re.findall(r'(\w+) - Partially filled in on entry', body):
        regs[name] = ('R1', 'entry')
    params = []
    for a in [x.strip() for x in args.split(',') if x.strip() and x.strip() != 'void']:
        mm = re.match(r'(.*?)(\w+)$', a)
        params.append((mm.group(1).strip(), mm.group(2)))
    funcs.append(dict(fn=fn, swi=swi, fixed=fixed, desc=desc, regs=regs, params=params,
                      component='component' in body))

print('# %s: drafted by Tools.swigen.oslib.oslib2swi from OSLib\'s %s, then read' % (prefix, ' and '.join(x.split('/')[-1] for x in h.split(','))))
print('# against the module.  Registers hold 64 bits; a "pointer" in a register')
print('# is 64 bits (Doc.Interface.ABI); blocks keep their 32-bit words (Doc.Plans.SDK, 4).')
print('prefix %s' % prefix)
print('chunk  &%X' % chunk)

# The C types the veneers name, declared for oslib/<module>.h: a handle is
# 32 bits (Doc.Interface.ABI), OSLib's scalars keep their kind with exact
# widths, and anything else is an incomplete struct until its block is
# written out by hand below (Doc.Plans.SDK, 4: words, not pointers).
base = {'int', 'char', 'void', 'bits', 'byte', 'osbool', 'os_error', 'os_t', 'os_colour',
        'os_mode', 'os_coord', 'os_box', 'os_ptr32', 'unsigned'}
used, byval = [], set()
for f in re.finditer(r'extern os_error \*x\w+ \((.*?)\);', text, re.S):
    for a in f.group(1).split(','):
        a = a.replace('const', ' ').strip()
        mm = re.match(r'(\w+)\s*(\**)', a)
        if not mm or mm.group(1) in base or re.match(r'os_|osspriteop_', mm.group(1)):
            continue                          # the shared ones: oslib/types.h
        if mm.group(1) not in used:
            used.append(mm.group(1))
        if not mm.group(2):
            byval.add(mm.group(1))
scalar = {'int': 'int32_t', 'bits': 'uint32_t', 'byte': 'uint8_t', 'unsigned': 'uint32_t',
          'char': 'char', 'short': 'int16_t'}
for t in used:
    td = re.search(r'typedef\s+(\w+)\s+' + t + r'\s*;', text)
    ptr = re.search(r'typedef\s+struct\s+(\w+)\s*\*\s*' + t + r'\s*;', text)
    if width(t, False) == 'handle':
        print('cdecl typedef uint32_t %s;' % t)
    elif td and td.group(1) in scalar:
        print('cdecl typedef %s %s;' % (scalar[td.group(1)], t))
    elif ptr:
        print('cdecl typedef struct %s *%s;' % (ptr.group(1), t))
    elif t in byval:
        print('cdecl typedef int32_t %s;   /* OSLib: by value */' % t)
    else:
        print('cdecl typedef struct %s %s;' % (t, t))
by_swi = {}
for f in funcs:
    by_swi.setdefault(f['swi'], []).append(f)

def regline(f, p):
    ctype, name = p
    reg, way = f['regs'].get(name, (None, None))
    if reg is None:
        return None
    out = way == 'exit'
    kind = 'out' if out else 'in '
    return '%s %s %-8s {%s %s} %s' % (kind, reg, width(ctype, out), ctype, name, name.replace('_', ' '))

for i, name in enumerate(names):
    swi = chunk + i
    fs = by_swi.get(swi, [])
    if not fs:
        print('swi &%02X %s' % (i, name))
        print('  summary     In the module, with no veneer in OSLib to take its registers from.')
        print('  safety      SAFE')
        print('  interrupts  caller')
        continue
    print('swi &%02X %s' % (i, name))
    reasoned = [f for f in fs if re.match(r'R\d+ \|?= ', f['fixed'])]
    plain = [f for f in fs if f not in reasoned]
    first = plain[0] if plain else fs[0]
    if reasoned and not plain:
        print('  summary     %s, by the reason code (OSLib: %s).' % (name, ', '.join(f['fn'] for f in reasoned[:3]) + (' ...' if len(reasoned) > 3 else '')))
    else:
        print('  summary     %s.' % first['desc'].rstrip('.'))
    print('  safety      SAFE')
    print('  interrupts  caller')
    if plain and not reasoned:
        f = plain[0]
        if f['component']:
            # Its arguments are the words of a block in R1, which a veneer
            # of registers cannot take: none is made.
            print('  note        R1 points to a block of words; OSLib\'s %s() takes them' % f['fn'])
            print('  note        as arguments, and has no veneer here.')
            continue
        print('  c %s' % f['fn'])
        for p in f['params']:
            l = regline(f, p)
            if l: print('  ' + l)
        for g in plain[1:]:
            print('  note        OSLib also has %s(): %s.' % (g['fn'], g['desc'].rstrip('.')))
        continue
    reg = re.match(r'(R\d+)', reasoned[0]['fixed']).group(1)
    mask = ' mask &FF' if '|=' in reasoned[0]['fixed'] else ''
    print('  reasons %s%s' % (reg, mask))
    seen = set()
    for f in reasoned:
        mm = re.match(r'(R\d+) \|?= 0x([0-9A-Fa-f]+)', f['fixed'])
        if mm.group(1) != reg:
            continue
        code = int(mm.group(2), 16) & (0xFF if mask else 0xFFFFFFFF)
        if code in seen:
            continue
        seen.add(code)
        rname = ''.join(w.capitalize() for w in f['fn'].split('_')[1:]) or f['fn']
        print('  reason &%02X %s SAFE caller %s.' % (code, rname, f['desc'].rstrip('.')))
        print('    c %s' % f['fn'])
        for p in f['params']:
            l = regline(f, p)
            if l: print('    ' + l)
