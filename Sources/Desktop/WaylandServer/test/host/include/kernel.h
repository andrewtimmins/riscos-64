/* kernel.h for the host test (test/host): what c.server uses of CLib's. */
#ifndef kernel_h
#define kernel_h
#include <stdint.h>
typedef struct { long r[10]; } _kernel_swi_regs;
typedef struct _kernel_oserror { uint32_t errnum; char errmess[252]; } _kernel_oserror;
#endif
