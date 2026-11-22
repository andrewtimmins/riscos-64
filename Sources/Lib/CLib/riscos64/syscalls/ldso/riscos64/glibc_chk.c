/* glibc's front door: the fortify (_chk) family (Doc.Plans.LinuxBinaries
 * 2.2).  Debian builds with _FORTIFY_SOURCE, which turns a call whose
 * destination size the compiler knows into __<name>_chk with that size
 * as one more argument.  Each checks the size and does the plain call;
 * an overflow ends the program as glibc's does, through __chk_fail.
 * The names and argument orders are glibc's ABI; the code is ours.  In
 * libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/select.h>
#include <sys/socket.h>

_Noreturn void __chk_fail(void)
{
	static const char msg[] = "*** buffer overflow detected ***: terminated\n";
	write(2, msg, sizeof msg - 1);
	abort();
}

#define CHECK(ok) do { if (!(ok)) __chk_fail(); } while (0)

/* Memory and strings. */

void *__memcpy_chk(void *restrict d, const void *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return memcpy(d, s, n);
}

void *__memmove_chk(void *d, const void *s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return memmove(d, s, n);
}

void *__mempcpy_chk(void *restrict d, const void *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return mempcpy(d, s, n);
}

void *__memset_chk(void *d, int c, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return memset(d, c, n);
}

void __explicit_bzero_chk(void *d, size_t n, size_t dl)
{
	CHECK(n <= dl);
	explicit_bzero(d, n);
}

char *__strcpy_chk(char *restrict d, const char *restrict s, size_t dl)
{
	size_t n = strlen(s);
	CHECK(n < dl);
	return memcpy(d, s, n + 1);
}

char *__stpcpy_chk(char *restrict d, const char *restrict s, size_t dl)
{
	size_t n = strlen(s);
	CHECK(n < dl);
	memcpy(d, s, n + 1);
	return d + n;
}

char *__strncpy_chk(char *restrict d, const char *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return strncpy(d, s, n);
}

char *__stpncpy_chk(char *restrict d, const char *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return stpncpy(d, s, n);
}

char *__strcat_chk(char *restrict d, const char *restrict s, size_t dl)
{
	size_t a = strlen(d), b = strlen(s);
	CHECK(a < dl && b < dl - a);
	memcpy(d + a, s, b + 1);
	return d;
}

char *__strncat_chk(char *restrict d, const char *restrict s, size_t n, size_t dl)
{
	size_t a = strlen(d), b = strnlen(s, n);
	CHECK(a < dl && b < dl - a);
	memcpy(d + a, s, b);
	d[a + b] = 0;
	return d;
}

size_t __strlcpy_chk(char *restrict d, const char *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return strlcpy(d, s, n);
}

size_t __strlcat_chk(char *restrict d, const char *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return strlcat(d, s, n);
}

/* Wide memory and strings: the sizes are in wide characters. */

wchar_t *__wmemcpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wmemcpy(d, s, n);
}

wchar_t *__wmemmove_chk(wchar_t *d, const wchar_t *s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wmemmove(d, s, n);
}

wchar_t *__wmempcpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wmemcpy(d, s, n) + n;
}

wchar_t *__wmemset_chk(wchar_t *d, wchar_t c, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wmemset(d, c, n);
}

wchar_t *__wcscpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t dl)
{
	size_t n = wcslen(s);
	CHECK(n < dl);
	return wmemcpy(d, s, n + 1);
}

wchar_t *__wcpcpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t dl)
{
	size_t n = wcslen(s);
	CHECK(n < dl);
	wmemcpy(d, s, n + 1);
	return d + n;
}

wchar_t *__wcsncpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wcsncpy(d, s, n);
}

wchar_t *__wcpncpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wcpncpy(d, s, n);
}

wchar_t *__wcscat_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t dl)
{
	size_t a = wcslen(d), b = wcslen(s);
	CHECK(a < dl && b < dl - a);
	wmemcpy(d + a, s, b + 1);
	return d;
}

wchar_t *__wcsncat_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	size_t a = wcslen(d), b = wcsnlen(s, n);
	CHECK(a < dl && b < dl - a);
	wmemcpy(d + a, s, b);
	d[a + b] = 0;
	return d;
}

static size_t wcslcpy_(wchar_t *d, const wchar_t *s, size_t n)
{
	size_t l = wcslen(s);
	if (n) {
		size_t c = l < n - 1 ? l : n - 1;
		wmemcpy(d, s, c);
		d[c] = 0;
	}
	return l;
}

size_t __wcslcpy_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(n <= dl);
	return wcslcpy_(d, s, n);
}

size_t __wcslcat_chk(wchar_t *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	size_t a;
	CHECK(n <= dl);
	a = wcsnlen(d, n);
	if (a == n) return a + wcslen(s);
	return a + wcslcpy_(d + a, s, n - a);
}

/* Formatted output.  glibc's flag asks it to refuse %n in a writable
 * format; ours prints as the plain call does. */

int __vsprintf_chk(char *restrict s, int flag, size_t sl, const char *restrict fmt, va_list ap)
{
	int r;
	(void)flag;
	CHECK(sl > 0);
	r = vsnprintf(s, sl, fmt, ap);
	CHECK(r < 0 || (size_t)r < sl);
	return r;
}

int __sprintf_chk(char *restrict s, int flag, size_t sl, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	va_start(ap, fmt);
	r = __vsprintf_chk(s, flag, sl, fmt, ap);
	va_end(ap);
	return r;
}

int __vsnprintf_chk(char *restrict s, size_t n, int flag, size_t sl, const char *restrict fmt, va_list ap)
{
	(void)flag;
	CHECK(n <= sl);
	return vsnprintf(s, n, fmt, ap);
}

int __snprintf_chk(char *restrict s, size_t n, int flag, size_t sl, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	va_start(ap, fmt);
	r = __vsnprintf_chk(s, n, flag, sl, fmt, ap);
	va_end(ap);
	return r;
}

int __vprintf_chk(int flag, const char *restrict fmt, va_list ap)
{
	(void)flag;
	return vprintf(fmt, ap);
}

int __printf_chk(int flag, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vprintf(fmt, ap);
	va_end(ap);
	return r;
}

int __vfprintf_chk(FILE *restrict f, int flag, const char *restrict fmt, va_list ap)
{
	(void)flag;
	return vfprintf(f, fmt, ap);
}

int __fprintf_chk(FILE *restrict f, int flag, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vfprintf(f, fmt, ap);
	va_end(ap);
	return r;
}

int __vdprintf_chk(int fd, int flag, const char *restrict fmt, va_list ap)
{
	(void)flag;
	return vdprintf(fd, fmt, ap);
}

int __dprintf_chk(int fd, int flag, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vdprintf(fd, fmt, ap);
	va_end(ap);
	return r;
}

int __vasprintf_chk(char **restrict p, int flag, const char *restrict fmt, va_list ap)
{
	(void)flag;
	return vasprintf(p, fmt, ap);
}

int __asprintf_chk(char **restrict p, int flag, const char *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vasprintf(p, fmt, ap);
	va_end(ap);
	return r;
}

int __vwprintf_chk(int flag, const wchar_t *restrict fmt, va_list ap)
{
	(void)flag;
	return vwprintf(fmt, ap);
}

int __wprintf_chk(int flag, const wchar_t *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vwprintf(fmt, ap);
	va_end(ap);
	return r;
}

int __vfwprintf_chk(FILE *restrict f, int flag, const wchar_t *restrict fmt, va_list ap)
{
	(void)flag;
	return vfwprintf(f, fmt, ap);
}

int __fwprintf_chk(FILE *restrict f, int flag, const wchar_t *restrict fmt, ...)
{
	va_list ap;
	int r;
	(void)flag;
	va_start(ap, fmt);
	r = vfwprintf(f, fmt, ap);
	va_end(ap);
	return r;
}

int __vswprintf_chk(wchar_t *restrict s, size_t n, int flag, size_t sl, const wchar_t *restrict fmt, va_list ap)
{
	(void)flag;
	CHECK(n <= sl);
	return vswprintf(s, n, fmt, ap);
}

int __swprintf_chk(wchar_t *restrict s, size_t n, int flag, size_t sl, const wchar_t *restrict fmt, ...)
{
	va_list ap;
	int r;
	va_start(ap, fmt);
	r = __vswprintf_chk(s, n, flag, sl, fmt, ap);
	va_end(ap);
	return r;
}

void __vsyslog_chk(int pri, int flag, const char *fmt, va_list ap)
{
	(void)flag;
	vsyslog(pri, fmt, ap);
}

void __syslog_chk(int pri, int flag, const char *fmt, ...)
{
	va_list ap;
	(void)flag;
	va_start(ap, fmt);
	vsyslog(pri, fmt, ap);
	va_end(ap);
}

/* Input. */

ssize_t __read_chk(int fd, void *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return read(fd, buf, n);
}

ssize_t __pread_chk(int fd, void *buf, size_t n, off_t off, size_t bl)
{
	CHECK(n <= bl);
	return pread(fd, buf, n, off);
}

ssize_t __pread64_chk(int fd, void *buf, size_t n, off_t off, size_t bl)
{
	CHECK(n <= bl);
	return pread(fd, buf, n, off);
}

ssize_t __recv_chk(int fd, void *buf, size_t n, size_t bl, int flags)
{
	CHECK(n <= bl);
	return recv(fd, buf, n, flags);
}

ssize_t __recvfrom_chk(int fd, void *restrict buf, size_t n, size_t bl, int flags,
                       struct sockaddr *restrict a, socklen_t *restrict al)
{
	CHECK(n <= bl);
	return recvfrom(fd, buf, n, flags, a, al);
}

char *__fgets_chk(char *restrict s, size_t sl, int n, FILE *restrict f)
{
	CHECK(n >= 0 && (size_t)n <= sl);
	return fgets(s, n, f);
}

char *__fgets_unlocked_chk(char *restrict s, size_t sl, int n, FILE *restrict f)
{
	CHECK(n >= 0 && (size_t)n <= sl);
	return fgets_unlocked(s, n, f);
}

wchar_t *__fgetws_chk(wchar_t *restrict s, size_t sl, int n, FILE *restrict f)
{
	CHECK(n >= 0 && (size_t)n <= sl);
	return fgetws(s, n, f);
}

wchar_t *__fgetws_unlocked_chk(wchar_t *restrict s, size_t sl, int n, FILE *restrict f)
{
	CHECK(n >= 0 && (size_t)n <= sl);
	return fgetws_unlocked(s, n, f);
}

size_t __fread_chk(void *restrict p, size_t pl, size_t size, size_t n, FILE *restrict f)
{
	CHECK(!size || n <= pl / size);
	return fread(p, size, n, f);
}

size_t __fread_unlocked_chk(void *restrict p, size_t pl, size_t size, size_t n, FILE *restrict f)
{
	CHECK(!size || n <= pl / size);
	return fread_unlocked(p, size, n, f);
}

/* gets, which C11 removed, with the size glibc's fortify knows. */
char *__gets_chk(char *s, size_t sl)
{
	size_t i = 0;
	int c;
	while ((c = getchar()) != EOF && c != '\n') {
		CHECK(i + 1 < sl);
		s[i++] = (char)c;
	}
	if (c == EOF && (i == 0 || ferror(stdin))) return 0;
	CHECK(i < sl);
	s[i] = 0;
	return s;
}

/* The system's answers into a buffer of known size. */

ssize_t __readlink_chk(const char *restrict p, char *restrict buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return readlink(p, buf, n);
}

ssize_t __readlinkat_chk(int fd, const char *restrict p, char *restrict buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return readlinkat(fd, p, buf, n);
}

char *__getcwd_chk(char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return getcwd(buf, n);
}

char *__getwd_chk(char *buf, size_t bl)
{
	char *r = getcwd(buf, bl);
	if (!r && errno == ERANGE) __chk_fail();
	return r;
}

char *__realpath_chk(const char *restrict p, char *restrict r, size_t rl)
{
	CHECK(!r || rl >= PATH_MAX);
	return realpath(p, r);
}

size_t __confstr_chk(int name, char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return confstr(name, buf, n);
}

int __getgroups_chk(int n, gid_t *list, size_t ll)
{
	CHECK(n >= 0 && (size_t)n <= ll / sizeof *list);
	return getgroups(n, list);
}

int __gethostname_chk(char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return gethostname(buf, n);
}

int __getdomainname_chk(char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return getdomainname(buf, n);
}

int __getlogin_r_chk(char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return getlogin_r(buf, n);
}

int __ttyname_r_chk(int fd, char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return ttyname_r(fd, buf, n);
}

int __ptsname_r_chk(int fd, char *buf, size_t n, size_t bl)
{
	CHECK(n <= bl);
	return ptsname_r(fd, buf, n);
}

/* Multibyte conversions: the destination size is in its own units. */

size_t __mbstowcs_chk(wchar_t *restrict d, const char *restrict s, size_t n, size_t dl)
{
	CHECK(!d || n <= dl);
	return mbstowcs(d, s, n);
}

size_t __wcstombs_chk(char *restrict d, const wchar_t *restrict s, size_t n, size_t dl)
{
	CHECK(!d || n <= dl);
	return wcstombs(d, s, n);
}

size_t __mbsrtowcs_chk(wchar_t *restrict d, const char **restrict s, size_t n,
                       mbstate_t *restrict ps, size_t dl)
{
	CHECK(!d || n <= dl);
	return mbsrtowcs(d, s, n, ps);
}

size_t __wcsrtombs_chk(char *restrict d, const wchar_t **restrict s, size_t n,
                       mbstate_t *restrict ps, size_t dl)
{
	CHECK(!d || n <= dl);
	return wcsrtombs(d, s, n, ps);
}

size_t __mbsnrtowcs_chk(wchar_t *restrict d, const char **restrict s, size_t nms, size_t n,
                        mbstate_t *restrict ps, size_t dl)
{
	CHECK(!d || n <= dl);
	return mbsnrtowcs(d, s, nms, n, ps);
}

size_t __wcsnrtombs_chk(char *restrict d, const wchar_t **restrict s, size_t nwc, size_t n,
                        mbstate_t *restrict ps, size_t dl)
{
	CHECK(!d || n <= dl);
	return wcsnrtombs(d, s, nwc, n, ps);
}

size_t __wcrtomb_chk(char *restrict s, wchar_t wc, mbstate_t *restrict ps, size_t bl)
{
	CHECK(bl >= MB_CUR_MAX);
	return wcrtomb(s, wc, ps);
}

int __wctomb_chk(char *s, wchar_t wc, size_t bl)
{
	CHECK(!s || bl >= MB_CUR_MAX);
	return wctomb(s, wc);
}

/* poll and FD_SET. */

int __poll_chk(struct pollfd *fds, nfds_t n, int timeout, size_t fl)
{
	CHECK(n <= fl / sizeof *fds);
	return poll(fds, n, timeout);
}

int __ppoll_chk(struct pollfd *fds, nfds_t n, const struct timespec *ts,
                const sigset_t *ss, size_t fl)
{
	CHECK(n <= fl / sizeof *fds);
	return ppoll(fds, n, ts, ss);
}

/* FD_SET and the rest, fortified: the word of the set a descriptor is in. */
long __fdelt_chk(long d)
{
	CHECK(d >= 0 && d < FD_SETSIZE);
	return d / (8 * (long)sizeof(long));
}

/* open without the mode when O_CREAT or O_TMPFILE is not given: fortify's
 * check that it is not needed has been made by the compiler. */

int __open_2(const char *p, int flags)
{
	CHECK(!(flags & O_CREAT) && (flags & O_TMPFILE) != O_TMPFILE);
	return open(p, flags);
}

int __open64_2(const char *p, int flags)
{
	return __open_2(p, flags);
}

int __openat_2(int fd, const char *p, int flags)
{
	CHECK(!(flags & O_CREAT) && (flags & O_TMPFILE) != O_TMPFILE);
	return openat(fd, p, flags);
}

int __openat64_2(int fd, const char *p, int flags)
{
	return __openat_2(fd, p, flags);
}
