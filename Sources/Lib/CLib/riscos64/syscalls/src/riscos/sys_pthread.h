/* Whether a pthread_t still names a thread (sys_pthread.c), for the
 * pthread_* calls POSIX lets fail with ESRCH. */

#ifndef SYS_PTHREAD_H
#define SYS_PTHREAD_H

#include <features.h>
#include <stddef.h>

/* Non-zero if the size bytes at p are not mapped: the thread whose
 * control block that was has ended and been joined (or was detached),
 * and its stack and block given back. */
hidden int __riscos_unmapped(const void *p, size_t size);

#endif
