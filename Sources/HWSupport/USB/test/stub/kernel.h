/* Host test stand-in for the C library's kernel.h (test.uaudiodrvtest). */
#ifndef stub_kernel_h
#define stub_kernel_h
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
typedef struct { int r[10]; } _kernel_swi_regs;
#endif
