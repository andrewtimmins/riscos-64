/* musl's src/thread/pthread_getattr_np.c for RiscOS-64, with one change,
 * marked: the first thread's stack.  musl finds it from where the kernel
 * put the auxiliary vector, at its top, and sizes it by asking mremap,
 * page by page, whether the pages below are mapped; there is no mremap
 * here (ENOSYS), so it came back as one page, and anything that sizes
 * itself by the stack failed at once (Python 3.15: "Unrecoverable stack
 * overflow (used 3 kB)", 19/11/2026).  Here the first thread's stack is
 * what RiscOS-64 gives it: from the top of application space (OS_GetEnv's
 * R1, under which the kernel puts the auxiliary vector, Kernel c.elf)
 * down MAIN_STACK bytes, the room CLib's application space heap leaves
 * it (riscos64 c.appspace, STACK_ROOM). */
#define _GNU_SOURCE
#include "pthread_impl.h"
#include "libc.h"
#include "../../riscos/riscos.h"

#define MAIN_STACK (1ul << 20)        /* c.appspace's STACK_ROOM */

int pthread_getattr_np(pthread_t t, pthread_attr_t *a)
{
	*a = (pthread_attr_t){0};
	a->_a_detach = t->detach_state>=DT_DETACHED;
	a->_a_guardsize = t->guard_size;
	if (t->stack) {
		a->_a_stackaddr = (uintptr_t)t->stack;
		a->_a_stacksize = t->stack_size;
	} else {
		/* RiscOS-64: the top of application space and the room below it. */
		long r[10];
		uintptr_t top;
		__riscos_regs(r);
		if (__riscos_call(OS_GetEnv, r) >= 0)
			top = (uintptr_t)r[1];
		else
			top = ((uintptr_t)libc.auxv + PAGE_SIZE - 1) & -(uintptr_t)PAGE_SIZE;
		a->_a_stackaddr = top;
		a->_a_stacksize = MAIN_STACK;
	}
	return 0;
}
