/* __riscos_syscall: musl's Linux system calls, each sent to the family
 * that does it with RiscOS-64's SWIs (ReadMe, "The system calls").  A
 * call no family does answers -ENOSYS, as Linux does for a call it does
 * not have. */

#define _GNU_SOURCE
#include <errno.h>
#include <string.h>
#include <strings.h>
#include "syscall.h"
#include "riscos.h"

static long dispatch(long n, long a, long b, long c, long d, long e, long f);
static long route(long n, long a, long b, long c, long d, long e, long f);

/* RISCOS_STRACE=<fd> in the environment (2 if not a digit): every call,
 * its six arguments and its answer, one line each to that descriptor, as
 * "tid call(a, b, c, d, e, f) = r".  Numbers only (Linux's AArch64 call
 * numbers, hexadecimal arguments, the answer in decimal, -errno on a
 * failure): it is for finding the first call a Linux program does not
 * get what it wants from.  Read from the environment once it is there
 * (the loader's own first calls come before it), with no library call
 * that could make a system call itself. */
extern char **__environ;
static int strace_fd;	/* 0 not looked yet, -1 off, else the descriptor */

/* RISCOS_BIN in the environment (Doc.Interface.Discs, "Keeping removed
 * objects"): 0, off or no, what this program deletes is deleted for good,
 * never kept in the Bin; 1, on or yes, it is always kept, as a person's
 * delete.  Told to the kernel once (OS_Process 26, the task's delete
 * mode), which its children inherit; unset, the Bin's rules decide. */
static void bin_mode(const char *v)
{
	long r[10], mode;
	if (!strcmp(v, "0") || !strcasecmp(v, "off") || !strcasecmp(v, "no")) mode = 1;
	else if (!strcmp(v, "1") || !strcasecmp(v, "on") || !strcasecmp(v, "yes")) mode = 2;
	else return;
	__riscos_regs(r);
	r[0] = 26; r[1] = 1; r[2] = mode;
	(void)__riscos_call(OS_Process, r);
}

static int strace_look(void)
{
	char **e = __environ;
	if (!e) return -1;	/* too early: look again next time */
	strace_fd = -1;
	for (char **b = e; *b; b++)
		if (!strncmp(*b, "RISCOS_BIN=", 11)) bin_mode(*b + 11);
	for (; *e; e++) {
		const char *v = *e, *k = "RISCOS_STRACE=";
		while (*k && *v == *k) v++, k++;
		if (*k) continue;
		strace_fd = (*v >= '0' && *v <= '9') ? *v - '0' : 2;
		if (*v >= '0' && *v <= '9' && v[1] >= '0' && v[1] <= '9')
			strace_fd = strace_fd * 10 + (v[1] - '0');
		if (strace_fd == 0) strace_fd = -1;
	}
	return strace_fd;
}

static char *strace_dec(char *p, long v)
{
	char t[24]; int i = 0;
	unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v;
	if (v < 0) *p++ = '-';
	do t[i++] = '0' + u % 10; while (u /= 10);
	while (i) *p++ = t[--i];
	return p;
}

static char *strace_hex(char *p, unsigned long u)
{
	int i = 60;
	while (i && !(u >> i)) i -= 4;
	for (; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(u >> i) & 15];
	return p;
}

/* With the trace on, the program's SIGSEGV handler is wrapped: it first says
 * the registers and fault address of the interrupted code, in the trace
 * ("segv fault=... pc=... sp=... x0=... x30=..."), then runs the handler
 * the program asked for.  A crash that is a signal the runtime takes itself
 * (.NET's) leaves nothing else to find x0..x30 by. */
static void (*segv_orig)(int, void *, void *);
static unsigned long segv_flags;

static void segv_wrap(int sig, void *info, void *uc)
{
	/* ucontext (Linux AArch64): flags, link, stack_t (24), sigmask (128),
	 * pad to 16, then fault_address, regs[31], sp, pc, pstate. */
	unsigned long *m = (unsigned long *)((char *)uc + 8 + 8 + 24 + 128 + 8 + 8);
	char line[900], *p = line;
	int fd = strace_fd, i;
	const char *t = "segv fault=";
	while (*t) *p++ = *t++;
	p = strace_hex(p, m[0]);
	t = " pc="; while (*t) *p++ = *t++;
	p = strace_hex(p, m[33]);
	t = " sp="; while (*t) *p++ = *t++;
	p = strace_hex(p, m[32]);
	for (i = 0; i < 31; i++) {
		*p++ = ' '; *p++ = 'x'; p = strace_dec(p, i); *p++ = '=';
		p = strace_hex(p, m[1 + i]);
	}
	*p++ = '\n';
	dispatch(SYS_write, fd, (long)line, p - line, 0, 0, 0);
	if (segv_orig && (segv_flags & 4)) segv_orig(sig, info, uc);
	else if (segv_orig) ((void (*)(int))segv_orig)(sig);
}

hidden long __riscos_syscall(long n, long a, long b, long c, long d, long e, long f)
{
	int fd = strace_fd;
	if (fd == 0) fd = strace_look();
	if (fd < 0) return dispatch(n, a, b, c, d, e, f);

	if (n == SYS_rt_sigaction && a == 11 && b) {
		unsigned long *k = (unsigned long *)b, copy[5];
		for (int i = 0; i < 5; i++) copy[i] = k[i];
		if (copy[0] > 1) {
			segv_orig = (void (*)(int, void *, void *))copy[0];
			segv_flags = copy[1];
			copy[0] = (unsigned long)segv_wrap;
			b = (long)copy;
		}
	}
	long v[6] = { a, b, c, d, e, f }, r;
	char line[400], *p = line;
	int exits = n == SYS_exit || n == SYS_exit_group || n == SYS_execve || n == SYS_rt_sigreturn;
	p = strace_dec(p, dispatch(SYS_gettid, 0, 0, 0, 0, 0, 0));
	*p++ = ' ';
	p = strace_dec(p, n);
	*p++ = '(';
	for (int i = 0; i < 6; i++) {
		if (i) *p++ = ',', *p++ = ' ';
		p = strace_hex(p, v[i]);
	}
	*p++ = ')';
	if (exits) {	/* may not come back: say so first */
		*p++ = '\n';
		dispatch(SYS_write, fd, (long)line, p - line, 0, 0, 0);
		return dispatch(n, a, b, c, d, e, f);
	}
	r = dispatch(n, a, b, c, d, e, f);
	*p++ = ' ', *p++ = '=', *p++ = ' ';
	if (r < 0 && r > -4096) p = strace_dec(p, r);
	else *p++ = '0', *p++ = 'x', p = strace_hex(p, r);
	/* What the call named or carried, for the calls that name a file or write
	 * bytes: ' "..."' (up to 100 bytes, non-printing ones as '.'), so that
	 * the trace says which file was not there and what was written. */
	{
		const unsigned char *s = 0; long len = 0;
		switch (n) {
		case SYS_openat: case SYS_faccessat: case SYS_newfstatat: case SYS_readlinkat:
		case SYS_unlinkat: case SYS_mkdirat: case SYS_statx: case SYS_faccessat2:
			s = (const unsigned char *)b; len = -1; break;
		case SYS_execve: s = (const unsigned char *)a; len = -1; break;
		case SYS_connect: s = (const unsigned char *)b + 2; len = -1; break;
		case SYS_write: case SYS_sendto: s = (const unsigned char *)b; len = (n == SYS_sendto || r >= 0) ? c : 0; break;
		}
		if (s && len) {
			int i;
			*p++ = ' '; *p++ = '"';
			for (i = 0; i < 100 && (len < 0 ? s[i] != 0 : i < len); i++)
				*p++ = (s[i] >= 32 && s[i] < 127 && s[i] != '"') ? s[i] : '.';
			*p++ = '"';
		}
	}
	*p++ = '\n';
	dispatch(SYS_write, fd, (long)line, p - line, 0, 0, 0);
	return r;
}

/* A call naming a file by its RISC OS name (sys_names.c,
 * __riscos_os_name), made again with the POSIX names.  Its own frame, so
 * that the buffers are only there for such a call. */
static __attribute__((noinline)) long os_named(long n, long a, long b, long c, long d, long e,
                                               long f)
{
	char from[1024], to[1024];

	b = (long)__riscos_os_name((const char *)b, from, sizeof from);
	if (n == SYS_renameat || n == SYS_renameat2 || n == SYS_linkat)
		d = (long)__riscos_os_name((const char *)d, to, sizeof to);
	return route(n, a, b, c, d, e, f);
}

static long dispatch(long n, long a, long b, long c, long d, long e, long f)
{
	/* The calls that name a file: a RISC OS name is turned first, once
	 * (os_named goes straight to route: a name FileSwitch cannot turn is
	 * given as it was, as a POSIX name). */
	switch (n) {
	case SYS_openat: case SYS_newfstatat: case SYS_statx: case SYS_faccessat:
	case SYS_faccessat2: case SYS_unlinkat: case SYS_mkdirat: case SYS_fchmodat:
	case SYS_fchmodat2: case SYS_utimensat:
		if (__riscos_is_os_name((const char *)b)) return os_named(n, a, b, c, d, e, f);
		break;
	case SYS_renameat: case SYS_renameat2: case SYS_linkat:
		if (__riscos_is_os_name((const char *)b) || __riscos_is_os_name((const char *)d))
			return os_named(n, a, b, c, d, e, f);
		break;
	}
	return route(n, a, b, c, d, e, f);
}

static long route(long n, long a, long b, long c, long d, long e, long f)
{
	switch (n) {
	case SYS_read: case SYS_write: case SYS_readv: case SYS_writev: case SYS_pread64:
	case SYS_pwrite64: case SYS_preadv: case SYS_preadv2: case SYS_pwritev: case SYS_pwritev2:
	case SYS_lseek: case SYS_close: case SYS_dup: case SYS_dup3: case SYS_fcntl:
	case SYS_fstat: case SYS_newfstatat: case SYS_statx: case SYS_statfs: case SYS_fstatfs: case SYS_openat: case SYS_ftruncate: case SYS_truncate: case SYS_fallocate:
	case SYS_fsync: case SYS_fdatasync: case SYS_syncfs: case SYS_sync: case SYS_ioctl:
	case SYS_pipe2: case SYS_faccessat: case SYS_faccessat2: case SYS_fchmodat:
	case SYS_fchmodat2: case SYS_fchownat: case SYS_fchmod: case SYS_fchown:
	case SYS_utimensat: case SYS_umask: case SYS_flock: case SYS_eventfd2: case SYS_timerfd_create:
	case SYS_timerfd_settime: case SYS_timerfd_gettime: case SYS_signalfd4:
	case SYS_fadvise64: case SYS_getxattr: case SYS_lgetxattr: case SYS_fgetxattr:
	case SYS_setxattr: case SYS_lsetxattr: case SYS_fsetxattr: case SYS_listxattr:
	case SYS_llistxattr: case SYS_flistxattr: case SYS_removexattr: case SYS_lremovexattr:
	case SYS_fremovexattr: case SYS_splice: case SYS_tee: case SYS_vmsplice:
	case SYS_inotify_init1: case SYS_inotify_add_watch: case SYS_inotify_rm_watch:
		return __riscos_sys_file(n, a, b, c, d, e, f);
	case SYS_getdents64: case SYS_getcwd: case SYS_chdir: case SYS_fchdir: case SYS_mkdirat:
	case SYS_unlinkat: case SYS_renameat: case SYS_renameat2: case SYS_linkat:
	case SYS_symlinkat: case SYS_readlinkat: case SYS_mknodat: case SYS_chroot:
		return __riscos_sys_dir(n, a, b, c, d, e, f);
	case SYS_mmap: case SYS_munmap: case SYS_mprotect: case SYS_msync: case SYS_madvise:
	case SYS_brk: case SYS_mlock: case SYS_mlock2: case SYS_munlock: case SYS_mlockall:
	case SYS_munlockall: case SYS_memfd_create: case SYS_mremap: case SYS_mincore:
		return __riscos_sys_memory(n, a, b, c, d, e, f);
	case SYS_exit: case SYS_set_tid_address: case SYS_gettid: case SYS_futex:
	case SYS_sched_yield: case SYS_sched_setscheduler: case SYS_sched_setparam:
	case SYS_sched_getscheduler: case SYS_sched_getparam: case SYS_sched_get_priority_max:
	case SYS_sched_get_priority_min: case SYS_sched_getaffinity: case SYS_sched_setaffinity:
	case SYS_getcpu: case SYS_prctl: case SYS_sched_setattr: case SYS_sched_getattr:
	case SYS_set_robust_list: case SYS_get_robust_list: case SYS_membarrier:
		return __riscos_sys_thread(n, a, b, c, d, e, f);
	case SYS_rt_sigaction: case SYS_rt_sigprocmask: case SYS_rt_sigpending:
	case SYS_rt_sigsuspend: case SYS_rt_sigtimedwait: case SYS_sigaltstack:
	case SYS_rt_sigreturn: case SYS_kill: case SYS_tkill: case SYS_tgkill:
	case SYS_rt_sigqueueinfo: case SYS_rt_tgsigqueueinfo: case SYS_pidfd_send_signal:
		return __riscos_sys_signal(n, a, b, c, d, e, f);
	case SYS_clock_gettime: case SYS_clock_getres: case SYS_clock_settime:
	case SYS_settimeofday: case SYS_gettimeofday: case SYS_clock_nanosleep: case SYS_nanosleep:
	case SYS_timer_create: case SYS_timer_settime: case SYS_timer_gettime:
	case SYS_timer_getoverrun: case SYS_timer_delete: case SYS_setitimer: case SYS_getitimer:
	case SYS_times: case SYS_getrusage:
		return __riscos_sys_time(n, a, b, c, d, e, f);
	case SYS_exit_group: case SYS_getpid: case SYS_getppid: case SYS_clone: case SYS_execve:
	case SYS_wait4: case SYS_waitid: case SYS_setpgid: case SYS_getpgid: case SYS_getsid: case SYS_setsid:
	case SYS_pidfd_open: case SYS_pidfd_getfd: case SYS_process_vm_readv: case SYS_process_vm_writev:
		return __riscos_sys_process(n, a, b, c, d, e, f);
	case SYS_socket: case SYS_socketpair: case SYS_bind: case SYS_listen: case SYS_accept:
	case SYS_accept4: case SYS_connect: case SYS_getsockname: case SYS_getpeername:
	case SYS_sendto: case SYS_recvfrom: case SYS_sendmsg: case SYS_recvmsg:
	case SYS_shutdown: case SYS_setsockopt: case SYS_getsockopt: case SYS_recvmmsg: case SYS_sendmmsg:
		return __riscos_sys_socket(n, a, b, c, d, e, f);
	case SYS_mq_open: case SYS_mq_unlink: case SYS_mq_timedsend: case SYS_mq_timedreceive:
	case SYS_mq_notify: case SYS_mq_getsetattr:
		return __riscos_sys_mqueue(n, a, b, c, d, e, f);
	case SYS_ppoll: case SYS_pselect6: case SYS_epoll_create1: case SYS_epoll_ctl:
	case SYS_epoll_pwait: case SYS_epoll_pwait2:
		return __riscos_sys_poll(n, a, b, c, d, e, f);
	case SYS_sysinfo: case SYS_uname: case SYS_getuid: case SYS_geteuid: case SYS_getgid: case SYS_getegid:
	case SYS_getresuid: case SYS_getresgid: case SYS_setuid: case SYS_setgid:
	case SYS_setfsuid: case SYS_setfsgid: case SYS_setreuid: case SYS_setregid:
	case SYS_setresuid: case SYS_setresgid: case SYS_getgroups: case SYS_setgroups:
	case SYS_prlimit64: case SYS_getrlimit: case SYS_setrlimit: case SYS_getrandom:
	case SYS_capget: case SYS_capset: case SYS_personality: case SYS_sethostname:
		return __riscos_sys_system(n, a, b, c, d, e, f);
	case SYS_shmget: case SYS_shmat: case SYS_shmdt: case SYS_shmctl:
		return __riscos_sys_sysvshm(n, a, b, c, d, e, f);
	case SYS_semget: case SYS_semop: case SYS_semtimedop: case SYS_semctl:
	case SYS_msgget: case SYS_msgsnd: case SYS_msgrcv: case SYS_msgctl:
		return __riscos_sys_sysvipc(n, a, b, c, d, e, f);
	case SYS_sendfile: case SYS_copy_file_range:
		return __riscos_sys_copy(n, a, b, c, d, e, f);
	case SYS_close_range: case SYS_openat2: case SYS_execveat:
		return __riscos_sys_more(n, a, b, c, d, e, f);
	case SYS_getpriority: case SYS_setpriority: case SYS_sched_rr_get_interval:
		return __riscos_sys_sched(n, a, b, c, d, e, f);
	default:
		return -ENOSYS;
	}
}
