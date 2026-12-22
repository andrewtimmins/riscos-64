/* __clone on RiscOS-64: a thread is OS_Thread 0 (Create); anything else
 * is a process, made by OS_Process 11 (Fork).
 *
 * Linux's clone starts the child at the instruction after the SVC on the
 * stack it was given.  OS_Thread starts a thread at an address with one
 * argument and its stack and TLS pointer, so the child starts in child()
 * below, with what it needs on the top of its stack.  Threads are made
 * detached: musl waits for a thread's end through the word the kernel
 * would clear (CLONE_CHILD_CLEARTID), which __riscos_thread_end clears,
 * never through OS_Thread 2 (Join).
 *
 * CLONE_VM | CLONE_VFORK (posix_spawn's, Ladybird's): a process sharing
 * the caller's memory until it execs or ends, the caller waiting until
 * then, as Linux's: OS_Process 11 with R1 bit 0 and the child's stack
 * (vfork_clone.s; Kernel c.fork).  Anything else that is not a thread is
 * a fork, CLONE_VM without CLONE_VFORK included: a process running beside
 * the caller in its memory is not something OS_Process makes. */

#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <stdarg.h>
#include <stdint.h>
#include "pthread_impl.h"
#include "syscall.h"
#include "../../riscos/riscos.h"

struct clone_start {
	int (*func)(void *);
	void *arg;
	volatile int *ptid;      /* CLONE_PARENT_SETTID: the child stores its id too */
	volatile int *ctid;      /* CLONE_CHILD_CLEARTID */
};

/* glibc's flag (sys/single_threaded.h, GLIBC_2.32): non-zero while the
 * process has one thread.  A glibc-built program's inlined libstdc++
 * code (shared_ptr's reference counts) reads it to skip atomics, so it
 * is cleared before the second thread exists, and never set again
 * (Doc.Plans.LinuxBinaries 2.2).  An object, so it is in the dynamic
 * list (riscos64/glibc/dynamic.list): a program's copy relocation must
 * be the one written here. */
char __libc_single_threaded = 1;

static _Noreturn void child(struct clone_start *s)
{
	struct clone_start c = *s;

	if (c.ptid) *c.ptid = (int)__riscos_tid();
	*__riscos_cleartid() = c.ctid;
	*__riscos_cp_slot() = 0;           /* its descriptor may be on a stack it was given */
	{
		long value = c.func(c.arg);
		__riscos_thread_end(*__riscos_cleartid(), value);
	}
}

hidden long __riscos_vfork_clone(int (*func)(void *), void *arg, void *stack);

/* A clone child's end, with what its function returned (vfork_clone.s). */
hidden _Noreturn void __riscos_clone_exit(int status)
{
	for (;;) __syscall(SYS_exit_group, status);
}

hidden int __clone(int (*func)(void *), void *stack, int flags, void *arg, ...)
{
	va_list ap;
	volatile int *ptid, *ctid;
	void *tls;
	long r[10], e;

	va_start(ap, arg);
	ptid = va_arg(ap, volatile int *);
	tls = va_arg(ap, void *);
	ctid = va_arg(ap, volatile int *);
	va_end(ap);

	if (flags & CLONE_THREAD) {
		uintptr_t top = (uintptr_t)stack & -(uintptr_t)16;
		struct clone_start *s = (void *)((top - sizeof *s) & -(uintptr_t)16);

		if (!(flags & CLONE_VM)) return -EINVAL;
		__libc_single_threaded = 0;
		s->func = func;
		s->arg = arg;
		s->ptid = (flags & CLONE_PARENT_SETTID) ? ptid : 0;
		s->ctid = (flags & CLONE_CHILD_CLEARTID) ? ctid : 0;
		__riscos_regs(r);
		r[0] = 0;                               /* OS_Thread 0: Create */
		r[1] = (long)child;
		r[2] = (long)s;
		r[3] = (long)s;                         /* the stack starts below the block */
		r[4] = (flags & CLONE_SETTLS) ? (long)tls : 0;
		r[5] = 1;                               /* detached */
		r[6] = -1;                              /* the caller's priority */
		r[7] = -1;                              /* any CPU */
		if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
		if (flags & CLONE_PARENT_SETTID) *ptid = (int)r[0];
		return (int)r[0];
	}

	if ((flags & (CLONE_VM | CLONE_VFORK)) == (CLONE_VM | CLONE_VFORK)) {
		if (!stack) return -EINVAL;
		return (int)__riscos_vfork_clone(func, arg,
		                                 (void *)((uintptr_t)stack & -(uintptr_t)16));
	}
	__riscos_regs(r);
	r[0] = 11;                                      /* OS_Process 11: Fork */
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	if (r[0] == 0)
		__syscall(SYS_exit_group, func(arg));
	return (int)r[0];
}
