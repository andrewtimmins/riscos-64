/* the host test's stand-in for KernelLib's kernel.h */
#ifndef kernel_h
#define kernel_h
typedef struct _kernel_oserror { int errnum; char errmess[252]; } _kernel_oserror;
#endif
