/* Host test stand-in for swis.h (test.uaudiodrvtest): _swix goes to the
 * test's fake_swix, which reads its arguments in order. */
#ifndef stub_swis_h
#define stub_swis_h
#include "kernel.h"
#define _IN(n)      (1u << (n))
#define _INR(a, b)  ((1u << (a)) | (1u << (b)))
#define _OUT(n)     (0x10000u << (n))
#define _OUTR(a, b) ((0x10000u << (a)) | (0x10000u << (b)))
/* As KernelLib swinums_os.h numbers them. */
#define OS_ReadSysInfo 0x58
#define OS_Clock       0x85
#define OS_Debug       0x89
#define OS_Worker      0x8D
#define OS_Hardware    0x7A
/* As KernelLib swinums.h numbers it. */
#define Sound_SelectDefaultController 0x40148
_kernel_oserror *fake_swix(int swi, unsigned mask, ...);
#define _swix fake_swix
#endif
