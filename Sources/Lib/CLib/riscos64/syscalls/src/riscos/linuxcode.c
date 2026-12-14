/* Linux code inside a native task (Doc.Plans.LinuxBinaries 7.3): libc.so
 * as the system call dispatcher for Linux-built code it loaded.
 *
 * A program or library built for Linux (Bun, Claude Code's native binary,
 * built on Alpine; Debian's libraries in glibc mode) may make Linux system
 * calls itself, SVC #0 with the number in X8, as well as calling the C
 * library.  The loader (ldso/dynlink.c, register_linux_code) gives the
 * text of each such object to the kernel with OS_Subsystem 5 AddCode,
 * naming the subsystem "Linux" (LinuxSubsystem), and an SVC #0 from that
 * text then goes to the module instead of being taken as a SWI.  The
 * module saves the program's registers below its SP and sends the call
 * here, at EL0, on the calling thread (__riscos_linux_dispatch,
 * s.linuxdispatch), answered by the same translation the library's
 * own calls use, __riscos_syscall; then OS_Subsystem 7 Resume carries the
 * program on with every register as it was but X0, the answer.  So a raw
 * read and a read through the library are one call, with one answer.
 *
 * This is what LinuxSubsystem's helper does for a static Linux program
 * (Sources.Linux.LinuxSubsystem helper c.helper), but with nothing in
 * front of CLib's code: here the program is a musl or glibc-mode program
 * on this very library, its TLS is the library's, and its threads are the
 * library's threads, so every call CLib answers is answered as for our
 * own programs.  Only a handler given by rt_sigaction without a restorer
 * is given the library's (Linux code that brings its own restorer, as
 * Zig's does, keeps it: its rt_sigreturn comes to the module, which sends
 * it to __restore_rt). */

#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/utsname.h>
#include "syscall.h"
#include "riscos.h"

/* OS_Subsystem (&8F, Kernel SWIs) and LinuxSubsystem's SWIs (&81F80). */
#define OS_Subsystem_No            0x8Ful
#define LinuxSubsystem_Attach      0x81F80ul
#define LinuxSubsystem_Unanswered  0x81F82ul

#define SA_RESTORER 0x04000000ul

hidden void __riscos_linux_dispatch(void);
hidden void __restore_rt(void);

/* What LinuxSubsystem reads of a dispatcher (its c.module, helper_table_t):
 * version 2 is a native task's libc.so, 1 the static programs' helper. */
#define LINUX_TABLE_MAGIC 0x504C484Cu        /* "LHLP" */
static struct {
	uint32_t magic, version;
	uint64_t dispatch, restorer, base, end;
} table;

static long handle = -1;                     /* -1: not looked for; 0: none */
static int attached;

/* The subsystem "Linux", if LinuxSubsystem is loaded: its handle, or 0. */
static long linux_handle(void)
{
	long r[10], after = 0;

	if (handle >= 0) return handle;
	handle = 0;
	for (;;) {
		memset(r, 0, sizeof r);
		r[0] = 2;                           /* Enumerate */
		r[1] = after;
		if ((__riscos_swi(OS_Subsystem_No | XOS_Bit, r) & RISCOS_V) || r[0] == 0)
			break;
		after = r[0];
		if (r[1] && !strcmp((const char *)r[1], "Linux")) {
			handle = after;
			break;
		}
	}
	return handle;
}

/* Gives [start, end) to the kernel as Linux code, and the first time,
 * this library to LinuxSubsystem as the task's dispatcher.  0, or -1 if
 * there is no Linux subsystem (the code's system calls then stay SWIs,
 * as before) or the kernel refused. */
hidden int __riscos_linux_add_code(uintptr_t start, uintptr_t end)
{
	long r[10] = { 0 };

	if (linux_handle() == 0) return -1;
	r[0] = 5;                                   /* AddCode */
	r[1] = (long)start;
	r[2] = (long)end;
	r[3] = handle;
	if (__riscos_swi(OS_Subsystem_No | XOS_Bit, r) & RISCOS_V) return -1;
	if (!attached) {
		extern const char __ehdr_start[] __attribute__((visibility("hidden")));
		table.magic = LINUX_TABLE_MAGIC;
		table.version = 2;
		table.dispatch = (uintptr_t)__riscos_linux_dispatch;
		table.restorer = (uintptr_t)__restore_rt;
		table.base = (uintptr_t)__ehdr_start;
		table.end = 0;
		memset(r, 0, sizeof r);
		r[0] = (long)&table;
		if (__riscos_swi(LinuxSubsystem_Attach | XOS_Bit, r) & RISCOS_V) return -1;
		attached = 1;
	}
	return 0;
}

/* Takes a range back (a library unmapped). */
hidden void __riscos_linux_remove_code(uintptr_t start)
{
	long r[10] = { 0 };

	if (handle <= 0) return;
	r[0] = 6;                                   /* RemoveCode */
	r[1] = (long)start;
	(void)__riscos_swi(OS_Subsystem_No | XOS_Bit, r);
}

/* Linux's struct k_sigaction for rt_sigaction. */
struct ksigaction {
	unsigned long handler, flags, restorer, mask;
};

/* One call, from the block LinuxSubsystem saved: X0 to X30, SP, PC,
 * PSTATE.  X0 is given the answer; nothing else changes. */
hidden void __riscos_linux_syscall(uint64_t *b);
hidden void __riscos_linux_syscall(uint64_t *b)
{
	long n = (long)b[8], a = (long)b[0], c1 = (long)b[1], c2 = (long)b[2],
	     c3 = (long)b[3], c4 = (long)b[4], c5 = (long)b[5], r;

	switch (n) {
	case SYS_rt_sigaction: {
		const struct ksigaction *given = (const void *)c1;
		struct ksigaction mine;
		if (given && given->handler > 1 && !(given->flags & SA_RESTORER)) {
			mine = *given;
			mine.flags |= SA_RESTORER;
			mine.restorer = (uintptr_t)__restore_rt;
			c1 = (long)&mine;
		}
		r = __riscos_syscall(n, a, c1, c2, c3, 0, 0);
		break;
	}
	case SYS_uname:                             /* as the helper's (sys_system.c) */
		r = __riscos_uname_linux((struct utsname *)a);
		break;
#ifdef SYS_io_uring_setup
	/* io_uring: not here, so its users take their epoll path. */
	case SYS_io_uring_setup: case SYS_io_uring_enter: case SYS_io_uring_register:
		r = -ENOSYS;
		break;
#endif
	default:
		r = __riscos_syscall(n, a, c1, c2, c3, c4, c5);
		break;
	}
	if (r == -ENOSYS) {                         /* counted, and said once a task */
		long q[10] = { 0 };
		q[0] = n;
		(void)__riscos_swi(LinuxSubsystem_Unanswered | XOS_Bit, q);
	}
	b[0] = (uint64_t)r;
}
