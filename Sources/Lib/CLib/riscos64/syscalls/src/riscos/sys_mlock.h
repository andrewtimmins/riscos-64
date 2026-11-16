/* mlock and the rest (sys_mlock.c), for sys_memory.c. */

#ifndef SYS_MLOCK_H
#define SYS_MLOCK_H

#include <features.h>

/* SYS_mlock, SYS_mlock2, SYS_munlock, SYS_mlockall and SYS_munlockall. */
hidden long __riscos_sys_mlock(long n, long a, long b, long c);

/* Whether any page from at for length bytes is locked: msync's
 * MS_INVALIDATE is EBUSY for one that is. */
hidden int __riscos_mlocked(unsigned long at, unsigned long length);

#endif
