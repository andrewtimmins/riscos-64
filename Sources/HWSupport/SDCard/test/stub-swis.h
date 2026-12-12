/* KernelLib's swis.h, modlog.h and platform.h, as much as c.sdhci uses,
 * for the host test (sdhcitest.c implements them). */
#ifndef swis_h
#define swis_h
#include <stdint.h>
#include "kernel.h"
#define _IN(n)         (1u << (n))
#define _INR(a, b)     ((~0u << (a)) & ~(~0u << ((b) + 1)))
#define _OUT(n)        (1u << (31 - (n)))
#define OS_Hardware    0x7A
#define OS_Futex       0x7B
#define OS_DynamicArea 0x66
#define OS_Memory      0x68
_kernel_oserror *_swix(int swi, unsigned mask, ...);
void     modlog_say(const char *line);
uint64_t platform_timer_frequency(void);
#endif
