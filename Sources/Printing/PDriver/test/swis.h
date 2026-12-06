/* the host test's stand-in for KernelLib's swis.h: every SWI fails */
#ifndef swis_h
#define swis_h
#include "kernel.h"
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    (1U << (31 - (i)))
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define OS_File 8
#define OS_Word 7
#include <stdarg.h>
/* OS_Word 10 answers with one glyph for every character (a box with a
 * cross bar, so the PDF's VDU 5 text is seen as drawn); the rest fail. */
static inline _kernel_oserror *_swix(int n, unsigned m, ...)
{
  static _kernel_oserror e = { 1, "not on the host" };
  (void)m;
  if (n == OS_Word) {
    va_list a;
    long    r0;
    unsigned char *blk;
    static const unsigned char glyph[8] = { 0x7E, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x42, 0x00 };
    va_start(a, m);
    r0 = va_arg(a, long);
    blk = (unsigned char *)va_arg(a, long);
    va_end(a);
    if (r0 == 10) {
      for (int i = 0; i < 8; i++)
        blk[1 + i] = glyph[i];
      return 0;
    }
  }
  return &e;
}
#endif
