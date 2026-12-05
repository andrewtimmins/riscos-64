/* Host shim for test/c/pdhost: CMHG's header, its entries. */
#include "kernel.h"
_kernel_oserror *pds_init(const char *tail, int podule_base, void *pw);
_kernel_oserror *pds_final(int fatal, int podule, void *pw);
void pds_service(int service_number, _kernel_swi_regs *r, void *pw);
_kernel_oserror *pds_swi(int swi_offset, _kernel_swi_regs *r, void *pw);
