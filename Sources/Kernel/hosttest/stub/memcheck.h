/* Host stand-in for h.memcheck. */
#ifndef memcheck_h
#define memcheck_h
#include "swi.h"
static inline bool memcheck(swi_t *s, uint64_t a, uint64_t n, bool w) { (void)s; (void)a; (void)n; (void)w; return true; }
#endif
