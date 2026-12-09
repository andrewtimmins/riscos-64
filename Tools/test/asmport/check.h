/* Shared by the asmport tests: the checking macros.  Each test includes
 * the C that asmport made (<name>.gen.c), so it can read the program's
 * registers, flags, data blocks and the d_label macros directly. */
#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>
static int failures, checks;
#define CHECK(what, got, want) do { \
    unsigned long g_ = (unsigned long)(got), w_ = (unsigned long)(want); \
    checks++; \
    if (g_ != w_) { failures++; printf("FAIL %s:%d %s: got %#lx want %#lx\n", __FILE__, __LINE__, what, g_, w_); } \
  } while (0)
#define DONE() do { printf("%s: %d checks, %d failures\n", __FILE__, checks, failures); return failures != 0; } while (0)
#endif
