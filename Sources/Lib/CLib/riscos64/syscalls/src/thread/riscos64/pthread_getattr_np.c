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
 * it (riscos64 c.appspace, STACK_ROOM).  And the attribute is cleared only
 * as far as musl's size for it, as pthread_attr_init.c says.
 *
 * A task linked over the 32-bit area has its stack at the top of its upper
 * range instead, with that whole range its own below it and no heap there
 * (Kernel h.process, c.elf): its stack is UPPER_STACK, the 8 MB a Linux
 * main thread has, as far as the program's end allows.  Reported as 1 MB,
 * LibJS (Ladybird's render process, 115 MB linked from &8000) refused
 * every event, timer and promise callback ("Call stack size limit
 * exceeded"), 22/12/2026; recursion 8 MB deep there was measured to work. */
#define _GNU_SOURCE
#include <elf.h>
#include <string.h>
#include "pthread_impl.h"
#include "libc.h"
#include "../../riscos/riscos.h"

#define MAIN_STACK (1ul << 20)        /* c.appspace's STACK_ROOM */
#define UPPER_STACK (8ul << 20)       /* at the top of the upper range */

extern char _end[] __attribute__((visibility("hidden")));   /* the program's end (riscos64.ld) */

int pthread_getattr_np(pthread_t t, pthread_attr_t *a)
{
	memset(a, 0, MUSL_SIZE_ATTR);	/* RiscOS-64: musl's size (pthread_attr_init.c) */
	a->_a_detach = t->detach_state>=DT_DETACHED;
	a->_a_guardsize = t->guard_size;
	if (t->stack) {
		a->_a_stackaddr = (uintptr_t)t->stack;
		a->_a_stacksize = t->stack_size;
	} else {
		/* RiscOS-64: the top of application space and the room below it;
		 * but where the auxiliary vector is not there, the stack is
		 * elsewhere (a task linked over the 32-bit area has it at the top
		 * of its upper range, Kernel c.elf; Bun's JSC took &2000000 as its
		 * stack's top and cleared its own code, 24/11/2026), and the top
		 * is the page above the vector and what the kernel put above it
		 * (the program's name and AT_RANDOM's bytes). */
		long r[10];
		uintptr_t top, at = (uintptr_t)libc.auxv;
		size_t size = MAIN_STACK;
		__riscos_regs(r);
		if (__riscos_call(OS_GetEnv, r) >= 0 && at < (uintptr_t)r[1]
		    && at >= (uintptr_t)r[1] - MAIN_STACK)
			top = (uintptr_t)r[1];
		else {
			for (size_t *v = libc.auxv; v && v[0]; v += 2) {
				uintptr_t end = 0;
				if (v[0] == AT_EXECFN && v[1]) end = v[1] + strlen((char *)v[1]) + 1;
				if (v[0] == AT_RANDOM && v[1]) end = v[1] + 16;
				if (end > at) at = end;
			}
			top = (at + PAGE_SIZE - 1) & -(uintptr_t)PAGE_SIZE;
			size = UPPER_STACK;
			if (top - size < (uintptr_t)_end) size = MAIN_STACK;
		}
		a->_a_stackaddr = top;
		a->_a_stacksize = size;
	}
	return 0;
}
