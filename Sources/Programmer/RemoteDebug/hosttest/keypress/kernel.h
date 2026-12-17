/* The host test's stand-in for the SDK's kernel.h (hosttest c.keypresstest). */
#ifndef kernel_h
#define kernel_h
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
#endif
