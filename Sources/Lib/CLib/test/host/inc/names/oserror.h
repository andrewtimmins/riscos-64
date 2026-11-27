/* riscos64/h/oserror for namestest.c: the test has its own __errno_from. */
#include "riscos.h"
int __errno_from(const _kernel_oserror *error);
