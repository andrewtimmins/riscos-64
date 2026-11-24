/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* CLib's obstacks (riscos64/syscalls/ldso/riscos64/glibc_obstack.c) on the
 * host, driven as glibc's obstack.h macros drive them: the struct's
 * fields used directly, the library called to begin, to grow into a new
 * chunk, to free and to measure. */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The host's own obstack names are kept out of the way. */
#define _obstack_begin t__obstack_begin
#define _obstack_begin_1 t__obstack_begin_1
#define _obstack_newchunk t__obstack_newchunk
#define _obstack_free t__obstack_free
#define obstack_free t_obstack_free
#define _obstack_allocated_p t__obstack_allocated_p
#define _obstack_memory_used t__obstack_memory_used
#define obstack_vprintf t_obstack_vprintf
#define obstack_printf t_obstack_printf
#define __obstack_vprintf_chk t___obstack_vprintf_chk
#define __obstack_printf_chk t___obstack_printf_chk
#define obstack_alloc_failed_handler t_obstack_alloc_failed_handler
#define obstack_exit_failure t_obstack_exit_failure
#include "../../riscos64/syscalls/ldso/riscos64/glibc_obstack.c"

static int failures, chunks, frees;
static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}
static void *xmalloc(size_t n) { chunks++; return malloc(n); }
static void xfree(void *p) { frees++; free(p); }

/* obstack_grow, obstack_finish and obstack_alloc as the macros do them. */
static void grow(struct glibc_obstack *h, const void *p, unsigned n)
{
	if ((size_t)(h->chunk_limit - h->next_free) < n)
		_obstack_newchunk(h, n);
	memcpy(h->next_free, p, n);
	h->next_free += n;
}
static void *finish(struct glibc_obstack *h)
{
	char *v = h->object_base;
	if (h->next_free == v)
		h->maybe_empty_object = 1;
	h->next_free = (char *)(((uintptr_t)h->next_free + h->alignment_mask) & ~(uintptr_t)h->alignment_mask);
	if (h->next_free > h->chunk_limit)
		h->next_free = h->chunk_limit;
	h->object_base = h->next_free;
	return v;
}
static void *alloc(struct glibc_obstack *h, unsigned n)
{
	if ((size_t)(h->chunk_limit - h->next_free) < n)
		_obstack_newchunk(h, n);
	h->next_free += n;
	return finish(h);
}

static void *extra_alloc(void *arg, size_t n) { (*(int *)arg)++; return malloc(n); }
static void extra_free(void *arg, void *p) { (*(int *)arg)--; free(p); }

int main(void)
{
	struct glibc_obstack h;
	char *first, *s, *big;
	int ok = 1, n;

	check(_obstack_begin(&h, 0, 0, xmalloc, xfree) == 1 && chunks == 1, "_obstack_begin: one chunk");
	check(h.chunk_size == 4064 && h.alignment_mask == 15, "default chunk size and alignment");
	check(((uintptr_t)h.object_base & 15) == 0, "first object aligned");
	first = alloc(&h, 10);
	s = alloc(&h, 3);
	check(((uintptr_t)s & 15) == 0 && s > first, "objects aligned, in order");
	for (int i = 0; i < 1000; i++) {
		char line[16];
		snprintf(line, sizeof line, "%05d,", i);
		grow(&h, line, 6);
	}
	grow(&h, "", 1);
	big = finish(&h);
	for (int i = 0; i < 1000 && ok; i++) {
		char line[16];
		snprintf(line, sizeof line, "%05d,", i);
		ok = !memcmp(big + 6 * i, line, 6);
	}
	check(ok && strlen(big) == 6000, "a 6000-byte object grown across chunks, intact");
	check(chunks >= 2, "_obstack_newchunk made a chunk");
	check(_obstack_allocated_p(&h, big) && _obstack_allocated_p(&h, first), "_obstack_allocated_p: ours");
	check(!_obstack_allocated_p(&h, &h), "_obstack_allocated_p: not ours");
	check(_obstack_memory_used(&h) >= 6000 + 13, "_obstack_memory_used counts the chunks");
	n = t_obstack_printf(&h, "%s-%d", "abc", 42);
	grow(&h, "", 1);
	s = finish(&h);
	check(n == 6 && !strcmp(s, "abc-42"), "obstack_printf grows the object");
	obstack_free(&h, big);
	check(h.object_base == big && h.next_free == big, "obstack_free back to an object");
	check(_obstack_allocated_p(&h, first), "earlier objects kept");
	obstack_free(&h, 0);
	check(frees == chunks, "obstack_free(0) frees every chunk");

	n = 0;
	check(_obstack_begin_1(&h, 256, 8, extra_alloc, extra_free, &n) == 1 && n == 1 && h.alignment_mask == 7,
	      "_obstack_begin_1: extra argument, own size and alignment");
	for (int i = 0; i < 100; i++)
		alloc(&h, 100);
	check(n > 1, "chunks through the extra-argument functions");
	_obstack_free(&h, 0);
	check(n == 0, "all freed through them");
	check(t_obstack_exit_failure == EXIT_FAILURE, "obstack_exit_failure is EXIT_FAILURE");
	printf("obstacktest: %d failures\n", failures);
	return failures != 0;
}
