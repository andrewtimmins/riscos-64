/* Host stand-in for KernelLib's kernel.h (test only): c.types's checks
 * need no SWIs. */
#ifndef KERNEL_H
#define KERNEL_H
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
#endif
