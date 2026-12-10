#!/usr/bin/env python3
"""mkswi.py: DefMod definitions (OSLib's .swi syntax) for the SWIs RiscOS-64 has
and OSLib 7.00 has not, made from the tree's own SWI definitions
(Tools.swigen's format: Sources/Kernel/SWIs and the modules' SWIs files), so
that the two cannot drift.  Part of RiscOS-64 (Apache-2.0); it reads only the
tree's files, and its output is written in OSLib's syntax.

  mkswi.py TREE OUTDIR

writes OUTDIR/<Title>.swi for each SWI (or reason) that has register
definitions, and prints how many.  The mapping of a register's width to
DefMod's types:

  char .Char   byte .Byte   bool .Bool   int32 .Int   uint32 bits32 handle .Bits
  int64 OS_Long   uint64 bits64 size any OS_ULong   (64-bit, riscos64/Wide64)
  address pointer code error  .Ref .Data      string  -> .String

A register has no name in swigen's format (only what it holds), so the
parameter is r<N> for an input and r<N>_out for an output, unless the
definition's C declaration ({char const * name}) names it; the header
carries the register's description.
"""
import os, re, subprocess, sys

IN_T = {'char': '.Char', 'byte': '.Byte', 'bool': '.Bool', 'int32': '.Int', 'uint32': '.Bits',
        'bits32': '.Bits', 'handle': '.Bits', 'int64': 'OS_Long', 'uint64': 'OS_ULong',
        'bits64': 'OS_ULong', 'size': 'OS_ULong', 'any': 'OS_ULong', 'address': '.Ref .Data',
        'pointer': '.Ref .Data', 'code': '.Ref .Data', 'error': '.Ref .Data', 'string': '.String'}

def q(s):
    return s.replace('"', "'").replace('\\', '/').strip()

def parse(path):
    """-> list of sections: dict(prefix, chunk, swis=[dict(num, name, summary, reasons, regs, ...)])."""
    secs, sec, swi, rsn = [], None, None, None
    for raw in open(path, errors='replace'):
        l = raw.strip()
        if not l or l.startswith('#'):
            continue
        w = l.split(None, 1)
        k, rest = w[0], (w[1] if len(w) > 1 else '')
        if k == 'prefix':
            sec = {'prefix': rest.strip(), 'chunk': 0, 'swis': []}
            secs.append(sec); swi = rsn = None
        elif k == 'chunk' and sec is not None and swi is None:
            sec['chunk'] = int(rest.split()[0].replace('&', '0x'), 0)
        elif k == 'cdecl' and sec is not None:
            m = re.match(r'typedef\s+\w+\s+(\w+_h)\s*;', rest)
            if m:
                sec.setdefault('handles', []).append(m.group(1))
            m = re.match(r'enum\s*\{(.*)\}\s*;', rest)
            if m:
                for it in m.group(1).split(','):
                    mm = re.match(r'\s*(\w+)\s*=\s*(0x[0-9A-Fa-f]+|\d+)\s*', it)
                    if mm:
                        sec.setdefault('enums', []).append((mm.group(1), mm.group(2)))
        elif k in ('planned', 'withdrawn'):
            swi = rsn = None
        elif k == 'swi':
            n, name = rest.split()[:2]
            swi = {'num': int(n.replace('&', '0x'), 0), 'name': name, 'summary': '', 'reasons': [],
                   'rreg': None, 'regs': [], 'mask': None, 'variant': False}
            sec['swis'].append(swi); rsn = None
        elif swi is None:
            continue
        elif k == 'summary' and rsn is None:
            swi['summary'] = rest
        elif k == 'reasons':
            swi['rreg'] = rest.split()[0]
        elif k == 'reason':
            m = re.match(r'(&?[0-9A-Fa-fx]+)\s+(\w+)\s+(?:PRIMARY|UNSAFE|PER-RESOURCE|SAFE)\s+(?:off|caller|on)\s*(.*)', rest)
            if not m:
                m = re.match(r'(&?[0-9A-Fa-fx]+)\s+(\w+)\s*(.*)', rest)
            rsn = {'num': int(m.group(1).replace('&', '0x'), 0), 'name': m.group(2), 'summary': m.group(3), 'regs': []}
            swi['reasons'].append(rsn)
        elif k == 'variant':
            swi['variant'] = True; rsn = None
        elif k in ('in', 'out'):
            m = re.match(r'(R\d)\s+(\w+)\s*(\{[^}]*\})?\s*(.*)', rest)
            if m:
                reg = {'dir': k, 'reg': int(m.group(1)[1:]), 'type': m.group(2), 'decl': m.group(3), 'text': m.group(4)}
                (rsn if rsn is not None else swi)['regs'].append(reg)
    return secs

def handle_type(r, handles):
    if r['decl']:
        m = re.match(r'\{\s*(\w+)\s+\*?\s*\w+\s*\}', r['decl'])
        if m and m.group(1) in handles:
            return handles[m.group(1)]
    return None

def ident(decl, default):
    if decl:
        m = re.search(r'(\w+)\s*(\[\])?\s*\}', decl)
        if m and not m.group(1).isdigit():
            return m.group(1)
    return default

def emit_swi(title, name, number, summary, rreg, rnum, regs, handles=None):
    handles = handles or {}
    ins = [r for r in regs if r['dir'] == 'in']
    outs = [r for r in regs if r['dir'] == 'out']
    ent, seen = [], set()
    if rreg is not None:
        ent.append('R%d # %d "%s"' % (int(rreg[1:]), rnum, q(summary)))
    first = rreg is None
    for r in ins:
        if r['type'] not in IN_T:
            raise SystemExit('mkswi: %s: unknown width %s' % (name, r['type']))
        t = handle_type(r, handles) or IN_T[r['type']]
        nm = ident(r['decl'], 'r%d' % r['reg'])
        seen.add(nm)
        if t == '.String':
            body = 'R%d -> .String: %s' % (r['reg'], nm)
        elif t == '.Ref .Data' and r['decl'] and 'const' in r['decl']:
            body = 'R%d -> .Data: %s' % (r['reg'], nm)
        else:
            body = 'R%d = %s: %s' % (r['reg'], t, nm)
        desc = q(r['text'])
        ent.append('%s "%s"' % (body, desc))
    ex = []
    for i, r in enumerate(outs):
        if r['type'] not in IN_T:
            raise SystemExit('mkswi: %s: unknown width %s' % (name, r['type']))
        t = handle_type(r, handles) or IN_T[r['type']]
        if t == '.String':
            t = '.Ref .Data'
        nm = ident(r['decl'], 'r%d_out' % r['reg'])
        if nm in seen:
            nm += '_out'
        bang = '!' if len(outs) == 1 else ''
        ex.append('R%d%s = %s: %s "%s"' % (r['reg'], bang, t, nm, q(r['text'])))
    s = 'SWI %s =\n   (  NUMBER 0x%X%s' % (name, number, '' if rreg is not None else ' "%s"' % q(summary))
    if ent:
        s += ',\n      ENTRY\n      (  ' + ',\n         '.join(ent) + '\n      )'
    if ex:
        s += ',\n      EXIT\n      (  ' + ',\n         '.join(ex) + '\n      )'
    return s + '\n   )'

def oslib_titles(tree):
    import glob
    t = set()
    for f in glob.glob(os.path.join(tree, 'Sources/Lib/OSLib-upstream/upstream/Source/*/oslib/*.swi')):
        t.add(os.path.basename(f)[:-4].lower())
    # CLib's own headers (osthread.h ...) are found by the same name: avoid theirs
    for f in os.listdir(os.path.join(tree, 'Sources/Lib/CLib/riscos64/h')):
        t.add(f.lower())
    return t

def hmap(sec):
    """swigen's handle typedefs (soundstream_h) -> DefMod's type (SoundStream_H)."""
    out = {}
    for h in sec.get('handles', []):
        pre = sec['prefix']
        if h.lower().startswith(pre.lower() + '_'):
            out[h] = pre + '_' + h[len(pre) + 1:].upper()
    return out

def cenums(sec):
    """swigen's cdecl enum constants (acornssl_SO_HOSTNAME) -> DefMod's (AcornSSL_SO_HOSTNAME)."""
    pre = sec['prefix']
    return [(pre + n[len(pre):] if n.lower().startswith(pre.lower() + '_') else n, v) for n, v in sec['enums']]

def generate(tree, outdir, skip_numbers):
    """skip_numbers: SWI numbers OSLib already defines (with module X bit cleared)."""
    files = subprocess.run(['git', '-C', tree, 'ls-files', 'Sources'], capture_output=True, text=True).stdout.split()
    files = [f for f in files if (f.endswith('/SWIs') or f.endswith('SWIs')) and '/test/' not in f
             and '/doc/' not in f and '/Ports/' not in f and 'upstream' not in f
             and os.path.basename(f) == 'SWIs']
    made, count = {}, 0
    taken = oslib_titles(tree)
    extra = {}
    for f in sorted(files):
        for sec in parse(os.path.join(tree, f)):
            prefix = sec['prefix']
            for swi in sec['swis']:
                num = sec['chunk'] + swi['num']
                if num in skip_numbers or swi['variant']:
                    continue
                tbase = 'OS' + swi['name'] if prefix == 'OS' else prefix
                title = tbase + ('Ext' if tbase.lower() in taken else '')
                items = []
                if swi['reasons']:
                    for r in swi['reasons']:
                        items.append(('%s_%s' % (title if prefix == 'OS' else prefix + swi['name'], r['name']), r['summary'],
                                      swi['rreg'] or 'R0', r['num'], swi['regs'] + r['regs']))
                else:
                    items.append(('%s_%s' % (prefix, swi['name']), swi['summary'], None, 0, swi['regs']))
                for name, summ, rreg, rnum, regs in items:
                    if not regs and rreg is None and prefix != 'OS':
                        continue                  # nothing typed to define: a module's file may just not say
                    text = emit_swi(title, name, num, summ, rreg, rnum, regs, hmap(sec))
                    made.setdefault(title, []).append(text)
                    extra.setdefault(title, sec)
                    count += 1
    os.makedirs(outdir, exist_ok=True)
    for title, texts in made.items():
        body = 'TITLE %s;\nAUTHOR "RiscOS-64: made by riscos64/tools/mkswi.py from the tree\'s SWI definitions";\n\n' % title
        if title != 'OS':
            body += 'NEEDS OS;\n\n'
        sec = extra[title]
        pre = []
        if sec.get('enums'):
            pre.append('CONST\n   ' + ',\n   '.join('%s = .Bits: %s' % (n, v) for n, v in cenums(sec)) )
        if sec.get('handles'):
            pre.append('TYPE ' + ',\n     '.join('%s = .Bits' % t for t in sorted(set(hmap(sec).values()))))
        body += ''.join(p + ';\n\n' for p in pre)
        body += ';\n\n'.join(texts) + '\n'
        path = os.path.join(outdir, title + '.swi')
        if not os.path.exists(path) or open(path).read() != body:      # keep timestamps: make rebuilds only what changed
            open(path, 'w').write(body)
    for f in os.listdir(outdir):
        if f.endswith('.swi') and f[:-4] not in made:
            os.remove(os.path.join(outdir, f))
    return count, sorted(made)

if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(__file__))
    import inventory
    tree = os.path.abspath(sys.argv[1])
    have = inventory.oslib_numbers(tree)
    n, titles = generate(tree, sys.argv[2], set(have))
    print('mkswi: %d definitions in %d files' % (n, len(titles)))
