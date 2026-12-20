/* Threads: ending one, its id, futexes and scheduling, on OS_Thread and
 * OS_Futex (Doc.Interface.Programs, "Threads", "Synchronisation").
 * Making one is __clone (src/thread/riscos64/clone.c). */

#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/prctl.h>
#include "syscall.h"
#include "futex.h"
#include "pthread_impl.h"
#include "riscos.h"

enum { T_EXIT = 1, T_SELF = 4, T_YIELD = 5, T_SETSCHED = 9, T_READSCHED = 10, T_SETNAME = 11,
       T_TASKSCHED = 13, T_NICE = 14, T_BARRIER = 15 };
enum { F_WAIT = 0, F_WAKE = 1, F_REQUEUE = 2, F_LOCKPI = 3, F_UNLOCKPI = 4, F_ROBUST = 5,
       F_SHARED = 0x100 };
enum { F_WOKEN = 0, F_NOT_EQUAL = 1, F_TIMED_OUT = 2 };

/* The word Linux would clear and wake as each thread ends
 * (set_tid_address, CLONE_CHILD_CLEARTID).  musl hands it the thread
 * list's lock, whose clearing tells a joiner the thread has gone.  In the
 * thread's descriptor (src/internal/pthread_impl.h, RiscOS-64), not
 * __thread: libc.so is the dynamic loader and has no TLS of its own, and
 * a __thread of it read a wrong slot (dlopen's first open faulted on the
 * board, 19/11/2026). */
hidden volatile int **__riscos_cleartid(void)
{
	return &__pthread_self()->riscos_cleartid;
}

hidden int __riscos_tls_ready;

/* The cancel flag of the cancellation point the thread is in, or 0. */
hidden volatile int **__riscos_cp_slot(void)
{
	return &__pthread_self()->riscos_cp_word;
}

static long thread(long reason, long r1, long r2, long r3, long r4, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4;
	if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
	if (out) for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

/* prctl's process controls: OS_Process 27, ProcessControl (Kernel
 * c.prctl; Doc.Interface.Programs): R1 the control, R2 0 read or 1 set,
 * R3 the value -> R0 the value.  The names are OS_Thread 11's. */
enum { PC_PDEATHSIG = 0, PC_NO_NEW_PRIVS = 1, PC_DUMPABLE = 2, PC_SUBREAPER = 3 };

static long proc_control(long which, long set, long value, long *out)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = 27; r[1] = which; r[2] = set; r[3] = value;
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	if (out) *out = r[0];
	return 0;
}

static long prctl_(long op, long b, long c, long d, long e)
{
	long v, err;
	switch (op) {
	case PR_SET_NAME:
		return thread(T_SETNAME, 0, b, 0, 0, NULL);
	case PR_GET_NAME:
		return thread(T_SETNAME, 0, 0, b, 0, NULL);
	case PR_SET_PDEATHSIG:
		if ((unsigned long)b > 64) return -EINVAL;
		return proc_control(PC_PDEATHSIG, 1, b, NULL);
	case PR_GET_PDEATHSIG:
		if ((err = proc_control(PC_PDEATHSIG, 0, 0, &v)) < 0) return err;
		*(int *)b = (int)v;
		return 0;
	case PR_SET_NO_NEW_PRIVS:
		if (b != 1 || c || d || e) return -EINVAL;
		return proc_control(PC_NO_NEW_PRIVS, 1, 1, NULL);
	case PR_GET_NO_NEW_PRIVS:
		if (b || c || d || e) return -EINVAL;
		if ((err = proc_control(PC_NO_NEW_PRIVS, 0, 0, &v)) < 0) return err;
		return v;
	case PR_SET_DUMPABLE:
		if ((unsigned long)b > 1) return -EINVAL;
		return proc_control(PC_DUMPABLE, 1, b, NULL);
	case PR_GET_DUMPABLE:
		if ((err = proc_control(PC_DUMPABLE, 0, 0, &v)) < 0) return err;
		return v;
	case PR_SET_CHILD_SUBREAPER:
		return proc_control(PC_SUBREAPER, 1, b != 0, NULL);
	case PR_GET_CHILD_SUBREAPER:
		if ((err = proc_control(PC_SUBREAPER, 0, 0, &v)) < 0) return err;
		*(int *)b = (int)v;
		return 0;
	default:
		return -EINVAL;
	}
}

/* A thread's scheduling (OS_Thread 10), the thread named as Linux names
 * it.  Linux's process id is the id of the process's first thread, so
 * sched_getaffinity(getpid(), ...) and the like mean that thread; here a
 * task's id is no thread's, and OS_Thread answered NoThread (ESRCH).
 * .NET's runtime makes exactly that call as each thread it creates
 * starts, and gave up starting (0x8007054F) when it failed.  So an id
 * that is no thread of this task but is the task's own is its oldest
 * thread (OS_Thread 13, which says which), and *tid becomes that. */
static long read_sched(long *tid, long out[10])
{
	long e = thread(T_READSCHED, *tid, 0, 0, 0, out), r[10];

	if (e == 0 || *tid <= 0) return e;
	__riscos_regs(r);
	r[0] = T_TASKSCHED; r[1] = *tid; r[2] = -1; r[3] = -1;  /* only read */
	if (__riscos_call(OS_Thread, r) < 0) return e;        /* no task's either */
	/* Another task's oldest thread is not ours to read: NoThread again. */
	if ((e = thread(T_READSCHED, r[1], 0, 0, 0, out)) == 0) *tid = r[1];
	return e;
}

hidden long __riscos_tid(void)
{
	long out[10];
	if (thread(T_SELF, 0, 0, 0, 0, out) < 0) return -1;
	return out[0];
}

static long clock_now(long clock)
{
	long r[10];
	__riscos_regs(r);
	r[0] = 0; r[1] = clock;
	if (__riscos_call(OS_Clock, r) < 0) return 0;
	return r[0];
}

/* A timespec as nanoseconds to wait: relative as given, or until an
 * absolute time on the clock; -1 for none. */
static long wait_ns(const struct timespec *ts, int absolute, long clock)
{
	long ns;
	if (ts == NULL) return -1;
	if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000) return -2;
	if (ts->tv_sec > LONG_MAX / 1000000000 - 1) return -1;
	ns = ts->tv_sec * 1000000000 + ts->tv_nsec;
	if (absolute) {
		ns -= clock_now(clock);
		if (ns < 0) ns = 0;
	}
	return ns;
}

/* FUTEX_WAKE_OP's operation on the second word (futex(2)): val3 holds
 * op (bits 28-31, 8 meaning the operand is a shift count), cmp (24-27),
 * the operand (12-23) and the comparand (0-11), both signed.  The word
 * is changed atomically; whether the comparison held of its old value
 * is returned, or -1 for an operation or comparison futex(2) has not. */
static int wake_op_apply(volatile int *word, unsigned val3)
{
	unsigned op = (val3 >> 28) & 7, cmp = (val3 >> 24) & 15;
	int oparg = (int)(val3 << 8) >> 20, cmparg = (int)(val3 << 20) >> 20, old, new;

	if (val3 & 0x80000000u) oparg = 1 << (oparg & 31);
	if (op > 4 || cmp > 5) return -1;
	old = __atomic_load_n(word, __ATOMIC_RELAXED);
	do {
		switch (op) {
		case 0: new = oparg; break;            /* FUTEX_OP_SET */
		case 1: new = old + oparg; break;      /* FUTEX_OP_ADD */
		case 2: new = old | oparg; break;      /* FUTEX_OP_OR */
		case 3: new = old & ~oparg; break;     /* FUTEX_OP_ANDN */
		default: new = old ^ oparg; break;     /* FUTEX_OP_XOR */
		}
	} while (!__atomic_compare_exchange_n(word, &old, new, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
	switch (cmp) {
	case 0: return old == cmparg;
	case 1: return old != cmparg;
	case 2: return old < cmparg;
	case 3: return old <= cmparg;
	case 4: return old > cmparg;
	default: return old >= cmparg;
	}
}

static long futex(volatile int *word, long op, long value, long timeout, volatile int *other,
                  long value3)
{
	long r[10], e, base = (op & FUTEX_PRIVATE) ? 0 : F_SHARED;
	long clock = (op & 256) ? CLOCK_REALTIME : CLOCK_MONOTONIC;   /* FUTEX_CLOCK_REALTIME */
	long ns;

	__riscos_regs(r);
	switch (op & 127) {
	case FUTEX_WAIT:
	case 9:                                /* FUTEX_WAIT_BITSET: absolute */
		if ((op & 127) == 9 && (unsigned)value3 != 0xffffffffu) return -ENOSYS;
		ns = wait_ns((const struct timespec *)timeout, (op & 127) == 9, clock);
		if (ns == -2) return -EINVAL;
		r[0] = base + F_WAIT; r[1] = (long)word; r[2] = (uint32_t)value; r[3] = ns;
		if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
		return r[0] == F_WOKEN ? 0 : r[0] == F_NOT_EQUAL ? -EAGAIN : -ETIMEDOUT;
	case FUTEX_WAKE:
	case 10:                               /* FUTEX_WAKE_BITSET */
		if ((op & 127) == 10 && (unsigned)value3 != 0xffffffffu) return -ENOSYS;
		r[0] = base + F_WAKE; r[1] = (long)word; r[2] = value < 0 ? INT_MAX : value;
		if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
		return r[0];
	case FUTEX_REQUEUE:
	case 4: {                              /* FUTEX_CMP_REQUEUE */
		/* OS_Futex's Requeue always compares; FUTEX_REQUEUE does not, so
		 * it compares with what the word holds, again if it moved. */
		for (int tries = 0; tries < 16; tries++) {
			__riscos_regs(r);
			r[0] = base + F_REQUEUE; r[1] = (long)word;
			r[2] = (op & 127) == 4 ? (uint32_t)value3 : (uint32_t)*word;
			r[3] = value; r[4] = (long)other; r[5] = timeout;   /* val2: how many to move */
			if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
			if (r[0] == 0) return r[1];
			if ((op & 127) == 4) return -EAGAIN;
		}
		return -EAGAIN;
	}
	case FUTEX_LOCK_PI:
	case 8:                                /* FUTEX_TRYLOCK_PI: no wait */
		ns = (op & 127) == 8 ? 0
		     : wait_ns((const struct timespec *)timeout, 1, CLOCK_REALTIME);
		if (ns == -2) return -EINVAL;
		/* Linux refuses a PI futex its caller already owns (EDEADLK),
		 * which an error-checking mutex relies on; OS_Futex would wait. */
		if ((*word & 0x3fffffff) == (int)__riscos_tid()) return -EDEADLK;
		r[0] = base + F_LOCKPI; r[1] = (long)word; r[2] = ns;
		if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
		if (r[0] == F_TIMED_OUT) return (op & 127) == 8 ? -EAGAIN : -ETIMEDOUT;
		return 0;
	case FUTEX_UNLOCK_PI:
		r[0] = base + F_UNLOCKPI; r[1] = (long)word;
		return __riscos_call(OS_Futex, r);
	case 5: {                              /* FUTEX_WAKE_OP */
		/* The second word changed, up to value waiters on the first woken,
		 * then up to val2 (the timeout argument) on the second if the
		 * comparison held of its old value; how many woken in all.  Qt's
		 * QSemaphore wakes this way: without it a blocking queued call
		 * never returned, and no Qt program opened a window
		 * (Doc.Plans.DebianApps-Compat 8, 25/11/2026). */
		long woken, more = 0;
		int hit = wake_op_apply(other, (unsigned)value3);
		if (hit < 0) return -ENOSYS;
		r[0] = base + F_WAKE; r[1] = (long)word; r[2] = value < 0 ? INT_MAX : value;
		if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
		woken = r[0];
		if (hit) {
			__riscos_regs(r);
			r[0] = base + F_WAKE; r[1] = (long)other; r[2] = (int)timeout < 0 ? INT_MAX : (int)timeout;
			if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
			more = r[0];
		}
		return woken + more;
	}
	default:
		/* FUTEX_FD, FUTEX_WAIT_REQUEUE_PI and the rest. */
		return -ENOSYS;
	}
}

/* Linux's priorities for SCHED_FIFO and SCHED_RR are 1 to 99; OS_Thread's
 * are 1 to 32, which sched_get_priority_max says. */
#define RT_MAX 32

static long set_scheduler(long tid, long policy, const struct sched_param *param)
{
	long priority;

	policy &= ~SCHED_RESET_ON_FORK;
	if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR) return -EINVAL;
	if (param == NULL) return -EINVAL;
	priority = param->sched_priority;
	if (policy == SCHED_OTHER) {
		if (priority != 0) return -EINVAL;
		priority = -1;                    /* leave its time-shared level */
	} else if (priority < 1 || priority > RT_MAX) {
		return -EINVAL;
	}
	{
		long r[10], e;
		if ((e = read_sched(&tid, r)) < 0) return e;
		__riscos_regs(r);
		r[0] = T_SETSCHED; r[1] = tid; r[2] = policy; r[3] = priority; r[4] = -2;
		return __riscos_call(OS_Thread, r);
	}
}

static long cpus_online(unsigned long *mask)
{
	/* OS_Process 16's header and a record for each CPU (+12 CPUs given,
	 * each record +0 its number, +4 flags, bit 0 online). */
	unsigned char block[64 + 48 * 16];
	long r[10], e;
	uint32_t given, record;

	__riscos_regs(r);
	r[0] = 16; r[1] = (long)block; r[2] = sizeof block;
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	memcpy(&record, block + 4, 4);
	memcpy(&given, block + 12, 4);
	*mask = 0;
	for (uint32_t i = 0; i < given && 64 + (i + 1) * record <= sizeof block; i++) {
		uint32_t number, flags;
		memcpy(&number, block + 64 + i * record, 4);
		memcpy(&flags, block + 64 + i * record + 4, 4);
		if ((flags & 1) && number < 64) *mask |= 1ul << number;
	}
	return 0;
}

static long affinity(long tid, size_t size, unsigned long *set)
{
	long out[10], e;
	unsigned long mask;

	if (size < sizeof(unsigned long)) return -EINVAL;
	if ((e = cpus_online(&mask)) < 0) return e;
	if ((e = read_sched(&tid, out)) < 0) return e;
	if ((int)out[4] >= 0 && (int)out[4] < 64) mask &= 1ul << (int)out[4];
	memset(set, 0, size);
	set[0] = mask;
	return sizeof(unsigned long);
}

static long set_affinity(long tid, size_t size, const unsigned long *set)
{
	long out[10], e, cpu = -1;
	unsigned long online, want;

	if (size < sizeof(unsigned long)) return -EINVAL;
	if ((e = cpus_online(&online)) < 0) return e;
	want = set[0] & online;
	if (want == 0) return -EINVAL;
	/* OS_Thread ties a thread to one CPU or to none. */
	if (want != online) {
		if (want & (want - 1)) return -EINVAL;
		cpu = __builtin_ctzl(want);
	}
	if ((e = read_sched(&tid, out)) < 0) return e;
	{
		long r[10];
		__riscos_regs(r);
		r[0] = T_SETSCHED; r[1] = tid; r[2] = out[2]; r[3] = -1; r[4] = cpu;
		return __riscos_call(OS_Thread, r);
	}
}

/* sched_setattr and sched_getattr: Linux's struct sched_attr (48 bytes
 * in its first form) on the calls above, per thread, with the nice value
 * the task's (OS_Thread 14).  SCHED_BATCH and SCHED_IDLE are time-shared
 * here, as SCHED_OTHER; SCHED_DEADLINE is not (EINVAL). */
struct sched_attr_ {
	uint32_t size, sched_policy;
	uint64_t sched_flags;
	int32_t  sched_nice;
	uint32_t sched_priority;
	uint64_t sched_runtime, sched_deadline, sched_period;
	uint32_t util_min, util_max;
};
#define SCHED_ATTR_SIZE_VER0 48u
#define SCHED_FLAG_RESET_ON_FORK 1u

static long set_attr(long tid, const struct sched_attr_ *attr, long flags)
{
	struct sched_param param;
	uint32_t size, policy;
	long e;

	if (flags != 0 || attr == NULL) return -EINVAL;
	size = attr->size;
	if (size == 0) size = SCHED_ATTR_SIZE_VER0;
	if (size < SCHED_ATTR_SIZE_VER0 || size > 4096) return -E2BIG;
	for (uint32_t i = sizeof *attr; i < size; i++)
		if (((const unsigned char *)attr)[i] != 0) return -E2BIG;
	policy = attr->sched_policy;
	if (policy == SCHED_BATCH || policy == SCHED_IDLE) policy = SCHED_OTHER;
	if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR) return -EINVAL;
	if (attr->sched_flags & ~(uint64_t)SCHED_FLAG_RESET_ON_FORK) return -EINVAL;
	param.sched_priority = (int)attr->sched_priority;
	if ((e = set_scheduler(tid, policy, &param)) < 0) return e;
	if (attr->sched_policy == SCHED_OTHER || attr->sched_policy == SCHED_BATCH ||
	    attr->sched_policy == SCHED_IDLE) {
		long r[10];
		int nice = attr->sched_nice < -20 ? -20 : attr->sched_nice > 19 ? 19 : attr->sched_nice;
		__riscos_regs(r);
		r[0] = T_NICE; r[1] = 0; r[2] = 0; r[3] = nice; r[4] = 1;   /* the task's */
		if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
	}
	return 0;
}

static long get_attr(long tid, struct sched_attr_ *attr, unsigned long size, long flags)
{
	struct sched_attr_ got;
	long out[10], e, r[10];

	if (flags != 0 || attr == NULL || size < SCHED_ATTR_SIZE_VER0 || size > 4096) return -EINVAL;
	if ((e = read_sched(&tid, out)) < 0) return e;
	memset(&got, 0, sizeof got);
	got.size = sizeof got;
	got.sched_policy = (uint32_t)out[2];
	got.sched_priority = out[2] == SCHED_OTHER ? 0 : (uint32_t)out[3];
	__riscos_regs(r);
	r[0] = T_NICE; r[1] = 0; r[2] = 0;
	if (__riscos_call(OS_Thread, r) == 0) got.sched_nice = (int32_t)r[0];
	got.util_max = 1024;
	memset(attr, 0, size);
	memcpy(attr, &got, size < sizeof got ? size : sizeof got);
	if (size < sizeof got) attr->size = (uint32_t)size;
	return 0;
}

/* Robust futex lists: the kernel keeps each thread's head (OS_Futex 5)
 * and, as the thread or its task ends, marks each futex on the list
 * that the thread holds FUTEX_OWNER_DIED and wakes one waiter, as Linux
 * does (Kernel c.futex). */
struct robust_head_ { void *next; long futex_offset; void *pending; };

static long robust(long head, long length, long tid, long *got_head)
{
	long r[10], e;

	__riscos_regs(r);
	r[0] = F_ROBUST; r[1] = head; r[2] = length; r[3] = tid;
	if ((e = __riscos_call(OS_Futex, r)) < 0) return e;
	if (got_head) *got_head = r[0];
	return 0;
}

/* membarrier (MEMBARRIER_CMD_*): every CPU made to take a barrier
 * (OS_Thread 15, Barrier: an interrupt to each other CPU, waited for),
 * which is what each of Linux's commands comes to on a machine of four.
 * The private expedited ones want registering first, as Linux's do. */
#define MB_QUERY 0
#define MB_GLOBAL 1
#define MB_GLOBAL_EXPEDITED 2
#define MB_REGISTER_GLOBAL_EXPEDITED 4
#define MB_PRIVATE_EXPEDITED 8
#define MB_REGISTER_PRIVATE_EXPEDITED 16
#define MB_PRIVATE_EXPEDITED_SYNC_CORE 32
#define MB_REGISTER_PRIVATE_EXPEDITED_SYNC_CORE 64
#define MB_ALL (MB_GLOBAL | MB_GLOBAL_EXPEDITED | MB_REGISTER_GLOBAL_EXPEDITED | \
                MB_PRIVATE_EXPEDITED | MB_REGISTER_PRIVATE_EXPEDITED | \
                MB_PRIVATE_EXPEDITED_SYNC_CORE | MB_REGISTER_PRIVATE_EXPEDITED_SYNC_CORE)
static volatile int mb_registered;

static long barrier(long cmd, long flags, long cpu)
{
	long r[10], e;

	(void)cpu;
	if (cmd == MB_QUERY) {
		if (flags != 0) return -EINVAL;
		__riscos_regs(r);
		r[0] = T_BARRIER; r[1] = 1;               /* only ask whether it can */
		return __riscos_call(OS_Thread, r) < 0 ? 0 : MB_ALL;
	}
	if (flags != 0) return -EINVAL;
	switch (cmd) {
	case MB_REGISTER_GLOBAL_EXPEDITED:
		return 0;
	case MB_REGISTER_PRIVATE_EXPEDITED:
		__atomic_or_fetch(&mb_registered, 1, __ATOMIC_RELAXED);
		return 0;
	case MB_REGISTER_PRIVATE_EXPEDITED_SYNC_CORE:
		__atomic_or_fetch(&mb_registered, 2, __ATOMIC_RELAXED);
		return 0;
	case MB_PRIVATE_EXPEDITED:
		if (!(mb_registered & 1)) return -EPERM;
		break;
	case MB_PRIVATE_EXPEDITED_SYNC_CORE:
		if (!(mb_registered & 2)) return -EPERM;
		break;
	case MB_GLOBAL: case MB_GLOBAL_EXPEDITED:
		break;
	default:
		return -EINVAL;
	}
	__riscos_regs(r);
	r[0] = T_BARRIER; r[1] = 0;
	if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
	return 0;
}

hidden long __riscos_sys_thread(long n, long a, long b, long c, long d, long e, long f)
{
	long out[10], err;

	switch (n) {
	case SYS_exit:
		__riscos_thread_end(*__riscos_cleartid(), a);
	case SYS_set_tid_address:
		/* musl's __init_tp calls it just after setting the thread
		 * pointer, so from here TLS may be used (swi.c). */
		__riscos_tls_ready = 1;
		*__riscos_cleartid() = (volatile int *)a;
		return __riscos_tid();
	case SYS_gettid:
		return __riscos_tid();
	case SYS_futex:
		return futex((volatile int *)a, b, c, d, (volatile int *)e, f);
	case SYS_sched_yield:
		return thread(T_YIELD, 0, 0, 0, 0, NULL);
	case SYS_sched_setscheduler:
		return set_scheduler(a, b, (const struct sched_param *)c);
	case SYS_sched_setparam:
		if ((err = read_sched(&a, out)) < 0) return err;
		return set_scheduler(a, out[2], (const struct sched_param *)b);
	case SYS_sched_getscheduler:
		if ((err = read_sched(&a, out)) < 0) return err;
		return out[2];
	case SYS_sched_getparam:
		if ((err = read_sched(&a, out)) < 0) return err;
		((struct sched_param *)b)->sched_priority = out[2] == SCHED_OTHER ? 0 : (int)out[3];
		return 0;
	case SYS_sched_get_priority_max:
		return a == SCHED_FIFO || a == SCHED_RR ? RT_MAX : a == SCHED_OTHER ? 0 : -EINVAL;
	case SYS_sched_get_priority_min:
		return a == SCHED_FIFO || a == SCHED_RR ? 1 : a == SCHED_OTHER ? 0 : -EINVAL;
	case SYS_sched_getaffinity:
		return affinity(a, (size_t)b, (unsigned long *)c);
	case SYS_sched_setaffinity:
		return set_affinity(a, (size_t)b, (const unsigned long *)c);
	case SYS_getcpu:
		if ((err = thread(T_READSCHED, 0, 0, 0, 0, out)) < 0) return err;
		if (a) *(unsigned *)a = (unsigned)out[5];
		if (b) *(unsigned *)b = 0;
		return 0;
	case SYS_prctl:
		return prctl_(a, b, c, d, e);
	case SYS_sched_setattr:
		return set_attr(a, (const struct sched_attr_ *)b, c);
	case SYS_sched_getattr:
		return get_attr(a, (struct sched_attr_ *)b, (unsigned long)c, d);
	case SYS_set_robust_list:
		if (b != sizeof(struct robust_head_)) return -EINVAL;
		return robust(a, b, 0, NULL);
	case SYS_get_robust_list: {
		long head;
		if ((err = robust(-1, 0, a, &head)) < 0) return err;
		*(void **)b = (void *)head;
		*(size_t *)c = sizeof(struct robust_head_);
		return 0;
	}
	case SYS_membarrier:
		return barrier(a, b, c);
	default:
		/* unshare, setns and the rest. */
		return -ENOSYS;
	}
}
