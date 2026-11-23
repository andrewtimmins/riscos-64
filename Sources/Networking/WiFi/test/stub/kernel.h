/* Host-test stand-in for KernelLib's kernel.h: the types h.wifi names. */
#ifndef kernel_h
#define kernel_h
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
typedef struct { long r[10]; } _kernel_swi_regs;
#endif
