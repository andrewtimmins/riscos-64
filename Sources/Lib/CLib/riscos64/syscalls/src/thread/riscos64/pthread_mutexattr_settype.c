/* musl's src/thread/pthread_mutexattr_settype.c for RiscOS-64, with one
 * change, marked: glibc's PTHREAD_MUTEX_ADAPTIVE_NP (3, a normal mutex
 * that spins a little before sleeping) is taken as a normal mutex rather
 * than refused.  Debian's Firefox asks for it for every mutex it makes
 * (mozglue's MutexImpl) and stops on EINVAL. */
#include "pthread_impl.h"

int pthread_mutexattr_settype(pthread_mutexattr_t *a, int type)
{
	/* RiscOS-64: adaptive is normal here. */
	if (type == 3) type = PTHREAD_MUTEX_NORMAL;
	if ((unsigned)type > 2) return EINVAL;
	a->__attr = (a->__attr & ~3) | type;
	return 0;
}
