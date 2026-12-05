/* Host shim for test/c/pdhost: no ResourceFS. */
#ifndef pdshim_resourcefiles_h
#define pdshim_resourcefiles_h
#include "kernel.h"
static inline void resourcefiles_register(const void *r) { (void)r; }
static inline void resourcefiles_deregister(const void *r) { (void)r; }
static inline void resourcefiles_service(int n, _kernel_swi_regs *r, const void *res) { (void)n; (void)r; (void)res; }
#endif
