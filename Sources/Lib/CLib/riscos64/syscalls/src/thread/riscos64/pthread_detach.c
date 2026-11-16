/* musl's src/thread/pthread_detach.c for RiscOS-64, with one change,
 * marked: a thread that has gone (sys_pthread.c) is ESRCH and one
 * already detached EINVAL, as POSIX allows, rather than musl's trap. */

#include "pthread_impl.h"
#include "../../riscos/sys_pthread.h"
#include <threads.h>

static int __pthread_detach(pthread_t t)
{
	/* If the cas fails, detach state is either already-detached
	 * or exiting/exited, and pthread_join will trap or cleanup. */
	int was;
	/* RiscOS-64: gone, or detached already. */
	if (__riscos_unmapped(t, sizeof *t)) return ESRCH;
	if ((was = a_cas(&t->detach_state, DT_JOINABLE, DT_DETACHED)) == DT_DETACHED) return EINVAL;
	if (was != DT_JOINABLE) {
		int cs;
		__pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &cs);
		__pthread_join(t, 0);
		__pthread_setcancelstate(cs, 0);
	}
	return 0;
}

weak_alias(__pthread_detach, pthread_detach);
weak_alias(__pthread_detach, thrd_detach);
