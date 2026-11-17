/* The host's stand-ins for what Sources.FileSys.ADFS includes, so its own
 * C runs on this machine against an image file (Tools.adfs testgdriver). */
#ifndef __kernel_h
#define __kernel_h
#include <stdint.h>
typedef struct { long r[10]; } _kernel_swi_regs;
typedef struct _kernel_oserror { int errnum; char errmess[252]; } _kernel_oserror;
#endif
