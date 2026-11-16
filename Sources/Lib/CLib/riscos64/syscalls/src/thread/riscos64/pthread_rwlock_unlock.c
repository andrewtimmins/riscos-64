/* musl's src/thread/pthread_rwlock_unlock.c for RiscOS-64, with one
 * change, marked: the writer's id (pthread_rwlock_trywrlock.c) goes as
 * the write lock is let go. */

#include "pthread_impl.h"

int __pthread_rwlock_unlock(pthread_rwlock_t *rw)
{
	int val, cnt, waiters, new, priv = rw->_rw_shared^128;

	/* RiscOS-64: no writer once this is done; only the writer unlocks a
	 * write lock, so nothing else can have set it meanwhile. */
	if ((rw->_rw_lock & 0x7fffffff) == 0x7fffffff) rw->__u.__vi[4] = 0;
	do {
		val = rw->_rw_lock;
		cnt = val & 0x7fffffff;
		waiters = rw->_rw_waiters;
		new = (cnt == 0x7fffffff || cnt == 1) ? 0 : val-1;
	} while (a_cas(&rw->_rw_lock, val, new) != val);

	if (!new && (waiters || val<0))
		__wake(&rw->_rw_lock, cnt, priv);

	return 0;
}

weak_alias(__pthread_rwlock_unlock, pthread_rwlock_unlock);
