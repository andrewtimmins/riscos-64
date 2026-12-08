/* A stand-in for the SDK's appspace.h (see kernel.h beside it). */
#ifndef stub_appspace_h
#define stub_appspace_h
#include <stddef.h>
void *appspace_malloc(size_t size);
void *appspace_calloc(size_t count, size_t size);
void  appspace_free(void *block);
#endif
