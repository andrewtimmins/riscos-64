/* the host test's stand-in for KernelLib's swis.h: every SWI fails */
#ifndef swis_h
#define swis_h
#include "kernel.h"
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    (1U << (31 - (i)))
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define OS_File 8
static inline _kernel_oserror *_swix(int n, unsigned m, ...)
{
  static _kernel_oserror e = { 1, "not on the host" };
  (void)n; (void)m;
  return &e;
}
#endif
