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
# A first draft of the definitions for an OSLib-style header
# (Doc.SDK 16, "OSLib"): for each function in one of OSLib's C headers it
# says which SWI and reason it calls, which register each argument is in,
# its C type and name, and which output the plain (non-x) function returns.
# swigen -o makes the header from the result.
#
# Only facts are taken from OSLib: the register of each argument, the
# reason codes, the names and types of the interface, and the names and
# values of its constants, so that source written for OSLib builds.  None of
# OSLib's text is copied (its licence is GPL, Sources.Lib.OSLib.ReadMe and
# Doc.Licences.OldLibraries): every summary here is made from the
# function's own name, and the header is made by swigen.
#
#   oslib2veneer.py <name> <OSLib header>[,more] [--skip-types t1,t2] > defs
#
# What it cannot express (a function whose arguments are the words of a
# block, an argument that is in a register on entry and again on exit, a
# reason combined with more than one fixed register) it lists as a comment
# at the end, "# not made:".  The draft is then corrected by hand.

import re, sys

name = sys.argv[1]
files = sys.argv[2].split(',')
text = ''.join(open(f, encoding='latin-1').read() for f in files)

# Every OSLib header, for the types a function names that another header
# defines (a repeated identical typedef is valid C11, so each header made
# stands on its own).
import glob, os
alltext = text
for f in glob.glob(os.environ.get('OSLIB_DIR', '.') + '/*/oslib/h/*'):
    if os.path.isfile(f) and not os.path.basename(f).startswith('.'):
        alltext += open(f, encoding='latin-1').read()

# The SWI numbers by name, from the #defines.
swis = {}
for n, v in re.findall(r'#define\s+((?!X)\w+_\w+)\s+0x([0-9A-Fa-f]+)\b', text):
    if n.startswith('Service_') or n.startswith('Event_') or n.startswith('UpCall_'):
        continue
    if int(v, 16) & 0x20000:
        continue
    swis.setdefault(int(v, 16), n)

def width(ctype, out):
    t = ' '.join(ctype.replace('const', '').replace('*', ' *').split()).replace('* *', '**')
    if out:
        t = t[:-1].strip() if t.endswith('*') else t
    if t in ('char *', 'char*'):
        return 'string'
    if t.endswith('*') or t in ('os_error', 'byte const', 'void'):
        return 'pointer'
    if t in ('osbool', 'bool'):
        return 'bool'
    if t in ('byte', 'char'):
        return 'byte'
    if t in ('int', 'os_t', 'os_coord', 'unsigned', 'short') or t.startswith('wimp_priority'):
        return 'int32'
    if re.search(r'(_w|_i|_t|_f|_fw|_menu_handle|_handle|_h|_key_no|_event_no|_message_list|_ref|_no)$', t) \
            and not t.endswith('_list'):
        return 'handle'
    if re.search(r'(flags|bits|mask|_colour|_gcol|_action|_style|_plot_code|_join|_cap|_attr)$', t) \
            or t == 'bits':
        return 'bits32'
    if t in ('os_mode', 'osspriteop_id', 'osspriteop_area'):
        return 'any'
    return 'int32'

funcs, skipped = [], []
pat = re.compile(r'/\* -{20,}\n \* Function:\s+(\w+)\(\)\n(.*?)\*/\s*\n(extern os_error \*x\w+ \((.*?)\);)', re.S)
for block in pat.finditer(text):
    fn, body, args = block.group(1), block.group(2), block.group(4)
    calls = re.search(r'Calls SWI 0x([0-9A-Fa-f]+)(?: with (.*?))?\.\s*\n', body)
    if not calls:
        continue
    swi = int(calls.group(1), 16)
    fixed = calls.group(2) or ''
    regs = {}
    inout = False
    for nm, reg, way in re.findall(r'(\w+) - value of (R\d+) on (entry|exit)', body):
        if nm in regs:
            inout = True
        regs[nm] = (reg, way)
    for nm in re.findall(r'(\w+) - Partially filled in on entry', body):
        regs[nm] = ('R1', 'entry')
    ret = re.search(r'Returns:\s+(R\d+)', body)
    params = []
    for a in [x.strip() for x in args.split(',') if x.strip() and x.strip() != 'void']:
        mm = re.match(r'(.*?)(\w+)$', a)
        params.append((mm.group(1).strip(), mm.group(2)))
    if re.match(r'(service_|upcall|event_)|[a-z0-9]+vw?$', fn):
        continue
    f = dict(fn=fn, swi=swi, fixed=fixed, regs=regs, params=params,
             ret=ret.group(1) if ret else None, component='component' in body)
    why = None
    if inout:
        why = 'a register is both an input and an output'
    elif f['component']:
        why = 'its arguments are the words of a block'
    elif any(p[1] not in regs for p in params):
        why = 'an argument has no register'
    elif swi not in swis:
        why = 'SWI &%X has no name here' % swi
    elif fixed and re.sub(r'R\d+ (?:=|\|=) 0x[0-9A-Fa-f]+|,|and|\s', '', fixed):
        why = 'its fixed registers are "%s"' % fixed
    if why:
        skipped.append((fn, why))
    else:
        funcs.append(f)

# Typedefs and constants the header's names need: facts only.
scalar = {'int': 'int32_t', 'bits': 'uint32_t', 'byte': 'uint8_t', 'unsigned': 'uint32_t',
          'char': 'char', 'short': 'int16_t', 'osbool': 'osbool'}
base = {'int', 'char', 'void', 'bits', 'byte', 'osbool', 'os_error', 'os_t', 'os_colour',
        'os_mode', 'os_coord', 'os_box', 'os_ptr32', 'unsigned', 'short', 'size_t'}
shared = set(sys.argv[4].split(',')) if len(sys.argv) > 4 and sys.argv[3] == '--skip-types' else set()
used = []
for f in funcs:
    for ctype, _ in f['params']:
        t = re.match(r'(?:const\s+)?(\w+)', ctype.strip()).group(1)
        if t in base or t in shared or re.match(r'(os_|osspriteop_|wimp_|font_|draw_|colourtrans_)', t) and t in shared:
            continue
        if t not in used:
            used.append(t)

print('# %s: drafted by Tools.swigen.oslib.oslib2veneer from OSLib\'s %s, then read' % (name, ' and '.join(x.split('/')[-1] for x in files)))
print('# against the module.  The names, registers and constants are OSLib\'s (the')
print('# interface), the text is ours.  Registers hold 64 bits; the blocks keep')
print('# their 32-bit words, an address in one being os_ptr32 (Doc.Plans.SDK, 4).')
print('# These veneers describe SWIs that are defined elsewhere (their numbers and')
print('# safety are in the SWI definitions of the component): use swigen -o only.')

typedefs = []
for t in used:
    td = re.search(r'typedef\s+(\w+)\s+' + t + r'\s*;', alltext)
    ptr = re.search(r'typedef\s+struct\s+(\w+)\s*\*\s*' + t + r'\s*;', alltext)
    if width(t, False) == 'handle':
        typedefs.append('cdecl typedef uint32_t %s;' % t)
    elif td and td.group(1) in scalar:
        typedefs.append('cdecl typedef %s %s;' % (scalar[td.group(1)], t))
    elif ptr:
        typedefs.append('cdecl typedef struct %s *%s;' % (ptr.group(1), t))
    elif re.search(r'typedef\s+(?:struct|union)\s+\w*\s*\{', text) and False:
        pass
    else:
        typedefs.append('cdecl typedef struct %s %s;   /* defined by hand */' % (t, t))

# Constants: #define name value (not SWI numbers, services, events).
consts = []
for m in re.finditer(r'^#define\s+(\w+)\s+(\(\(\w+\)\s*)?(\(?-?0x[0-9A-Fa-f]+u?\)?|-?\d+u?)\s*\)?\s*$', text, re.M):
    n, cast, v = m.group(1), m.group(2), m.group(3)
    if re.match(r'(X?[A-Z][A-Za-z0-9]*_[A-Z][A-Za-z0-9]*$)', n) and (n.startswith('X') or n in swis.values()):
        continue
    if n in swis.values() or n.startswith('UpCall') or n.startswith('Service_') or n.startswith('Event_') or n.startswith('UpCall_'):
        continue
    if re.search(r'\bV$|V[W]?$', n) and not '_' in n:
        continue
    consts.append('define %s %s%s%s' % (n, ('((%s) ' % cast.strip('( )')) if cast else '', v.strip('()'),
                                         ')' if cast else ''))

# Group by SWI.
by_swi = {}
for f in funcs:
    by_swi.setdefault(f['swi'], []).append(f)

by_prefix = {}
for swi, fs in by_swi.items():
    pre, nm = swis[swi].split('_', 1)
    by_prefix.setdefault(pre, []).append((swi, nm, fs))

def regline(f, p, key):
    ctype, nm = p
    reg, way = f['regs'][nm]
    out = way == 'exit'
    return '%s %s %-8s {%s %s} %s' % ('out' if out else 'in ', reg, width(ctype, out), ctype, nm, nm.replace('_', ' '))

def words(fn):
    return ' '.join(fn.split('_')[1:]) or fn

def rname(fn):
    n = ''.join(w.capitalize() for w in fn.split('_')[1:]) or fn.capitalize()
    return n if not n[0].isdigit() else 'V' + n

first_section = True
only = os.environ.get('ONLY')
for pre in sorted(by_prefix):
    if only and pre not in only.split(','):
        continue
    # The chunk is the SWI number's, rounded down.
    entries = sorted(by_prefix[pre])
    chunk = entries[0][0] & ~0x3F
    print('prefix %s' % pre)
    print('chunk  &%X' % chunk)
    if first_section:
        for t in typedefs:
            print(t)
        for c in consts:
            print(c)
        first_section = False
    for swi, nm, fs in entries:
        print('swi &%02X %s' % (swi - chunk, nm))
        print('  summary     %s.' % nm)
        print('  safety      SAFE')
        print('  interrupts  caller')
        for f in fs:
            fixed = re.findall(r'(R\d+) (?:=|\|=) 0x([0-9A-Fa-f]+)', f['fixed'])
            if fixed:
                print('  variant %s %s %s.' % (rname(f['fn']),
                                              ' '.join('%s=%d' % (r, int(v, 16)) for r, v in fixed), words(f['fn']).capitalize()))
            else:
                print('  variant %s %s.' % (rname(f['fn']), words(f['fn']).capitalize()))
            print('    c %s' % f['fn'])
            retreg = f['ret']
            if retreg:
                print('    returns %s' % retreg)
            else:
                print('    returns -')
            for p in f['params']:
                print('    ' + regline(f, p, ''))
print('# not made:')
for fn, why in skipped:
    print('#   %s: %s' % (fn, why))
