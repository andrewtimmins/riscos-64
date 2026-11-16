/* musl's src/thread/pthread_rwlock_trywrlock.c for RiscOS-64, with one
 * change, marked: the writer's thread id is kept in the lock's fifth word
 * (unused by musl, zeroed by pthread_rwlock_init and the initializer),
 * so that a thread asking again for a lock it holds is told EDEADLK
 * (pthread_rwlock_timedwrlock.c, pthread_rwlock_timedrdlock.c) rather
 * than waiting for ever: POSIX's "may fail". */

#include "pthread_impl.h"

int __pthread_rwlock_trywrlock(pthread_rwlock_t *rw)
{
	if (a_cas(&rw->_rw_lock, 0, 0x7fffffff)) return EBUSY;
	rw->__u.__vi[4] = __pthread_self()->tid;   /* RiscOS-64: the writer */
	return 0;
}

weak_alias(__pthread_rwlock_trywrlock, pthread_rwlock_trywrlock);
