#!/usr/bin/env python3
# Makes riscos64/testlist.h, the table jpeg_suite runs (riscos64/suite.c),
# from the CTestTestfile.cmake upstream's CMakeLists.txt writes when it is
# configured for this machine:
#   cmake -DCMAKE_TOOLCHAIN_FILE=<one naming aarch64-elf-gcc with the SDK>
#         -DWITH_SIMD=0 -DENABLE_SHARED=0 -DCMAKE_BUILD_TYPE=Release upstream
#   riscos64/testlist.py <that build directory>/CTestTestfile.cmake upstream
# Every test is kept, in upstream's order.  A program is named by what it
# is (cjpeg, djpeg, jpegtran, tjunittest, tjbench, example, md5cmp, or
# cmake -E copy_if_different, which the suite does itself); a file of
# upstream's test images is named from testimages/, which the suite is
# given as its second argument.
import re, sys

ctest, upstream = sys.argv[1], sys.argv[2].rstrip('/')
progs = {'cjpeg-static': 'cjpeg', 'djpeg-static': 'djpeg', 'jpegtran-static': 'jpegtran',
         'tjunittest-static': 'tjunittest', 'tjbench-static': 'tjbench',
         'example-static': 'example', 'md5cmp': 'md5cmp', 'cmake': 'copy'}
out = ['/* Made by riscos64/testlist.py from upstream\'s tests (CMakeLists.txt). */']
n = 0
for line in open(ctest):
    m = re.match(r'add_test\(\[=\[(.*?)\]=\] (.*)\)\s*$', line)
    if not m:
        continue
    name, rest = m.group(1), re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2))
    prog = progs[rest[0].split('/')[-1]]
    args = rest[1:]
    if prog == 'copy':
        args = args[2:]                      # -E copy_if_different
    fixed = []
    for a in args:
        i = a.find(upstream + '/testimages/')
        if i >= 0:
            a = '@' + a[i + len(upstream + '/testimages/'):]
        fixed.append(a)
    cells = ', '.join('"%s"' % a.replace('\\', '\\\\') for a in fixed)
    out.append('{ "%s", "%s", { %s%sNULL } },' % (name, prog, cells, ', ' if cells else ''))
    n += 1
out.append('#define SUITE_TESTS %d' % n)
open('riscos64/testlist.h', 'w').write('\n'.join(out) + '\n')
print(n, 'tests')
