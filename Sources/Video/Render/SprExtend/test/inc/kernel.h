/* The host test's kernel.h: only the error block (KernelLib h.kernel). */
#ifndef __kernel_h
#define __kernel_h
typedef struct {
  int  errnum;
  char errmess[252];
} _kernel_oserror;
#endif
