/* Locking memory: mlock, mlock2, munlock, mlockall and munlockall.
 *
 * Nothing a task has is ever paged out (Doc.Interface.Programs,
 * "Memory"), so every page is resident already and stays so: what is
 * left to do is what POSIX makes visible.  A range must be mapped
 * (ENOMEM if any of it is not: OS_VM's Query in the private range, and
 * application space from &8000 to the task's limit), flags are checked,
 * and the locked ranges are kept, so that msync's MS_INVALIDATE is EBUSY
 * on them (POSIX: "Memory Locking", msync).  They are the task's own:
 * kept with the task's id, a Fork's child, which POSIX says does not
 * inherit them, finds them not its own and starts with none. */

#define _GNU_SOURCE
#include <errno.h>
#include <unistd.h>
#include <sys/mman.h>
#include "syscall.h"
#include "lock.h"
#include "riscos.h"
#include "sys_mlock.h"

#define PAGE      4096ul
#define VM_BASE   (1ul << 32)              /* the private range (OS_VM) */
#define VM_END    (1ul << 47)
#define APP_BASE  0x8000ul
#define MAX_RUNS  128

enum { VM_QUERY = 5 };

static volatile int lock[1];
static struct {
	pid_t pid;                             /* whose these are; another's are none */
	int future;                            /* MCL_FUTURE: every mapping is locked */
	unsigned count;
	struct { unsigned long base, end; } run[MAX_RUNS];
} locked;

static long query(unsigned long at, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = VM_QUERY; r[1] = (long)at;
	if ((e = __riscos_call(OS_VM, r)) < 0) return e;
	for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

/* The top of application space: OS_GetEnv's R1. */
static unsigned long app_limit(void)
{
	long r[10];
	__riscos_regs(r);
	if (__riscos_call(OS_GetEnv, r) < 0) return APP_BASE;
	return (unsigned long)r[1];
}

/* Whether every page from at to end is mapped: 0 or -ENOMEM. */
static long mapped(unsigned long at, unsigned long end)
{
	unsigned long limit = app_limit();
	long q[10], e;

	while (at < end) {
		if (at >= APP_BASE && at < limit) {
			at = limit;
			continue;
		}
		if (at < VM_BASE || at >= VM_END) return -ENOMEM;
		if ((e = query(at, q)) < 0) return e;
		if (q[0] == 0 || (unsigned long)q[2] + (unsigned long)q[3] <= at) return -ENOMEM;
		at = (unsigned long)q[2] + (unsigned long)q[3];
	}
	return 0;
}

/* Under the lock: forget another task's ranges (a Fork's parent's). */
static void own(void)
{
	pid_t me = getpid();
	if (locked.pid != me) {
		locked.pid = me;
		locked.future = 0;
		locked.count = 0;
	}
}

/* Under the lock: base to end is no longer locked. */
static void remove_run(unsigned long base, unsigned long end)
{
	for (unsigned i = 0; i < locked.count; i++) {
		unsigned long b = locked.run[i].base, e = locked.run[i].end;
		if (e <= base || b >= end) continue;
		if (b < base && e > end && locked.count < MAX_RUNS) {   /* split it */
			locked.run[locked.count].base = end;
			locked.run[locked.count].end = e;
			locked.count++;
			locked.run[i].end = base;
		} else if (b < base) {
			locked.run[i].end = base;
		} else if (e > end) {
			locked.run[i].base = end;
		} else {
			locked.run[i] = locked.run[--locked.count];
			i--;
		}
	}
}

/* Under the lock: base to end is locked; -ENOMEM if there is no room to
 * say so. */
static long add_run(unsigned long base, unsigned long end)
{
	remove_run(base, end);
	for (unsigned i = 0; i < locked.count; i++) {
		if (locked.run[i].end == base) { locked.run[i].end = end; return 0; }
		if (locked.run[i].base == end) { locked.run[i].base = base; return 0; }
	}
	if (locked.count == MAX_RUNS) return -ENOMEM;
	locked.run[locked.count].base = base;
	locked.run[locked.count].end = end;
	locked.count++;
	return 0;
}

/* Under the lock: everything mapped now (MCL_CURRENT). */
static long add_all(void)
{
	unsigned long at = VM_BASE, limit = app_limit();
	long q[10], e;

	if (limit > APP_BASE && (e = add_run(APP_BASE, limit)) < 0) return e;
	while (at < VM_END) {
		unsigned long end;
		if ((e = query(at, q)) < 0) return e;
		end = (unsigned long)q[2] + (unsigned long)q[3];
		if (end <= at) break;
		if (q[0] != 0 && (e = add_run(at, end)) < 0) return e;
		at = end;
	}
	return 0;
}

hidden int __riscos_mlocked(unsigned long at, unsigned long length)
{
	unsigned long end = at + length;
	int found = 0;

	LOCK(lock);
	own();
	if (locked.future) found = 1;
	for (unsigned i = 0; i < locked.count && !found; i++)
		found = locked.run[i].base < end && locked.run[i].end > at;
	UNLOCK(lock);
	return found;
}

hidden long __riscos_sys_mlock(long n, long a, long b, long c)
{
	unsigned long base = (unsigned long)a & ~(PAGE - 1), end;
	long e = 0;

	switch (n) {
	case SYS_mlock:
	case SYS_mlock2:
	case SYS_munlock:
		if (n == SYS_mlock2 && (c & ~MLOCK_ONFAULT)) return -EINVAL;
		end = (unsigned long)a + (unsigned long)b;
		if (end < (unsigned long)a) return -ENOMEM;
		end = (end + PAGE - 1) & ~(PAGE - 1);
		if (end == base) return 0;
		if ((e = mapped(base, end)) < 0) return e;
		LOCK(lock);
		own();
		if (n == SYS_munlock) remove_run(base, end);
		else e = add_run(base, end);
		UNLOCK(lock);
		return e;
	case SYS_mlockall:
		/* MCL_ONFAULT only with one of the others, as Linux has it. */
		if (a == 0 || (a & ~(MCL_CURRENT | MCL_FUTURE | MCL_ONFAULT)) ||
		    !(a & (MCL_CURRENT | MCL_FUTURE)))
			return -EINVAL;
		LOCK(lock);
		own();
		if (a & MCL_CURRENT) e = add_all();
		if (a & MCL_FUTURE) locked.future = 1;
		UNLOCK(lock);
		return e;
	case SYS_munlockall:
		LOCK(lock);
		own();
		locked.future = 0;
		locked.count = 0;
		UNLOCK(lock);
		return 0;
	default:
		return -ENOSYS;
	}
}
