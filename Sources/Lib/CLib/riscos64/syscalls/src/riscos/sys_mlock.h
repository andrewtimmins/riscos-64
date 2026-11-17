/* mlock and the rest (sys_mlock.c), for sys_memory.c. */

#ifndef SYS_MLOCK_H
#define SYS_MLOCK_H

#include <features.h>

/* SYS_mlock, SYS_mlock2, SYS_munlock, SYS_mlockall and SYS_munlockall. */
hidden long __riscos_sys_mlock(long n, long a, long b, long c);

/* Whether any page from at for length bytes is locked: msync's
 * MS_INVALIDATE is EBUSY for one that is. */
hidden int __riscos_mlocked(unsigned long at, unsigned long length);

/* mmap: -EAGAIN if a mapping of length bytes that will be locked
 * (MAP_LOCKED in flags, or MCL_FUTURE set) would take a task that is not
 * root past its RLIMIT_MEMLOCK, as Linux's mlock_future_ok; else 0. */
hidden long __riscos_mlock_map(unsigned long length, long flags);

#endif
