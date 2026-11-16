/* musl's src/thread/pthread_cancel.c for RiscOS-64, with four changes,
 * marked: a cancellation point's call notes its thread's cancel flag for
 * the system-call layer, whose SWIs then go through __riscos_swi_cp; and
 * the handler treats that SWI's window as AArch64's __cp_begin to
 * __cp_end, since the SVC a call waits in is there and not in
 * __syscall_cp_asm, sending it to that window's own __riscos_cp_cancel;
 * and __cancel forgets that note. */

#define _GNU_SOURCE
#include <string.h>
#include "pthread_impl.h"
#include "syscall.h"
#include "../../riscos/riscos.h"
#include "../../riscos/sys_pthread.h"

hidden long __cancel(), __syscall_cp_asm(), __syscall_cp_c();

long __cancel()
{
	pthread_t self = __pthread_self();
	/* RiscOS-64: no longer in the cancellation point, whose
	 * __syscall_cp_c will not get back to say so; otherwise every SWI
	 * pthread_exit makes would find the flag set and come here again. */
	*__riscos_cp_slot() = 0;
	if (self->canceldisable == PTHREAD_CANCEL_ENABLE || self->cancelasync)
		pthread_exit(PTHREAD_CANCELED);
	self->canceldisable = PTHREAD_CANCEL_DISABLE;
	return -ECANCELED;
}

long __syscall_cp_asm(volatile void *, syscall_arg_t,
                      syscall_arg_t, syscall_arg_t, syscall_arg_t,
                      syscall_arg_t, syscall_arg_t, syscall_arg_t);

long __syscall_cp_c(syscall_arg_t nr,
                    syscall_arg_t u, syscall_arg_t v, syscall_arg_t w,
                    syscall_arg_t x, syscall_arg_t y, syscall_arg_t z)
{
	pthread_t self;
	long r;
	int st;

	if ((st=(self=__pthread_self())->canceldisable)
	    && (st==PTHREAD_CANCEL_DISABLE || nr==SYS_close))
		return __syscall(nr, u, v, w, x, y, z);

	/* RiscOS-64: the layer's SWIs in this call check the flag. */
	{
		volatile int **slot = __riscos_cp_slot(), *was = *slot;
		*slot = &self->cancel;
		r = __syscall_cp_asm(&self->cancel, nr, u, v, w, x, y, z);
		*slot = was;
	}
	if (r==-EINTR && nr!=SYS_close && self->cancel &&
	    self->canceldisable != PTHREAD_CANCEL_DISABLE)
		r = __cancel();
	return r;
}

static void _sigaddset(sigset_t *set, int sig)
{
	unsigned s = sig-1;
	set->__bits[s/8/sizeof *set->__bits] |= 1UL<<(s&8*sizeof *set->__bits-1);
}

extern hidden const char __cp_begin[1], __cp_end[1], __cp_cancel[1];
extern hidden const char __riscos_cp_begin[1], __riscos_cp_end[1],   /* RiscOS-64 */
                         __riscos_cp_cancel[1];

static void cancel_handler(int sig, siginfo_t *si, void *ctx)
{
	pthread_t self = __pthread_self();
	ucontext_t *uc = ctx;
	uintptr_t pc = uc->uc_mcontext.MC_PC;

	a_barrier();
	if (!self->cancel || self->canceldisable == PTHREAD_CANCEL_DISABLE) return;

	_sigaddset(&uc->uc_sigmask, SIGCANCEL);

	if (self->cancelasync) {
		pthread_sigmask(SIG_SETMASK, &uc->uc_sigmask, 0);
		__cancel();
	}

	/* RiscOS-64: the SWI's window has its own way out, which gives
	 * __cancel's -ECANCELED back through __riscos_call (swi_cp.s). */
	if (pc >= (uintptr_t)__riscos_cp_begin && pc < (uintptr_t)__riscos_cp_end) {
		uc->uc_mcontext.MC_PC = (uintptr_t)__riscos_cp_cancel;
		return;
	}
	if (pc >= (uintptr_t)__cp_begin && pc < (uintptr_t)__cp_end) {
		uc->uc_mcontext.MC_PC = (uintptr_t)__cp_cancel;
#ifdef CANCEL_GOT
		uc->uc_mcontext.MC_GOT = CANCEL_GOT;
#endif
		return;
	}

	__syscall(SYS_tkill, self->tid, SIGCANCEL);
}

void __testcancel()
{
	pthread_t self = __pthread_self();
	if (self->cancel && !self->canceldisable)
		__cancel();
}

static void init_cancellation()
{
	struct sigaction sa = {
		.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK,
		.sa_sigaction = cancel_handler
	};
	memset(&sa.sa_mask, -1, _NSIG/8);
	__libc_sigaction(SIGCANCEL, &sa, 0);
}

int pthread_cancel(pthread_t t)
{
	static int init;
	/* RiscOS-64: a thread that has gone (its block unmapped,
	 * ../../riscos/sys_pthread.c) is ESRCH. */
	if (__riscos_unmapped(t, sizeof *t)) return ESRCH;
	if (!init) {
		init_cancellation();
		init = 1;
	}
	a_store(&t->cancel, 1);
	if (t == pthread_self()) {
		if (t->canceldisable == PTHREAD_CANCEL_ENABLE && t->cancelasync)
			pthread_exit(PTHREAD_CANCELED);
		return 0;
	}
	return pthread_kill(t, SIGCANCEL);
}
