/* Host stand-in (hostadfs/mt): C11's mutex over pthreads. */
#ifndef __threads_h
#define __threads_h
#include <pthread.h>
typedef pthread_mutex_t mtx_t;
static inline int mtx_lock(mtx_t *m) { return pthread_mutex_lock(m); }
static inline int mtx_unlock(mtx_t *m) { return pthread_mutex_unlock(m); }
#endif
