/* swis.h for the tests on this computer: the SDK's macros and SWI
 * numbers, with _swix going to test/fakeos.cxx. */
#ifndef HOST_SWIS_H
#define HOST_SWIS_H
#include "kernel.h"
#include "swinums_os.h"
#include "swinums.h"
#define _FLAGS     0x10
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    ((i) != _FLAGS? 1U << (31 - (i)): 1U << 21)
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#ifdef __cplusplus
extern "C" {
#endif
_kernel_oserror *_swix(int swi_no, unsigned int mask, ...);
#ifdef __cplusplus
}
#endif
#endif
