/* Host shim for test/c/pdhost: KernelLib's kernel.h types (h.kernel). */
#ifndef pdshim_kernel_h
#define pdshim_kernel_h
typedef struct {
  long r[10];
} _kernel_swi_regs;
typedef struct _kernel_oserror {
  int  errnum;
  char errmess[252];
} _kernel_oserror;
#endif
