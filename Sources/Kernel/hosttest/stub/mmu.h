/* Host stand-in for h.mmu: every address is there. */
#ifndef mmu_h
#define mmu_h
#include <stdbool.h>
#include <stdint.h>
static inline bool mmu_accessible(uintptr_t a, uint64_t n) { (void)a; (void)n; return true; }
#endif
