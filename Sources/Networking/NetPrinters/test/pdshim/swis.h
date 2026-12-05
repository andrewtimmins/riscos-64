/* Host shim for test/c/pdhost: KernelLib's _swix (h.swis), the SWIs
 * answered by test/c/pdhost's host_swi. */
#ifndef pdshim_swis_h
#define pdshim_swis_h
#include "kernel.h"
#include "../../../../Lib/KernelLib/work/inc/swinums_os.h"
#include "../../../../Lib/KernelLib/work/inc/swinums.h"
#define _FLAGS     0x10
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    ((i) != _FLAGS? 1U << (31 - (i)): 1U << 21)
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define _RETURN(i) ((i) != _FLAGS? (unsigned) (i) << 16: 0xFU << 16)
_kernel_oserror *_swix(int swi_no, unsigned mask, ...);
#endif
