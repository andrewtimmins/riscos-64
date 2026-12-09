/* A stand-in for the SDK's kernel.h, for compiling c.designer on the
 * host to prove that it is C; nothing built with it runs. */
#ifndef stub_kernel_h
#define stub_kernel_h
typedef struct {
  int  errnum;
  char errmess[252];
} _kernel_oserror;
#endif
