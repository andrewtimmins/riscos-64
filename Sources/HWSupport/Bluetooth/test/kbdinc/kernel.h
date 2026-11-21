/* The host test's stand-in for kernel.h (kbdtest.c). */
#ifndef kernel_h
#define kernel_h
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
#endif
