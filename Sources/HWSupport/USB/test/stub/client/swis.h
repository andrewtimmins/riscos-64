/* clienttest: SWIs do nothing; OS_Module claims come from malloc. */
#ifndef clienttest_swis_h
#define clienttest_swis_h
#include "kernel.h"
#define OS_ServiceCall 0x30
#define OS_Module      0x1E
#define _IN(n)    (1u << (n))
#define _INR(a, b) (((~0u) << (a)) & ~((~0u) << ((b) + 1)))
#define _OUT(n)   (1u << (31 - (n)))
#define _OUTR(a, b) 0u
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
