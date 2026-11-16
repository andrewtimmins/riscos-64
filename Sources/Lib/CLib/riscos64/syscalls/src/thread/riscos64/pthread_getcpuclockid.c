/* musl's src/thread/pthread_getcpuclockid.c for RiscOS-64, with one
 * change, marked: a thread that has gone (sys_pthread.c) is ESRCH. */

#include "pthread_impl.h"
#include "../../riscos/sys_pthread.h"

int pthread_getcpuclockid(pthread_t t, clockid_t *clockid)
{
	if (__riscos_unmapped(t, sizeof *t) || !t->tid) return ESRCH;   /* RiscOS-64 */
	*clockid = (-t->tid-1)*8U + 6;
	return 0;
}
