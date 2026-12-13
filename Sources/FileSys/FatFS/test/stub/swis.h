/* FatFS host test (test/GNUmakefile): the SWIs c.dir and c.fat call,
 * answered on the host from a disc image (test/dirscale.c). */
#ifndef swis_h
#define swis_h
#include "kernel.h"
#define OS_VFS   0x80
#define OS_Clock 0x7B
#define OS_Thread 0x82  /* only fat_lock's yield, never reached single-threaded */
#define _FLAGS     0x10
#define _IN(i)     (1U << (i))
#define _INR(i,j)  (~0U << (i) ^ ~0U << ((j) + 1))
#define _OUT(i)    ((i) != _FLAGS? 1U << (31 - (i)): 1U << 21)
#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))
#define _C         (1U << 29)
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
