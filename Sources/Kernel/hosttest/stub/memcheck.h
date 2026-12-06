/* Host stand-in for h.memcheck: brings the pages in when a test models a
 * program's pages (hostpages.h). */
#ifndef memcheck_h
#define memcheck_h
#include "hostpages.h"
#include "swi.h"
static inline bool memcheck(swi_t *s, uint64_t a, uint64_t n, bool w)
{
  (void)s;
  (void)w;
  return host_pages_bring_in((uintptr_t)a, n);
}
#endif
