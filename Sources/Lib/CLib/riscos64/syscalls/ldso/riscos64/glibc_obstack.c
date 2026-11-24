/* glibc's front door: obstacks (obstack.h), which GMP, darktable,
 * FileZilla and others reach through glibc's macros (Doc.Plans.
 * DebianApps-Compat 3: 7 of the sweep's applications).  The macros in a
 * program's own code work on struct obstack's fields directly and call
 * here only to start, to grow into a new chunk, to free and to measure,
 * so the struct is glibc's published layout to the byte: glibc keeps
 * obstack interface version 1 (int-sized object sizes, a long chunk
 * size).  Written from glibc's manual ("Obstacks") and the header's
 * layout; nothing of glibc's code.  In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct glibc_obstack_chunk {
	char *limit;                        /* one past the chunk's end */
	struct glibc_obstack_chunk *prev;   /* the chunk before, or null */
	char contents[];
};

struct glibc_obstack {
	unsigned long chunk_size;           /* preferred size of a chunk */
	struct glibc_obstack_chunk *chunk;  /* the current chunk */
	char *object_base;                  /* the object being grown */
	char *next_free;                    /* where it grows next */
	char *chunk_limit;                  /* the current chunk's end */
	union { size_t i; void *p; } temp;  /* the macros' scratch */
	unsigned int alignment_mask;        /* objects start on this + 1 */
	union {
		void *(*plain)(size_t);
		void *(*extra)(void *, size_t);
	} chunkfun;
	union {
		void (*plain)(void *);
		void (*extra)(void *, void *);
	} freefun;
	void *extra_arg;
	unsigned use_extra_arg : 1;
	unsigned maybe_empty_object : 1;
	unsigned alloc_failed : 1;          /* kept 0: glibc no longer sets it */
};

_Static_assert(offsetof(struct glibc_obstack, temp) == 40, "obstack layout");
_Static_assert(offsetof(struct glibc_obstack, alignment_mask) == 48, "obstack layout");
_Static_assert(offsetof(struct glibc_obstack, chunkfun) == 56, "obstack layout");
_Static_assert(offsetof(struct glibc_obstack, extra_arg) == 72, "obstack layout");
_Static_assert(sizeof(struct glibc_obstack) == 88, "obstack layout");

/* What the largest scalar needs (long double: 16 on AArch64), and the
 * default chunk: 4 KB less what malloc keeps for itself, as glibc's. */
#define DEFAULT_ALIGN 16
#define DEFAULT_CHUNK (4096 - 32)

int obstack_exit_failure = EXIT_FAILURE;

static void default_alloc_failed(void)
{
	fputs("memory exhausted\n", stderr);
	exit(obstack_exit_failure);
}

void (*obstack_alloc_failed_handler)(void) = default_alloc_failed;

static void *call_chunkfun(struct glibc_obstack *h, size_t size)
{
	return h->use_extra_arg ? h->chunkfun.extra(h->extra_arg, size) : h->chunkfun.plain(size);
}

static void call_freefun(struct glibc_obstack *h, void *p)
{
	if (h->use_extra_arg)
		h->freefun.extra(h->extra_arg, p);
	else
		h->freefun.plain(p);
}

/* p rounded up to the obstack's alignment (absolute: on a 64-bit machine
 * glibc's macros align addresses, not offsets in the chunk). */
static char *align_up(const struct glibc_obstack *h, char *p)
{
	return (char *)(((uintptr_t)p + h->alignment_mask) & ~(uintptr_t)h->alignment_mask);
}

static int begin(struct glibc_obstack *h, unsigned int size, unsigned int alignment)
{
	struct glibc_obstack_chunk *c;
	if (alignment == 0)
		alignment = DEFAULT_ALIGN;
	if (size == 0)
		size = DEFAULT_CHUNK;
	h->chunk_size = size;
	h->alignment_mask = alignment - 1;
	c = call_chunkfun(h, h->chunk_size);
	h->chunk = c;
	if (!c) {
		obstack_alloc_failed_handler();
		return 0;
	}
	h->next_free = h->object_base = align_up(h, c->contents);
	h->chunk_limit = c->limit = (char *)c + h->chunk_size;
	c->prev = 0;
	h->maybe_empty_object = 0;
	h->alloc_failed = 0;
	return 1;
}

int _obstack_begin(struct glibc_obstack *h, unsigned int size, unsigned int alignment,
                   void *(*chunkfun)(size_t), void (*freefun)(void *))
{
	h->chunkfun.plain = chunkfun;
	h->freefun.plain = freefun;
	h->use_extra_arg = 0;
	return begin(h, size, alignment);
}

int _obstack_begin_1(struct glibc_obstack *h, unsigned int size, unsigned int alignment,
                     void *(*chunkfun)(void *, size_t), void (*freefun)(void *, void *), void *arg)
{
	h->chunkfun.extra = chunkfun;
	h->freefun.extra = freefun;
	h->extra_arg = arg;
	h->use_extra_arg = 1;
	return begin(h, size, alignment);
}

/* Room for length more bytes of the object being grown: a new chunk big
 * enough for all of it, the object so far copied there.  The old chunk is
 * freed if that object was all it held. */
void _obstack_newchunk(struct glibc_obstack *h, unsigned int length)
{
	struct glibc_obstack_chunk *old = h->chunk, *c;
	size_t obj = h->next_free - h->object_base;
	size_t want = obj + length + h->alignment_mask;
	size_t size = want + (obj >> 3) + 100;
	char *base;
	if (want < obj || size < want)
		size = (size_t)-1;          /* overflow: let chunkfun fail */
	if (size < h->chunk_size)
		size = h->chunk_size;
	c = (size == (size_t)-1) ? 0 : call_chunkfun(h, size);
	if (!c) {
		obstack_alloc_failed_handler();
		return;
	}
	h->chunk = c;
	c->prev = old;
	h->chunk_limit = c->limit = (char *)c + size;
	base = align_up(h, c->contents);
	memcpy(base, h->object_base, obj);
	if (!h->maybe_empty_object && h->object_base == align_up(h, old->contents)) {
		c->prev = old->prev;
		call_freefun(h, old);
	}
	h->object_base = base;
	h->next_free = base + obj;
	h->maybe_empty_object = 0;
}

/* Whether obj is in one of the obstack's chunks. */
int _obstack_allocated_p(struct glibc_obstack *h, void *obj)
{
	struct glibc_obstack_chunk *c = h->chunk;
	while (c && ((void *)c >= obj || (void *)c->limit < obj))
		c = c->prev;
	return c != 0;
}

/* Free obj and everything allocated after it; obj null frees the lot. */
void _obstack_free(struct glibc_obstack *h, void *obj)
{
	struct glibc_obstack_chunk *c = h->chunk;
	while (c && ((void *)c >= obj || (void *)c->limit < obj)) {
		struct glibc_obstack_chunk *prev = c->prev;
		call_freefun(h, c);
		c = prev;
		/* The chunk now current may hold an empty object at its
		 * start, which the next _obstack_newchunk must not free. */
		h->maybe_empty_object = 1;
	}
	if (c) {
		h->object_base = h->next_free = obj;
		h->chunk_limit = c->limit;
		h->chunk = c;
	} else if (obj) {
		abort();                    /* obj was never in this obstack */
	}
}

void obstack_free(struct glibc_obstack *h, void *obj)
{
	_obstack_free(h, obj);
}

unsigned int _obstack_memory_used(struct glibc_obstack *h)
{
	size_t n = 0;
	for (struct glibc_obstack_chunk *c = h->chunk; c; c = c->prev)
		n += c->limit - (char *)c;
	return n;
}

/* obstack_printf: the formatted text grown onto the current object, as
 * obstack_grow would (not finished, not terminated); its length. */
int obstack_vprintf(struct glibc_obstack *h, const char *fmt, va_list ap)
{
	char *s;
	int n = vasprintf(&s, fmt, ap);
	if (n < 0)
		return n;
	if ((size_t)(h->chunk_limit - h->next_free) < (size_t)n)
		_obstack_newchunk(h, n);
	memcpy(h->next_free, s, n);
	h->next_free += n;
	free(s);
	return n;
}

int obstack_printf(struct glibc_obstack *h, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int n = obstack_vprintf(h, fmt, ap);
	va_end(ap);
	return n;
}

/* _FORTIFY_SOURCE's forms: the flag asks for %n checks, which musl's
 * printf does not need here. */
int __obstack_vprintf_chk(struct glibc_obstack *h, int flag, const char *fmt, va_list ap)
{
	(void)flag;
	return obstack_vprintf(h, fmt, ap);
}

int __obstack_printf_chk(struct glibc_obstack *h, int flag, const char *fmt, ...)
{
	va_list ap;
	(void)flag;
	va_start(ap, fmt);
	int n = obstack_vprintf(h, fmt, ap);
	va_end(ap);
	return n;
}
