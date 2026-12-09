/* appspace.h for the tests on this computer. */
#ifndef HOST_APPSPACE_H
#define HOST_APPSPACE_H
#include <stdlib.h>
static inline void *appspace_malloc(size_t n) { return malloc(n); }
static inline void *appspace_calloc(size_t n, size_t m) { return calloc(n, m); }
static inline void appspace_free(void *p) { free(p); }
#endif
