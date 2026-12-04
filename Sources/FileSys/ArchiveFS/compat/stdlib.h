/* stdlib.h: KernelLib's, with what libarchive also uses (c.compat). */
#ifndef ARCHIVEFS_STDLIB_H
#define ARCHIVEFS_STDLIB_H
#include_next <stdlib.h>
typedef struct { long long quot, rem; } lldiv_t;
lldiv_t lldiv(long long a, long long b);
#endif
