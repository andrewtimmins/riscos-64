/* musl's src/thread/pthread_attr_init.c for RiscOS-64, with one change, marked: the
 * object is cleared only as far as musl's own size for it.  CLib's types
 * take glibc's AArch64 sizes (include/alltypes.h.in), which are larger
 * than musl's, and a musl-built Linux program (Bun, Claude Code's native
 * binary) gives musl's: clearing the whole of ours wrote past its object
 * (pthread_getattr_np's 64 bytes into a 56-byte pthread_attr_t on Bun's
 * stack ended in __stack_chk_fail, 24/11/2026).  Every field CLib keeps
 * lies inside musl's size (internal/pthread_impl.h, MUSL_SIZE_*). */
#include <string.h>
#include "pthread_impl.h"

int pthread_attr_init(pthread_attr_t *a)
{
	memset(a, 0, MUSL_SIZE_ATTR);	/* RiscOS-64 */
	__acquire_ptc();
	a->_a_stacksize = __default_stacksize;
	a->_a_guardsize = __default_guardsize;
	__release_ptc();
	return 0;
}
