/* The host test's stand-in for swis.h (kbdtest.c): the same mask shape,
 * inputs in bits 0-9, outputs from bit 31 down, read by its _swix. */
#ifndef swis_h
#define swis_h
#include "kernel.h"
#define _IN(n)      (1u << (n))
#define _INR(a, b)  ((~0u << (a)) & ~(~0u << ((b) + 1)))
#define _OUT(n)     (1u << (31 - (n)))
#define OS_Byte               0x06
#define OS_CallAVector        0x34
#define OS_CallAfter          0x3B
#define OS_RemoveTickerEvent  0x3D
#define OS_ReadMonotonicTime  0x42
#define IntKey_Press          0x83584   /* answered with an error: no module */
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
