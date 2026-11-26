/* RiscOS-64: mimalloc as musl's malloc (CLib mimalloc/ReadMe), in place of
 * mallocng.  musl's generic layer (src/malloc: malloc, free, realloc,
 * calloc, memalign, posix_memalign) calls the names defined here, as it
 * calls mallocng's. */

#define _GNU_SOURCE
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "mislot.h"

#define MI_TLS_PTHREAD_SLOT_OFS RISCOS_MI_SLOT_OFS
#define MI_NO_THREAD_LOCAL 1
#define MI_STAT 0
#define MI_DEBUG 0
#ifndef NDEBUG
#define NDEBUG 1
#endif

/* musl's "hidden" (src/include/features.h) is a word mimalloc uses for
 * its own purposes: musl's own wrappers of the headers it includes are
 * read first, with the word, then it is out of the way while mimalloc's
 * sources are compiled. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#undef hidden
#undef weak
#include "mi/src/static.c"
#undef hidden
#define hidden __attribute__((__visibility__("hidden")))

hidden void *__libc_malloc_impl(size_t n)
{
	return mi_malloc(n);
}

hidden void *__libc_realloc(void *p, size_t n)
{
	return mi_realloc(p, n);
}

hidden void __libc_free(void *p)
{
	mi_free(p);
}

__attribute__((__visibility__("default"))) void *aligned_alloc(size_t align, size_t n)
{
	return mi_aligned_alloc(align, n);
}

__attribute__((__visibility__("default"))) size_t malloc_usable_size(void *p)
{
	return p ? mi_usable_size(p) : 0;
}

/* The loader's spare pages: mimalloc takes its own from mmap. */
hidden void __malloc_donate(char *start, char *end)
{
	(void)start; (void)end;
}

/* Around fork (src/process/fork.c): nothing to hold; mimalloc's shared
 * state is changed with atomics, and its few locks are not held across
 * anything that can fork. */
hidden void __malloc_atfork(int who)
{
	(void)who;
}
