/* glibc's front door: the glibc-only calls that are not a second name of
 * ours (Doc.Plans.LinuxBinaries 2.2), each written here from what glibc's
 * manual and headers say it does; nothing of glibc's code.  In libc.so
 * only (ldso/riscos64). */

#define _GNU_SOURCE
#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <malloc.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/socket.h>

/* The top of the initial thread's stack, the address of argc, as glibc's
 * loader gives it; our loader sets it as it starts the program (dynlink.c).
 * An object: in the dynamic list (riscos64/glibc/dynamic.list). */
void *__libc_stack_end;

/* Which glibc this is, for programs that ask: the newest whose ABI CLib
 * answers for (riscos64/glibc/abi). */
const char *gnu_get_libc_version(void) { return "2.41"; }
const char *gnu_get_libc_release(void) { return "stable"; }

/* GNU strerror_r, which glibc's strerror_r is unless a program asks for
 * POSIX's (then __xpg_strerror_r, ours: src/string/riscos64): the message,
 * in buf only if it has to be.  Ours are all static, so never. */
char *glibc_strerror_r(int e, char *buf, size_t n) __asm__("strerror_r");
char *glibc_strerror_r(int e, char *buf, size_t n)
{
	(void)buf; (void)n;
	return strerror(e);
}
char *__strerror_r(int e, char *buf, size_t n) { return glibc_strerror_r(e, buf, n); }

/* GNU basename (string.h): what follows the last slash, "" after a
 * trailing one; the string is not changed.  POSIX's is __xpg_basename. */
char *glibc_basename(const char *s) __asm__("basename");
char *glibc_basename(const char *s)
{
	const char *p = strrchr(s, '/');
	return (char *)(p ? p + 1 : s);
}

/* error and error_at_line (error.h). */
unsigned int error_message_count;
int error_one_per_line;
void (*error_print_progname)(void);

static void error_tail(int status, int errnum, const char *fmt, va_list ap)
{
	vfprintf(stderr, fmt, ap);
	error_message_count++;
	if (errnum) fprintf(stderr, ": %s", strerror(errnum));
	fputc('\n', stderr);
	fflush(stderr);
	if (status) exit(status);
}

static void error_head(void)
{
	fflush(stdout);
	if (error_print_progname) error_print_progname();
	else fprintf(stderr, "%s: ", program_invocation_name);
}

void error(int status, int errnum, const char *fmt, ...)
{
	va_list ap;
	error_head();
	va_start(ap, fmt);
	error_tail(status, errnum, fmt, ap);
	va_end(ap);
}

void error_at_line(int status, int errnum, const char *file, unsigned int line, const char *fmt, ...)
{
	static const char *last_file;
	static unsigned int last_line;
	va_list ap;
	if (error_one_per_line) {
		if (line == last_line && file && last_file &&
		    (file == last_file || !strcmp(file, last_file)))
			return;
		last_file = file;
		last_line = line;
	}
	error_head();
	if (file) fprintf(stderr, "%s:%u: ", file, line);
	va_start(ap, fmt);
	error_tail(status, errnum, fmt, ap);
	va_end(ap);
}

/* glibc's malloc's own calls.  Ours (mallocng) keeps no such counts, so
 * the statistics are zero; the tuning calls are accepted and not acted on. */
struct glibc_mallinfo { int arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
struct glibc_mallinfo2 { size_t arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
struct glibc_mallinfo mallinfo(void) { return (struct glibc_mallinfo){ 0 }; }
struct glibc_mallinfo2 mallinfo2(void) { return (struct glibc_mallinfo2){ 0 }; }
int malloc_trim(size_t pad) { (void)pad; return 0; }
void malloc_stats(void) { }
int mallopt(int param, int value) { (void)param; (void)value; return 1; }
int malloc_info(int options, FILE *f)
{
	if (options) return errno = EINVAL, -1;
	return fputs("<malloc version=\"1\">\n</malloc>\n", f) < 0 ? -1 : 0;
}

void *pvalloc(size_t n)
{
	size_t page = (size_t)sysconf(_SC_PAGESIZE);
	if (n > SIZE_MAX - page) return errno = ENOMEM, (void *)0;
	return memalign(page, (n + page - 1) & -page);
}
void *__libc_pvalloc(size_t n) { return pvalloc(n); }

void __libc_freeres(void) { }

/* CPU_ALLOC (sched.h): a set big enough for count CPUs. */
void *__sched_cpualloc(size_t count)
{
	return malloc((count + 8 * sizeof(unsigned long) - 1) / (8 * sizeof(unsigned long)) * sizeof(unsigned long));
}

/* CMSG_NXTHDR's out-of-line form, as our macro computes it. */
struct cmsghdr *__cmsg_nxthdr(struct msghdr *m, struct cmsghdr *c)
{
	return CMSG_NXTHDR(m, c);
}

/* The classification calls glibc keeps as functions beside the macros:
 * __isinf and isinf say -1 for minus infinity. */
#undef isinf
#undef isnan
int __isinf(double x) { return __builtin_isinf(x) ? (signbit(x) ? -1 : 1) : 0; }
int __isinff(float x) { return __builtin_isinf(x) ? (signbit(x) ? -1 : 1) : 0; }
int __isinfl(long double x) { return __builtin_isinf(x) ? (signbit(x) ? -1 : 1) : 0; }
int isinf(double x) { return __isinf(x); }
int isinff(float x) { return __isinff(x); }
int isinfl(long double x) { return __isinfl(x); }
int __isnan(double x) { return __builtin_isnan(x) != 0; }
int __isnanf(float x) { return __builtin_isnan(x) != 0; }
int __isnanl(long double x) { return __builtin_isnan(x) != 0; }
int isnan(double x) { return __isnan(x); }
int isnanf(float x) { return __isnanf(x); }
int isnanl(long double x) { return __isnanl(x); }
int __finite(double x) { return __builtin_isfinite(x) != 0; }
int __finitef(float x) { return __builtin_isfinite(x) != 0; }
int __finitel(long double x) { return __builtin_isfinite(x) != 0; }
int finitel(long double x) { return __finitel(x); }

/* The ctype table read directly, as glibc's isctype does. */
const unsigned short **__ctype_b_loc(void);
int __isctype(int c, int mask) { return (*__ctype_b_loc())[c] & mask; }
int isctype(int c, int mask) { return __isctype(c, mask); }

char *canonicalize_file_name(const char *p) { return realpath(p, 0); }
int getpt(void) { return posix_openpt(O_RDWR | O_NOCTTY); }

int rpmatch(const char *r)
{
	if (*r == 'y' || *r == 'Y') return 1;
	if (*r == 'n' || *r == 'N') return 0;
	return -1;
}

int group_member(gid_t gid)
{
	int n;
	if (gid == getegid()) return 1;
	n = getgroups(0, 0);
	if (n > 0) {
		gid_t list[n];
		n = getgroups(n, list);
		for (int i = 0; i < n; i++)
			if (list[i] == gid) return 1;
	}
	return 0;
}

/* fcloseall: our streams are flushed; the standard ones stay open, since
 * closing them under a program that goes on printing helps nobody. */
int fcloseall(void) { return fflush(0) ? EOF : 0; }

void *rawmemchr(const void *s, int c)
{
	const unsigned char *p = s;
	while (*p != (unsigned char)c) p++;
	return (void *)p;
}
void *__rawmemchr(const void *s, int c) { return rawmemchr(s, c); }

wchar_t *wcschrnul(const wchar_t *s, wchar_t c)
{
	while (*s && *s != c) s++;
	return (wchar_t *)s;
}

wchar_t *wmempcpy(wchar_t *restrict d, const wchar_t *restrict s, size_t n)
{
	return wmemcpy(d, s, n) + n;
}

size_t wcslcpy(wchar_t *restrict d, const wchar_t *restrict s, size_t n)
{
	size_t l = wcslen(s);
	if (n) {
		size_t c = l < n - 1 ? l : n - 1;
		wmemcpy(d, s, c);
		d[c] = 0;
	}
	return l;
}

size_t wcslcat(wchar_t *restrict d, const wchar_t *restrict s, size_t n)
{
	size_t a = wcsnlen(d, n);
	if (a == n) return a + wcslen(s);
	return a + wcslcpy(d + a, s, n - a);
}

/* strfromd and its kin (C23): format as "%[.precision]conversion", one of
 * a A e E f F g G, else nothing is written. */
static int strfrom_format(char *f, size_t fn, const char *format, const char *len)
{
	const char *p = format;
	if (*p++ != '%') return -1;
	if (*p == '.') {
		p++;
		while (*p >= '0' && *p <= '9') p++;
	}
	if (!*p || !strchr("aAeEfFgG", *p) || p[1]) return -1;
	return snprintf(f, fn, "%.*s%s%c", (int)(p - format), format, len, *p) < (int)fn ? 0 : -1;
}

int strfromd(char *restrict s, size_t n, const char *restrict format, double x)
{
	char f[32];
	if (strfrom_format(f, sizeof f, format, "")) return errno = EINVAL, -1;
	return snprintf(s, n, f, x);
}

int strfromf(char *restrict s, size_t n, const char *restrict format, float x)
{
	return strfromd(s, n, format, x);
}

int strfroml(char *restrict s, size_t n, const char *restrict format, long double x)
{
	char f[32];
	if (strfrom_format(f, sizeof f, format, "L")) return errno = EINVAL, -1;
	return snprintf(s, n, f, x);
}

/* arc4random and its kin (glibc 2.36): the kernel's random numbers. */
void arc4random_buf(void *buf, size_t n)
{
	unsigned char *p = buf;
	while (n) {
		ssize_t r = getrandom(p, n, 0);
		if (r < 0) {
			if (errno == EINTR) continue;
			abort();
		}
		p += r;
		n -= (size_t)r;
	}
}

uint32_t arc4random(void)
{
	uint32_t v;
	arc4random_buf(&v, sizeof v);
	return v;
}

uint32_t arc4random_uniform(uint32_t upper)
{
	uint32_t v, min;
	if (upper < 2) return 0;
	min = -upper % upper;                    /* 2^32 mod upper: below it, a bias */
	do v = arc4random(); while (v < min);
	return v % upper;
}

/* closefrom (glibc 2.34) and close_range (Linux 5.9, glibc 2.34). */
static unsigned int open_max(void)
{
	struct rlimit r;
	if (getrlimit(RLIMIT_NOFILE, &r) || r.rlim_cur == RLIM_INFINITY || r.rlim_cur > 65536)
		return 65536;
	return (unsigned int)r.rlim_cur;
}

int close_range(unsigned int first, unsigned int last, int flags)
{
	unsigned int max = open_max();
	if (first > last || (flags & ~4)) return errno = EINVAL, -1;
	if (last >= max) last = max - 1;
	for (unsigned int fd = first; fd <= last && fd < max; fd++) {
		if (flags & 4) {                     /* CLOSE_RANGE_CLOEXEC */
			int f = fcntl((int)fd, F_GETFD);
			if (f >= 0) fcntl((int)fd, F_SETFD, f | FD_CLOEXEC);
		} else {
			close((int)fd);
		}
	}
	return 0;
}

void closefrom(int low)
{
	close_range(low < 0 ? 0 : (unsigned int)low, ~0U, 0);
}

/* The names of errors and signals (glibc 2.32). */
static const char *const err_names[] = {
#define E(n) [n] = #n,
E(EPERM) E(ENOENT) E(ESRCH) E(EINTR) E(EIO) E(ENXIO) E(E2BIG) E(ENOEXEC) 
E(EBADF) E(ECHILD) E(EAGAIN) E(ENOMEM) E(EACCES) E(EFAULT) E(ENOTBLK) E(EBUSY) 
E(EEXIST) E(EXDEV) E(ENODEV) E(ENOTDIR) E(EISDIR) E(EINVAL) E(ENFILE) E(EMFILE) 
E(ENOTTY) E(ETXTBSY) E(EFBIG) E(ENOSPC) E(ESPIPE) E(EROFS) E(EMLINK) E(EPIPE) 
E(EDOM) E(ERANGE) E(EDEADLK) E(ENAMETOOLONG) E(ENOLCK) E(ENOSYS) E(ENOTEMPTY) E(ELOOP) 
E(ENOMSG) E(EIDRM) E(ECHRNG) E(EL2NSYNC) E(EL3HLT) E(EL3RST) E(ELNRNG) E(EUNATCH) 
E(ENOCSI) E(EL2HLT) E(EBADE) E(EBADR) E(EXFULL) E(ENOANO) E(EBADRQC) E(EBADSLT) 
E(EBFONT) E(ENOSTR) E(ENODATA) E(ETIME) E(ENOSR) E(ENONET) E(ENOPKG) E(EREMOTE) 
E(ENOLINK) E(EADV) E(ESRMNT) E(ECOMM) E(EPROTO) E(EMULTIHOP) E(EDOTDOT) E(EBADMSG) 
E(EOVERFLOW) E(ENOTUNIQ) E(EBADFD) E(EREMCHG) E(ELIBACC) E(ELIBBAD) E(ELIBSCN) E(ELIBMAX) 
E(ELIBEXEC) E(EILSEQ) E(ERESTART) E(ESTRPIPE) E(EUSERS) E(ENOTSOCK) E(EDESTADDRREQ) E(EMSGSIZE) 
E(EPROTOTYPE) E(ENOPROTOOPT) E(EPROTONOSUPPORT) E(ESOCKTNOSUPPORT) E(EOPNOTSUPP) E(EPFNOSUPPORT) E(EAFNOSUPPORT) E(EADDRINUSE) 
E(EADDRNOTAVAIL) E(ENETDOWN) E(ENETUNREACH) E(ENETRESET) E(ECONNABORTED) E(ECONNRESET) E(ENOBUFS) E(EISCONN) 
E(ENOTCONN) E(ESHUTDOWN) E(ETOOMANYREFS) E(ETIMEDOUT) E(ECONNREFUSED) E(EHOSTDOWN) E(EHOSTUNREACH) E(EALREADY) 
E(EINPROGRESS) E(ESTALE) E(EUCLEAN) E(ENOTNAM) E(ENAVAIL) E(EISNAM) E(EREMOTEIO) E(EDQUOT) 
E(ENOMEDIUM) E(EMEDIUMTYPE) E(ECANCELED) E(ENOKEY) E(EKEYEXPIRED) E(EKEYREVOKED) E(EKEYREJECTED) E(EOWNERDEAD) 
E(ENOTRECOVERABLE) E(ERFKILL) E(EHWPOISON)
#undef E
};

const char *strerrorname_np(int e)
{
	if (e < 0 || (size_t)e >= sizeof err_names / sizeof *err_names) return 0;
	return err_names[e];
}

const char *strerrordesc_np(int e)
{
	if (!strerrorname_np(e)) return 0;
	return strerror(e);
}

static const char sig_names[][8] = {
	"", "HUP", "INT", "QUIT", "ILL", "TRAP", "ABRT", "BUS", "FPE", "KILL", "USR1",
	"SEGV", "USR2", "PIPE", "ALRM", "TERM", "STKFLT", "CHLD", "CONT", "STOP", "TSTP",
	"TTIN", "TTOU", "URG", "XCPU", "XFSZ", "VTALRM", "PROF", "WINCH", "IO", "PWR", "SYS"
};

const char *sigabbrev_np(int sig)
{
	if (sig < 1 || (size_t)sig >= sizeof sig_names / sizeof *sig_names) return 0;
	return sig_names[sig];
}

const char *sigdescr_np(int sig)
{
	if (sig < 1 || sig >= _NSIG) return 0;
	return strsignal(sig);
}

/* The BSD signal mask calls, on a mask of the first 32 signals. */
static int mask_word(const sigset_t *s)
{
	int m = 0;
	for (int sig = 1; sig < 32; sig++)
		if (sigismember(s, sig) == 1) m |= 1 << (sig - 1);
	return m;
}

static int mask_set(int how, int mask)
{
	sigset_t s, old;
	sigemptyset(&s);
	for (int sig = 1; sig < 32; sig++)
		if (mask & (1 << (sig - 1))) sigaddset(&s, sig);
	if (sigprocmask(how, &s, &old)) return -1;
	return mask_word(&old);
}

int sigblock(int mask) { return mask_set(SIG_BLOCK, mask); }
int sigsetmask(int mask) { return mask_set(SIG_SETMASK, mask); }
int siggetmask(void) { return mask_set(SIG_BLOCK, 0); }

/* glibc's two other assertion ends. */
_Noreturn void __assert_fail(const char *, const char *, int, const char *);
_Noreturn void __assert(const char *a, const char *file, int line)
{
	__assert_fail(a, file, line, "");
}

_Noreturn void __assert_perror_fail(int e, const char *file, unsigned int line, const char *func)
{
	fprintf(stderr, "%s: %s:%u: %s%sUnexpected error: %s.\n", program_invocation_name,
	        file, line, func ? func : "", func ? ": " : "", strerror(e));
	fflush(stderr);
	abort();
}

/* backtrace (execinfo.h), by the frame records.  AArch64 code built with
 * frame pointers (as Debian's and ours) links each frame's X29 to the
 * one before, with the return address beside it; a frame that does not
 * keep one ends the walk early rather than wrongly, since a record is
 * followed only upwards, aligned and within 8 MB. */
int backtrace(void **buf, int n)
{
	void **fp = __builtin_frame_address(0);
	int i = 0;
	while (i < n && fp) {
		void **next = fp[0];
		if (!fp[1]) break;
		buf[i++] = fp[1];
		if (next <= fp || (uintptr_t)next & 15 || (char *)next - (char *)fp > (8 << 20)) break;
		fp = next;
	}
	return i;
}
int __backtrace(void **buf, int n) __attribute__((alias("backtrace")));

static int symbol_line(char *s, size_t n, void *a)
{
	Dl_info d;
	if (dladdr(a, &d) && d.dli_fname) {
		if (d.dli_sname)
			return snprintf(s, n, "%s(%s+0x%lx) [%p]", d.dli_fname, d.dli_sname,
			                (unsigned long)((char *)a - (char *)d.dli_saddr), a);
		return snprintf(s, n, "%s(+0x%lx) [%p]", d.dli_fname,
		                (unsigned long)((char *)a - (char *)d.dli_fbase), a);
	}
	return snprintf(s, n, "[%p]", a);
}

char **backtrace_symbols(void *const *buf, int n)
{
	size_t total = 0;
	char **r, *p;
	if (n <= 0) return 0;
	for (int i = 0; i < n; i++) total += (size_t)symbol_line(0, 0, buf[i]) + 1;
	r = malloc(n * sizeof *r + total);
	if (!r) return 0;
	p = (char *)(r + n);
	for (int i = 0; i < n; i++) {
		int l = symbol_line(p, total, buf[i]);
		r[i] = p;
		p += l + 1;
		total -= (size_t)l + 1;
	}
	return r;
}
char **__backtrace_symbols(void *const *buf, int n) __attribute__((alias("backtrace_symbols")));

void backtrace_symbols_fd(void *const *buf, int n, int fd)
{
	for (int i = 0; i < n; i++) {
		char s[512];
		int l = symbol_line(s, sizeof s - 1, buf[i]);
		if (l > (int)sizeof s - 2) l = (int)sizeof s - 2;
		s[l] = '\n';
		write(fd, s, (size_t)l + 1);
	}
}
void __backtrace_symbols_fd(void *const *buf, int n, int fd) __attribute__((alias("backtrace_symbols_fd")));
