/* Host stand-in for swis.h (test only): every SWI fails. */
#ifndef SWIS_H
#define SWIS_H
#include "kernel.h"
static _kernel_oserror swi_none = { 1, "no SWIs on the host" };
static inline _kernel_oserror *_swix(int swi, int mask, ...)
{
  (void)swi;
  (void)mask;
  return &swi_none;
}
#define _IN(n) 0
#define _INR(a, b) 0
#define _OUT(n) 0
#define _OUTR(a, b) 0
#define OS_File 8
#define OS_Find 13
#define OS_GBPB 12
#define OS_SetVarVal 36
#define OS_ReadVarVal 35
#endif
