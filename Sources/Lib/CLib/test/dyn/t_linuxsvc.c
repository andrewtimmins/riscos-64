/* t_linuxsvc: Linux code inside a native task (Doc.Plans.LinuxBinaries
 * 7.3).  Linked with a GNU build-id, as every Linux-built object is, so
 * the loader (ldso/dynlink.c, register_linux_code) gives its text to the
 * kernel as Linux code; its own SVC #0s are then Linux system calls,
 * answered by LinuxSubsystem through libc.so (src/riscos/linuxcode.c),
 * while its calls of the library are the library's SWIs as ever.  It
 * checks, each with raw calls from its own code: write, getpid against
 * the library's, gettid, clock_gettime, every register but X0 kept
 * (X1 to X30 and the SIMD registers), futex (a wake of nothing, a wait
 * that does not match, and a wait woken by another thread), raw calls
 * from four threads at once, rt_sigaction without a restorer and a raw
 * kill, a handler with its own restorer (Zig's: a raw rt_sigreturn),
 * clone3 and io_uring_setup refused with ENOSYS, a Linux-built library
 * by dlopen whose own raw calls are answered, and a raw exit_group.
 * Needs LinuxSubsystem loaded.  argv[1] is the output file; the library,
 * libt_linuxlib.so, is beside it. */
#define _GNU_SOURCE
#include "../posix/common.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>

static long raw(long n, long a, long b, long c, long d, long e, long f)
{
	register long x8 __asm__("x8") = n;
	register long x0 __asm__("x0") = a;
	register long x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e;
	register long x5 __asm__("x5") = f;
	__asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
	                 : "memory");
	return x0;
}

/* regs_kept(n): a raw call n with every other register set to a known
 * value first; the number of registers not as they were after it. */
long regs_kept(long n);
__asm__(
	".text\n.balign 4\n.global regs_kept\n.type regs_kept,%function\n"
	"regs_kept:\n"
	"	stp x29, x30, [sp, #-112]!\n"
	"	stp x19, x20, [sp, #16]\n	stp x21, x22, [sp, #32]\n"
	"	stp x23, x24, [sp, #48]\n	stp x25, x26, [sp, #64]\n"
	"	stp x27, x28, [sp, #80]\n	str x18, [sp, #96]\n"
	"	stp d8, d9, [sp, #-64]!\n	stp d10, d11, [sp, #16]\n"
	"	stp d12, d13, [sp, #32]\n	stp d14, d15, [sp, #48]\n"
	"	mov x8, x0\n"
	"	mov x0, #0x100\n"
	"	.irp r,1,2,3,4,5,6,7,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30\n"
	"	add x\\r, x0, #\\r\n"
	"	.endr\n"
	"	.irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
	"	dup v\\r\\().2d, x9\n"
	"	.endr\n"
	"	mov x0, #0\n"
	"	svc #0\n"
	"	mov x0, #0\n"
	"	.irp r,1,2,3,4,5,6,7,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30\n"
	"	cmp x\\r, #(0x100 + \\r)\n	cinc x0, x0, ne\n"
	"	.endr\n"
	"	.irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
	"	mov x16, v\\r\\().d[0]\n	cmp x16, #0x109\n	cinc x0, x0, ne\n"
	"	.endr\n"
	"	ldp d10, d11, [sp, #16]\n	ldp d12, d13, [sp, #32]\n"
	"	ldp d14, d15, [sp, #48]\n	ldp d8, d9, [sp], #64\n"
	"	ldr x18, [sp, #96]\n"
	"	ldp x19, x20, [sp, #16]\n	ldp x21, x22, [sp, #32]\n"
	"	ldp x23, x24, [sp, #48]\n	ldp x25, x26, [sp, #64]\n"
	"	ldp x27, x28, [sp, #80]\n	ldp x29, x30, [sp], #112\n"
	"	ret\n"
	".size regs_kept, . - regs_kept\n");

/* Zig's restorer: a raw rt_sigreturn, from this program's own code. */
void own_restorer(void);
__asm__(
	".text\n.balign 4\n.global own_restorer\n.type own_restorer,%function\n"
	"own_restorer:\n	mov x8, #139\n	svc #0\n	brk #1\n"
	".size own_restorer, . - own_restorer\n");

#define SYS_write 64
#define SYS_exit_group 94
#define SYS_futex 98
#define SYS_clock_gettime 113
#define SYS_kill 129
#define SYS_rt_sigaction 134
#define SYS_getpid 172
#define SYS_gettid 178
#define SYS_io_uring_setup 425
#define SYS_clone3 435
#define FUTEX_WAIT_PRIVATE 128
#define FUTEX_WAKE_PRIVATE 129

struct ksigaction { unsigned long handler, flags, restorer, mask; };

static volatile int handled, futex_word, futex_woken;
static volatile long thread_bad;

static void handler(int sig) { handled += sig; }

static void *waiter(void *arg)
{
	(void)arg;
	while (futex_word == 0)
		raw(SYS_futex, (long)&futex_word, FUTEX_WAIT_PRIVATE, 0, 0, 0, 0);
	futex_woken = 1;
	return NULL;
}

static void *caller(void *arg)
{
	struct timespec t;
	long pid = (long)arg;
	for (int i = 0; i < 500; i++) {
		if (raw(SYS_getpid, 0, 0, 0, 0, 0, 0) != pid) thread_bad++;
		if (raw(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&t, 0, 0, 0, 0) != 0) thread_bad++;
		if (regs_kept(SYS_gettid) != 0) thread_bad++;
	}
	return NULL;
}

int main(int argc, char **argv)
{
	static const char line[] = "raw write: done\n";
	struct timespec t = { 0, 0 };
	struct ksigaction act;
	pthread_t threads[4], w;
	char path[700];
	void *lib;
	long r;

	test_start(argc, argv);
	fflush(stdout);
	CHECK(raw(SYS_write, 1, (long)line, sizeof line - 1, 0, 0, 0) == (long)sizeof line - 1);
	CHECK(raw(SYS_getpid, 0, 0, 0, 0, 0, 0) == getpid());
	r = raw(SYS_gettid, 0, 0, 0, 0, 0, 0);
	CHECK(r > 0 && r == gettid());
	CHECK(raw(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&t, 0, 0, 0, 0) == 0 &&
	      (t.tv_sec != 0 || t.tv_nsec != 0));
	CHECK(raw(SYS_clock_gettime, 99, (long)&t, 0, 0, 0, 0) == -EINVAL);
	r = regs_kept(SYS_getpid);
	if (r) printf("registers changed: %ld\n", r);
	CHECK(r == 0);
	printf("calls: done\n");

	CHECK(raw(SYS_futex, (long)&futex_word, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0) == 0);
	CHECK(raw(SYS_futex, (long)&futex_word, FUTEX_WAIT_PRIVATE, 1, 0, 0, 0) == -EAGAIN);
	CHECK(pthread_create(&w, NULL, waiter, NULL) == 0);
	usleep(100000);
	futex_word = 1;
	while (!futex_woken)
		raw(SYS_futex, (long)&futex_word, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0);
	CHECK(pthread_join(w, NULL) == 0);
	printf("futex: done\n");

	for (int i = 0; i < 4; i++)
		CHECK(pthread_create(&threads[i], NULL, caller, (void *)(long)getpid()) == 0);
	for (int i = 0; i < 4; i++)
		CHECK(pthread_join(threads[i], NULL) == 0);
	CHECK(thread_bad == 0);
	printf("threads: done\n");

	memset(&act, 0, sizeof act);
	act.handler = (unsigned long)handler;
	CHECK(raw(SYS_rt_sigaction, SIGUSR1, (long)&act, 0, 8, 0, 0) == 0);
	CHECK(raw(SYS_kill, getpid(), SIGUSR1, 0, 0, 0, 0) == 0);
	CHECK(handled == SIGUSR1);
	act.flags = SA_RESTORER;
	act.restorer = (unsigned long)own_restorer;
	CHECK(raw(SYS_rt_sigaction, SIGUSR2, (long)&act, 0, 8, 0, 0) == 0);
	CHECK(raw(SYS_kill, getpid(), SIGUSR2, 0, 0, 0, 0) == 0);
	CHECK(handled == SIGUSR1 + SIGUSR2);
	CHECK(regs_kept(SYS_getpid) == 0);
	printf("signals: done\n");

	CHECK(raw(SYS_clone3, 0, 0, 0, 0, 0, 0) == -ENOSYS);
	CHECK(raw(SYS_io_uring_setup, 8, 0, 0, 0, 0, 0) == -ENOSYS);
	printf("refused: done\n");

	snprintf(path, sizeof path, "%s/libt_linuxlib.so", test_dir);
	lib = dlopen(path, RTLD_NOW);
	if (!lib) printf("dlopen: %s\n", dlerror());
	CHECK(lib != NULL);
	if (lib) {
		long (*lib_getpid)(void) = (long (*)(void))dlsym(lib, "linuxlib_getpid");
		CHECK(lib_getpid != NULL && lib_getpid() == getpid());
	}
	printf("library: done\n");

	test_end("t_linuxsvc");
	raw(SYS_exit_group, failures != 0, 0, 0, 0, 0, 0);
	return 99;
}
