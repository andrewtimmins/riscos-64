/* Host stand-in for h.mmu: every address is there, unless a test models
 * a program's pages (hostpages.h). */
#ifndef mmu_h
#define mmu_h
#include <stdbool.h>
#include <stdint.h>
#include "hostpages.h"
static inline bool mmu_accessible(uintptr_t a, uint64_t n) { return host_pages_present(a, n); }
#endif
