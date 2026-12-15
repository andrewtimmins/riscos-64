#ifndef memcheck_h
#define memcheck_h
#include <stdbool.h>
#include <stdint.h>
#include "swi.h"
static inline bool memcheck(const swi_t *s, uint64_t a, uint64_t n, bool w)
{
  (void)s; (void)w;
  return a != 0 && n != 0;
}
#endif
