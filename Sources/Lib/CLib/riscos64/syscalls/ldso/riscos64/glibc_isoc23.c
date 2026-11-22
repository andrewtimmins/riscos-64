/* glibc's front door: the C23 names (Doc.Plans.LinuxBinaries 2.2).  glibc
 * 2.38 sends strtol, the scanf family and their wide forms to __isoc23_*
 * when a program is compiled for C23 or _GNU_SOURCE (which g++ always
 * defines).  The difference C23 makes is that base 0 and base 2 accept a
 * 0b or 0B prefix; the scanf forms are ours as they are (%i does not yet
 * take 0b).  In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>

/* Where the binary digits start if s has C23's 0b prefix for this base,
 * else 0; *neg says whether a minus came first. */
#define BINARY(T, SPACE) \
static const T *binary_##T(const T *s, int base, int *neg) \
{ \
	if (base != 0 && base != 2) return 0; \
	while (SPACE(*s)) s++; \
	*neg = *s == '-'; \
	if (*s == '-' || *s == '+') s++; \
	if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B') && (s[2] == '0' || s[2] == '1')) \
		return s + 2; \
	return 0; \
}
BINARY(char, isspace)
BINARY(wchar_t, iswspace)

/* A signed result from binary digits: the magnitude read unsigned (MAG),
 * then clamped as the signed call would; without the prefix, the plain
 * call (PLAIN). */
#define SIGNED(name, T, R, MAX, MIN, PLAIN, MAG) \
R name(const T *restrict s, T **restrict end, int base) \
{ \
	int neg; \
	const T *p = binary_##T(s, base, &neg); \
	unsigned long long v; \
	if (!p) return PLAIN(s, end, base); \
	errno = 0; \
	v = MAG(p, end, 2); \
	if (neg) { \
		if (errno == ERANGE || v > (unsigned long long)MAX + 1) return errno = ERANGE, MIN; \
		return v == (unsigned long long)MAX + 1 ? MIN : -(R)v; \
	} \
	if (errno == ERANGE || v > (unsigned long long)MAX) return errno = ERANGE, MAX; \
	return (R)v; \
}

/* An unsigned result: as the plain call, which negates after reading. */
#define UNSIGNED(name, T, R, MAX, PLAIN, MAG) \
R name(const T *restrict s, T **restrict end, int base) \
{ \
	int neg; \
	const T *p = binary_##T(s, base, &neg); \
	unsigned long long v; \
	if (!p) return PLAIN(s, end, base); \
	errno = 0; \
	v = MAG(p, end, 2); \
	if (errno == ERANGE || v > (unsigned long long)MAX) return errno = ERANGE, MAX; \
	return neg ? -(R)v : (R)v; \
}

SIGNED(__isoc23_strtol, char, long, LONG_MAX, LONG_MIN, strtol, strtoull)
SIGNED(__isoc23_strtoll, char, long long, LLONG_MAX, LLONG_MIN, strtoll, strtoull)
SIGNED(__isoc23_wcstol, wchar_t, long, LONG_MAX, LONG_MIN, wcstol, wcstoull)
SIGNED(__isoc23_wcstoll, wchar_t, long long, LLONG_MAX, LLONG_MIN, wcstoll, wcstoull)
UNSIGNED(__isoc23_strtoul, char, unsigned long, ULONG_MAX, strtoul, strtoull)
UNSIGNED(__isoc23_strtoull, char, unsigned long long, ULLONG_MAX, strtoull, strtoull)
UNSIGNED(__isoc23_wcstoul, wchar_t, unsigned long, ULONG_MAX, wcstoul, wcstoull)
UNSIGNED(__isoc23_wcstoull, wchar_t, unsigned long long, ULLONG_MAX, wcstoull, wcstoull)

intmax_t __isoc23_strtoimax(const char *restrict s, char **restrict e, int b) { return __isoc23_strtoll(s, e, b); }
uintmax_t __isoc23_strtoumax(const char *restrict s, char **restrict e, int b) { return __isoc23_strtoull(s, e, b); }
intmax_t __isoc23_wcstoimax(const wchar_t *restrict s, wchar_t **restrict e, int b) { return __isoc23_wcstoll(s, e, b); }
uintmax_t __isoc23_wcstoumax(const wchar_t *restrict s, wchar_t **restrict e, int b) { return __isoc23_wcstoull(s, e, b); }

/* The _l forms: our conversions do not depend on the locale. */
long __isoc23_strtol_l(const char *restrict s, char **restrict e, int b, locale_t l) { (void)l; return __isoc23_strtol(s, e, b); }
long long __isoc23_strtoll_l(const char *restrict s, char **restrict e, int b, locale_t l) { (void)l; return __isoc23_strtoll(s, e, b); }
unsigned long __isoc23_strtoul_l(const char *restrict s, char **restrict e, int b, locale_t l) { (void)l; return __isoc23_strtoul(s, e, b); }
unsigned long long __isoc23_strtoull_l(const char *restrict s, char **restrict e, int b, locale_t l) { (void)l; return __isoc23_strtoull(s, e, b); }
long __isoc23_wcstol_l(const wchar_t *restrict s, wchar_t **restrict e, int b, locale_t l) { (void)l; return __isoc23_wcstol(s, e, b); }
long long __isoc23_wcstoll_l(const wchar_t *restrict s, wchar_t **restrict e, int b, locale_t l) { (void)l; return __isoc23_wcstoll(s, e, b); }
unsigned long __isoc23_wcstoul_l(const wchar_t *restrict s, wchar_t **restrict e, int b, locale_t l) { (void)l; return __isoc23_wcstoul(s, e, b); }
unsigned long long __isoc23_wcstoull_l(const wchar_t *restrict s, wchar_t **restrict e, int b, locale_t l) { (void)l; return __isoc23_wcstoull(s, e, b); }

/* The scanf family. */
int __isoc23_vsscanf(const char *restrict s, const char *restrict f, va_list ap) { return vsscanf(s, f, ap); }
int __isoc23_vfscanf(FILE *restrict s, const char *restrict f, va_list ap) { return vfscanf(s, f, ap); }
int __isoc23_vscanf(const char *restrict f, va_list ap) { return vscanf(f, ap); }
int __isoc23_vswscanf(const wchar_t *restrict s, const wchar_t *restrict f, va_list ap) { return vswscanf(s, f, ap); }
int __isoc23_vfwscanf(FILE *restrict s, const wchar_t *restrict f, va_list ap) { return vfwscanf(s, f, ap); }
int __isoc23_vwscanf(const wchar_t *restrict f, va_list ap) { return vwscanf(f, ap); }

#define VARIADIC(name, vname, A, F) \
int name(A, F restrict f, ...) \
{ \
	va_list ap; \
	int r; \
	va_start(ap, f); \
	r = vname(s, f, ap); \
	va_end(ap); \
	return r; \
}
VARIADIC(__isoc23_sscanf, vsscanf, const char *restrict s, const char *)
VARIADIC(__isoc23_fscanf, vfscanf, FILE *restrict s, const char *)
VARIADIC(__isoc23_swscanf, vswscanf, const wchar_t *restrict s, const wchar_t *)
VARIADIC(__isoc23_fwscanf, vfwscanf, FILE *restrict s, const wchar_t *)

int __isoc23_scanf(const char *restrict f, ...)
{
	va_list ap;
	int r;
	va_start(ap, f);
	r = vscanf(f, ap);
	va_end(ap);
	return r;
}

int __isoc23_wscanf(const wchar_t *restrict f, ...)
{
	va_list ap;
	int r;
	va_start(ap, f);
	r = vwscanf(f, ap);
	va_end(ap);
	return r;
}
