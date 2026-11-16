/* Whether a pthread_t still names a thread.  musl's thread control block
 * is at the top of the thread's own mapping, which goes when the thread
 * is joined, or as a detached thread ends (__unmapself), so a pthread_t
 * whose block is no longer mapped names no thread: ESRCH, where POSIX
 * allows it, rather than a fault reading the block (pthread_join,
 * pthread_detach, pthread_cancel, pthread_getcpuclockid in
 * src/thread/riscos64).  A block that is mapped is taken as it is. */

#include "riscos.h"
#include "sys_pthread.h"

#define VM_BASE (1ul << 32)            /* the private range (OS_VM) */
#define VM_END  (1ul << 47)

enum { VM_QUERY = 5, VM_FREE = 0 };

static int page_free(unsigned long at)
{
	long r[10];
	if (at < VM_BASE) return 0;        /* application space: the first thread's */
	if (at >= VM_END) return 1;
	__riscos_regs(r);
	r[0] = VM_QUERY; r[1] = (long)at;
	if (__riscos_call(OS_VM, r) < 0) return 0;
	return r[0] == VM_FREE;
}

hidden int __riscos_unmapped(const void *p, size_t size)
{
	unsigned long at = (unsigned long)p;
	return p == NULL || page_free(at) || page_free(at + size - 1);
}
