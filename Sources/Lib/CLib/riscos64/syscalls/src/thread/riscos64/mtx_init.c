/* musl's src/thread/mtx_init.c for RiscOS-64, with one change, marked: the
 * object is cleared only as far as musl's own size for it.  CLib's types
 * take glibc's AArch64 sizes (include/alltypes.h.in), which are larger
 * than musl's, and a musl-built Linux program (Bun, Claude Code's native
 * binary) gives musl's: clearing the whole of ours wrote past its object
 * (pthread_getattr_np's 64 bytes into a 56-byte pthread_attr_t on Bun's
 * stack ended in __stack_chk_fail, 24/11/2026).  Every field CLib keeps
 * lies inside musl's size (internal/pthread_impl.h, MUSL_SIZE_*). */
#include <string.h>
#include "pthread_impl.h"
#include <threads.h>

int mtx_init(mtx_t *m, int type)
{
	memset(m, 0, MUSL_SIZE_MUTEX);	/* RiscOS-64 */
	m->_m_type = ((type&mtx_recursive) ? PTHREAD_MUTEX_RECURSIVE : PTHREAD_MUTEX_NORMAL);
	return thrd_success;
}
