/* kernel.h for the host test of c.ext (test/host/ext-test.c): only what
 * c.ext uses, with _swix answered by the test. */
#ifndef kernel_h
#define kernel_h
#include <stdint.h>
typedef struct {
  int  errnum;
  char errmess[252];
} _kernel_oserror;
_kernel_oserror *_swix(int swi, unsigned mask, ...);
#endif
