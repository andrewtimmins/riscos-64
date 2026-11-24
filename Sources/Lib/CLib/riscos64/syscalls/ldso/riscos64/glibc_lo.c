/* glibc's front door: the glibc-only calls Debian 13's LibreOffice and
 * its libraries need beyond the rest of this directory (riscos64/glibc/
 * needed-libreoffice; Doc.Plans.LinuxBinaries 2.2), each written here from
 * what glibc's manual and headers say it does; nothing of glibc's code.
 * In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <errno.h>
#include <link.h>
#include <locale.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* _dl_find_object (glibc 2.35, <dlfcn.h>): the loaded object holding pc,
 * its mapped extent and its PT_GNU_EH_FRAME.  libgcc_s's unwinder (GCC 12
 * and later, built on glibc 2.35 or later, as Debian 13's is) finds every
 * frame's unwind table through it and has no other way: without it no C++
 * exception is caught.  AArch64's struct has no dlfo_eh_dbase or
 * dlfo_eh_count.  0 if found, -1 if not. */
struct dl_find_object {
	unsigned long long dlfo_flags;
	void *dlfo_map_start, *dlfo_map_end;
	struct link_map *dlfo_link_map;
	void *dlfo_eh_frame;
	unsigned long long __dlfo_reserved[7];
};
struct find_object { uintptr_t pc; struct dl_find_object *r; int found; };
static int find_object_one(struct dl_phdr_info *info, size_t size, void *data)
{
	struct find_object *f = data;
	uintptr_t lo = UINTPTR_MAX, hi = 0;
	void *eh = 0;
	int in = 0;
	(void)size;
	for (int i = 0; i < info->dlpi_phnum; i++) {
		const ElfW(Phdr) *p = &info->dlpi_phdr[i];
		uintptr_t s = info->dlpi_addr + p->p_vaddr;
		if (p->p_type == PT_LOAD) {
			if (s < lo) lo = s;
			if (s + p->p_memsz > hi) hi = s + p->p_memsz;
			if (f->pc >= s && f->pc < s + p->p_memsz) in = 1;
		} else if (p->p_type == PT_GNU_EH_FRAME) {
			eh = (void *)s;
		}
	}
	if (!in) return 0;
	memset(f->r, 0, sizeof *f->r);
	f->r->dlfo_map_start = (void *)lo;
	f->r->dlfo_map_end = (void *)hi;
	f->r->dlfo_eh_frame = eh;
	f->found = 1;
	return 1;
}
int _dl_find_object(void *pc, struct dl_find_object *r)
{
	struct find_object f = { (uintptr_t)pc, r, 0 };
	dl_iterate_phdr(find_object_one, &f);
	return f.found ? 0 : -1;
}

/* Not here: __strftime_l, which Debian's libstdc++ (the gnu locale model)
 * calls; musl keeps an internal symbol of that name (glibc_alias.s), so it
 * cannot be exported from libc.so.  !LibreOffice's liblocompat.so gives it. */

/* argz (<argz.h>): a vector of strings, each with its terminating zero,
 * end to end in one block of len bytes; malloc'd, so realloc and free work
 * on it.  libltdl uses these. */
int argz_create_sep(const char *s, int sep, char **argz, size_t *len)
{
	size_t n = strlen(s);
	char *a, *w;
	*argz = 0; *len = 0;
	if (!n) return 0;
	if (!(a = malloc(n + 1))) return ENOMEM;
	w = a;
	for (const char *p = s; ; p++) {
		if (*p == sep || !*p) {
			if (w > a && w[-1]) *w++ = 0;
			if (!*p) break;
		} else {
			*w++ = *p;
		}
	}
	if (w == a) { free(a); return 0; }
	*argz = a; *len = (size_t)(w - a);
	return 0;
}
int argz_append(char **argz, size_t *len, const char *buf, size_t blen)
{
	char *a = realloc(*argz, *len + blen);
	if (!a && *len + blen) return ENOMEM;
	memcpy(a + *len, buf, blen);
	*argz = a; *len += blen;
	return 0;
}
int argz_add(char **argz, size_t *len, const char *str)
{
	return argz_append(argz, len, str, strlen(str) + 1);
}
int argz_insert(char **argz, size_t *len, char *before, const char *entry)
{
	size_t el = strlen(entry) + 1, off;
	char *a;
	if (!before) return argz_add(argz, len, entry);
	if (before < *argz || before >= *argz + *len) return EINVAL;
	while (before > *argz && before[-1]) before--;
	off = (size_t)(before - *argz);
	if (!(a = realloc(*argz, *len + el))) return ENOMEM;
	memmove(a + off + el, a + off, *len - off);
	memcpy(a + off, entry, el);
	*argz = a; *len += el;
	return 0;
}
char *argz_next(const char *argz, size_t len, const char *entry)
{
	if (!entry) return len ? (char *)argz : 0;
	entry += strlen(entry) + 1;
	return entry < argz + len ? (char *)entry : 0;
}
size_t argz_count(const char *argz, size_t len)
{
	size_t n = 0;
	for (size_t i = 0; i < len; i++) if (!argz[i]) n++;
	return n;
}
void argz_stringify(char *argz, size_t len, int sep)
{
	for (size_t i = 0; i + 1 < len; i++) if (!argz[i]) argz[i] = (char)sep;
}

/* Narrowing division (C23, glibc 2.28): the quotient rounded once to the
 * narrower type.  x / y in double then rounded to float can round twice;
 * the difference is in the last bit of rare cases. */
float fdiv(double x, double y) { return (float)(x / y); }
float fdivl(long double x, long double y) { return (float)(x / y); }

/* Floating-point traps (<fenv.h>, GNU): AArch64 cores generally cannot
 * trap, and glibc answers -1 (could not enable) there too. */
int feenableexcept(int e) { (void)e; return -1; }
int fedisableexcept(int e) { (void)e; return 0; }
int fegetexcept(void) { return 0; }

/* The long double Bessel functions of integer order, at double precision
 * (musl has jn and yn). */
double jn(int, double);
double yn(int, double);
long double jnl(int n, long double x) { return jn(n, (double)x); }
long double ynl(int n, long double x) { return yn(n, (double)x); }

/* CPU affinity in a thread's attributes: accepted and not honoured; the
 * kernel places threads itself.  The get form says every CPU. */
int pthread_attr_setaffinity_np(pthread_attr_t *a, size_t n, const cpu_set_t *set)
{
	(void)a; (void)n; (void)set;
	return 0;
}
int pthread_attr_getaffinity_np(const pthread_attr_t *a, size_t n, cpu_set_t *set)
{
	(void)a;
	memset(set, 0xff, n);
	return 0;
}
