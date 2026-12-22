/* clienttest: what c.client takes from kernel.h. */
#ifndef clienttest_kernel_h
#define clienttest_kernel_h
typedef struct { long r[10]; } _kernel_swi_regs;
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
#endif
