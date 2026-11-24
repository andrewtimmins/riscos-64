/* glibc's front door: the glibc-only names Debian 13's Firefox ESR and its
 * libraries import (libxul, the firefox program, NSPR, libasound,
 * libsystemd under libdbus), measured with nm on 24/11/2026 and listed in
 * riscos64/glibc/needed-debian-desktop.  Each is written from what glibc's manual
 * and headers say it does; nothing of glibc's code.  In libc.so only
 * (ldso/riscos64). */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <netdb.h>
#include <pthread.h>
#include <resolv.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ucontext.h>
#include <sys/epoll.h>
#include "pthread_impl.h"

/* --- thread_local destructors ------------------------------------------
 * __cxa_thread_atexit_impl (glibc 2.18): libstdc++ (and code built by a
 * glibc GCC) registers the destructor of each thread_local object as the
 * thread first touches it; they run in the reverse order when the thread
 * ends.  Here a list per thread, run by a key's destructor, which musl
 * calls at pthread_exit (and so at a thread's return).  The dso argument
 * (glibc keeps the object loaded while destructors are owed) is not used:
 * nothing here unloads an object with live threads. */
struct tls_dtor {
	void (*f)(void *);
	void *obj;
	struct tls_dtor *next;
};
static pthread_key_t tls_dtor_key;
static pthread_once_t tls_dtor_once = PTHREAD_ONCE_INIT;

static void tls_dtor_run(void *p)
{
	struct tls_dtor *d = p;
	while (d) {
		struct tls_dtor *n = d->next;
		d->f(d->obj);
		free(d);
		d = n;
		/* A destructor may have registered more. */
		if (!d) {
			d = pthread_getspecific(tls_dtor_key);
			pthread_setspecific(tls_dtor_key, 0);
		}
	}
}

static void tls_dtor_init(void) { pthread_key_create(&tls_dtor_key, tls_dtor_run); }

int __cxa_thread_atexit_impl(void (*f)(void *), void *obj, void *dso)
{
	struct tls_dtor *d;
	(void)dso;
	pthread_once(&tls_dtor_once, tls_dtor_init);
	d = malloc(sizeof *d);
	if (!d) return -1;
	d->f = f;
	d->obj = obj;
	d->next = pthread_getspecific(tls_dtor_key);
	pthread_setspecific(tls_dtor_key, d);
	return 0;
}

/* --- glibc's C pthread_cleanup_push -------------------------------------
 * glibc's pthread_cleanup_push macro (C, no exceptions) does
 *   __sigsetjmp(buf->cancel_jmp_buf, 0) and, if that returned non-zero (a
 *   cancellation or pthread_exit unwinding through), runs the handler and
 *   calls __pthread_unwind_next(buf); else __pthread_register_cancel(buf);
 * and pthread_cleanup_pop calls __pthread_unregister_cancel(buf) then the
 * handler if asked.  The buffer is glibc's __pthread_unwind_buf_t: the
 * jump buffer (22 registers and a mask flag, 184 bytes), then four
 * private pointers.  Those four hold one of musl's own cleanup records,
 * pushed on musl's list, whose function jumps back into the macro: so
 * musl's pthread_exit runs glibc programs' handlers in their place in
 * the order, among natives' ones.  __pthread_unwind_next goes on with the
 * exit (pthread_exit again, with the value the thread is ending with;
 * musl's pops each record before calling it). */
struct glibc_unwind_buf {
	struct {
		unsigned long jb[22];
		int mask_was_saved;
	} cancel_jmp_buf[1];
	union {
		void *pad[4];
		struct __ptcb cb;
	} priv;
};
_Static_assert(sizeof(struct __ptcb) <= 4 * sizeof(void *), "musl's cleanup record fits glibc's private words");
_Static_assert(offsetof(struct glibc_unwind_buf, priv) == 184, "glibc's __pthread_unwind_buf_t layout");

_Noreturn void glibc_longjmp(void *jb, int v) __asm__("longjmp");

static void glibc_cancel_jump(void *p)
{
	struct glibc_unwind_buf *b = p;
	/* The registers glibc's __sigsetjmp saved, which are ours: one libc,
	 * and setjmp with no mask stores only the 22 registers. */
	glibc_longjmp(b->cancel_jmp_buf, 1);
}

void __pthread_register_cancel(struct glibc_unwind_buf *b)
{
	_pthread_cleanup_push(&b->priv.cb, glibc_cancel_jump, b);
}

void __pthread_unregister_cancel(struct glibc_unwind_buf *b)
{
	_pthread_cleanup_pop(&b->priv.cb, 0);
}

_Noreturn void __pthread_unwind_next(struct glibc_unwind_buf *b)
{
	(void)b;
	/* The value the thread is ending with, which musl's pthread_exit
	 * stored before running the records (PTHREAD_CANCELED for a
	 * cancellation). */
	pthread_exit(__pthread_self()->result);
}

/* --- getcontext ----------------------------------------------------------
 * The calling context into a ucontext_t, in the kernel's AArch64 layout
 * (signals-are-linux-shaped): the callee-saved registers, the stack, the
 * return address as the PC, and the signal mask.  Used by Firefox's crash
 * reporter and profiler to describe a thread; nothing here resumes one
 * (setcontext is not exported).  The FP/SIMD record is left out: the
 * reserved area starts with a zero record, the end. */
_Static_assert(offsetof(ucontext_t, uc_mcontext) == 176, "ucontext_t layout");
_Static_assert(offsetof(ucontext_t, uc_sigmask) == 40, "ucontext_t layout");
_Static_assert(offsetof(mcontext_t, regs) == 8, "mcontext_t layout");
_Static_assert(offsetof(mcontext_t, sp) == 256, "mcontext_t layout");
_Static_assert(offsetof(mcontext_t, pc) == 264, "mcontext_t layout");

int glibc_getcontext_mask(ucontext_t *u);
int glibc_getcontext_mask(ucontext_t *u)
{
	u->uc_flags = 0;
	u->uc_link = 0;
	u->uc_stack.ss_sp = 0;
	u->uc_stack.ss_flags = 0;
	u->uc_stack.ss_size = 0;
	memset(u->uc_mcontext.__reserved, 0, 16);
	return pthread_sigmask(SIG_BLOCK, 0, &u->uc_sigmask) ? -1 : 0;
}

/* regs[n] is at 176 + 8 + 8n; sp at 176 + 256, pc at 176 + 264. */
__asm__(
	".text\n"
	".global getcontext\n"
	".type getcontext, %function\n"
	"getcontext:\n"
	"	str	xzr, [x0, #184]\n"          /* x0: 0, getcontext's result */
	"	stp	x18, x19, [x0, #184 + 18*8]\n"
	"	stp	x20, x21, [x0, #184 + 20*8]\n"
	"	stp	x22, x23, [x0, #184 + 22*8]\n"
	"	stp	x24, x25, [x0, #184 + 24*8]\n"
	"	stp	x26, x27, [x0, #184 + 26*8]\n"
	"	stp	x28, x29, [x0, #184 + 28*8]\n"
	"	str	x30, [x0, #184 + 30*8]\n"
	"	mov	x1, sp\n"
	"	str	x1, [x0, #176 + 256]\n"
	"	str	x30, [x0, #176 + 264]\n"
	"	str	xzr, [x0, #176]\n"          /* fault_address */
	"	b	glibc_getcontext_mask\n"
	".size getcontext, . - getcontext\n");

/* --- dladdr1 -------------------------------------------------------------
 * dladdr, and one more thing: RTLD_DL_LINKMAP (2) the object's link_map,
 * which is the loader's own record of it (its first five words are
 * link_map's, as musl lays it out), found by its name; RTLD_DL_SYMENT (1)
 * the symbol's ELF entry, which is not kept here: null, as glibc gives
 * when the address is in no symbol. */
int dladdr1(const void *addr, Dl_info *info, void **extra, int flags)
{
	int r = dladdr(addr, info);
	if (!r || !extra) return r;
	*extra = 0;
	if (flags == 2 && info->dli_fname) {
		void *h = dlopen(info->dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h) {
			*extra = h;
			dlclose(h);
		}
	}
	return r;
}

/* --- epoll_pwait2 (glibc 2.35): epoll_pwait with a timespec timeout, in
 * whole milliseconds rounded up so it never returns early. */
int epoll_pwait2(int fd, struct epoll_event *ev, int n, const struct timespec *t,
                 const sigset_t *sigs)
{
	int ms = -1;
	if (t) {
		if (t->tv_sec < 0 || t->tv_nsec < 0 || t->tv_nsec >= 1000000000L) {
			errno = EINVAL;
			return -1;
		}
		if (t->tv_sec >= INT_MAX / 1000 - 1) ms = INT_MAX;
		else ms = (int)(t->tv_sec * 1000 + (t->tv_nsec + 999999) / 1000000);
	}
	return epoll_pwait(fd, ev, n, ms, sigs);
}

/* --- getcpu (glibc 2.29): the CPU this thread is on, and node 0 (one
 * memory node). */
int getcpu(unsigned int *cpu, unsigned int *node)
{
	int c = sched_getcpu();
	if (c < 0) return -1;
	if (cpu) *cpu = (unsigned)c;
	if (node) *node = 0;
	return 0;
}

/* --- getprotobyname_r, getprotobynumber_r: musl's table entry, copied
 * into the caller's buffer (its name and aliases). */
static int proto_copy(const struct protoent *p, struct protoent *out, char *buf, size_t len,
                      struct protoent **res)
{
	size_t na = 0, need, i;
	char **al;
	char *s;
	*res = 0;
	if (!p) return ENOENT;
	while (p->p_aliases && p->p_aliases[na]) na++;
	need = (na + 1) * sizeof(char *) + strlen(p->p_name) + 1;
	for (i = 0; i < na; i++) need += strlen(p->p_aliases[i]) + 1;
	if (len < need + sizeof(char *)) return ERANGE;
	/* Pointers first, aligned. */
	al = (char **)(((uintptr_t)buf + sizeof(char *) - 1) & ~(uintptr_t)(sizeof(char *) - 1));
	s = (char *)(al + na + 1);
	out->p_name = strcpy(s, p->p_name);
	s += strlen(s) + 1;
	for (i = 0; i < na; i++) {
		al[i] = strcpy(s, p->p_aliases[i]);
		s += strlen(s) + 1;
	}
	al[na] = 0;
	out->p_aliases = al;
	out->p_proto = p->p_proto;
	*res = out;
	return 0;
}

static pthread_mutex_t proto_lock = PTHREAD_MUTEX_INITIALIZER;

int getprotobyname_r(const char *name, struct protoent *out, char *buf, size_t len,
                     struct protoent **res)
{
	int e;
	pthread_mutex_lock(&proto_lock);
	e = proto_copy(getprotobyname(name), out, buf, len, res);
	pthread_mutex_unlock(&proto_lock);
	return e;
}

int getprotobynumber_r(int num, struct protoent *out, char *buf, size_t len,
                       struct protoent **res)
{
	int e;
	pthread_mutex_lock(&proto_lock);
	e = proto_copy(getprotobynumber(num), out, buf, len, res);
	pthread_mutex_unlock(&proto_lock);
	return e;
}

/* --- parse_printf_format (printf.h): the types of the arguments a format
 * takes, in order, as glibc's PA_ values; the count returned whether or
 * not it fits.  Positional (%n$) formats are counted by their highest
 * position. */
enum { PA_INT, PA_CHAR, PA_WCHAR, PA_STRING, PA_WSTRING, PA_POINTER, PA_FLOAT, PA_DOUBLE };
#define PA_FLAG_LONG_LONG (1 << 8)
#define PA_FLAG_LONG_DOUBLE PA_FLAG_LONG_LONG
#define PA_FLAG_LONG (1 << 9)
#define PA_FLAG_SHORT (1 << 10)
#define PA_FLAG_PTR (1 << 11)

static void pa_put(int *types, size_t n, size_t *i, int t)
{
	if (*i < n && types) types[*i] = t;
	(*i)++;
}

size_t parse_printf_format(const char *f, size_t n, int *types)
{
	size_t i = 0;
	while (*f) {
		int flags = 0, t;
		if (*f++ != '%') continue;
		if (*f == '%') { f++; continue; }
		/* n$ position: skipped (the order is taken as written). */
		{
			const char *p = f;
			while (*p >= '0' && *p <= '9') p++;
			if (*p == '$' && p != f) f = p + 1;
		}
		while (*f && strchr("-+ #0'I", *f)) f++;
		if (*f == '*') { pa_put(types, n, &i, PA_INT); f++; while (*f >= '0' && *f <= '9') f++; if (*f == '$') f++; }
		else while (*f >= '0' && *f <= '9') f++;
		if (*f == '.') {
			f++;
			if (*f == '*') { pa_put(types, n, &i, PA_INT); f++; while (*f >= '0' && *f <= '9') f++; if (*f == '$') f++; }
			else while (*f >= '0' && *f <= '9') f++;
		}
		for (;;) {
			if (*f == 'h') { flags |= PA_FLAG_SHORT; f++; if (*f == 'h') f++; }
			else if (*f == 'l') { f++; if (*f == 'l') { flags |= PA_FLAG_LONG_LONG; f++; } else flags |= PA_FLAG_LONG; }
			else if (*f == 'L' || *f == 'q') { flags |= PA_FLAG_LONG_DOUBLE; f++; }
			else if (*f == 'j' || *f == 'z' || *f == 't' || *f == 'Z') { flags |= PA_FLAG_LONG; f++; }
			else break;
		}
		switch (*f) {
		case 'd': case 'i': case 'o': case 'u': case 'x': case 'X': t = PA_INT | flags; break;
		case 'c': t = (flags & PA_FLAG_LONG) ? PA_WCHAR : PA_CHAR; break;
		case 'C': t = PA_WCHAR; break;
		case 's': t = (flags & PA_FLAG_LONG) ? PA_WSTRING : PA_STRING; break;
		case 'S': t = PA_WSTRING; break;
		case 'p': t = PA_POINTER; break;
		case 'n': t = PA_INT | PA_FLAG_PTR; break;
		case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
			t = PA_DOUBLE | (flags & PA_FLAG_LONG_DOUBLE); break;
		case 'm': f++; continue;
		case 0: return i;
		default: t = PA_INT; break;
		}
		f++;
		pa_put(types, n, &i, t);
	}
	return i;
}

/* --- pidfd_open, pidfd_send_signal (glibc 2.36): no process file
 * descriptors here; callers (libsystemd) fall back to pids on ENOSYS. */
int pidfd_open(int pid, unsigned int flags)
{
	(void)pid; (void)flags;
	errno = ENOSYS;
	return -1;
}

int pidfd_send_signal(int fd, int sig, void *info, unsigned int flags)
{
	(void)fd; (void)sig; (void)info; (void)flags;
	errno = ENOSYS;
	return -1;
}

/* --- the reentrant resolver (resolv.h): glibc's res_state is the
 * caller's, and ours keeps none, so __res_ninit has nothing to set up and
 * res_nquery is res_query (the system's resolver configuration). */
int __res_ninit(void *state) { (void)state; return 0; }
void __res_nclose(void *state) { (void)state; }
int res_nquery(void *state, const char *name, int class, int type, unsigned char *ans, int len)
{
	(void)state;
	return res_query(name, class, type, ans, len);
}
