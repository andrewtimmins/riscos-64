/* System V semaphores and message queues (semget, semop, semtimedop,
 * semctl; msgget, msgsnd, msgrcv, msgctl), made as System V shared
 * memory is here (sys_sysvshm.c): there is no System V IPC in the
 * kernel, so each set or queue is a file in /dev/shm (tmpfs), named by
 * its id, which every process that knows the id maps shared.  A word in
 * it is a lock (a futex, shared between tasks: Kernel c.futex keys it by
 * the page), another a count of changes that waiters sleep on, so a
 * semop that must wait, or a msgsnd to a full queue, sleeps in the
 * kernel until something changes, as Linux's do.  Doc.Plans.WSLStyle, W1.
 *
 *   ids      IPC_PRIVATE makes a new id; a key names 0x40000000 | key, as
 *            for shared memory
 *   rights   the set's or queue's own mode, owner and creator, checked
 *            here against the caller's effective ids (root may do
 *            anything); the file itself is open to everyone, since every
 *            user's tasks must map it, so the check is this library's
 *   SEM_UNDO what the task's operations with it come to is kept for the
 *            task and given back as it calls exit (sys_process.c); a task
 *            ended by a signal does not give it back
 *   removal  IPC_RMID marks the object removed, wakes its waiters (EIDRM)
 *            and unlinks its name; the pages last while mapped
 *
 * Not here: MSG_COPY (ENOSYS, as Linux without checkpointing), SEM_STAT
 * and MSG_STAT (EINVAL), the IPC_INFO limits beyond the ones given. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/stat.h>
#include <time.h>
#include "syscall.h"
#include "futex.h"
#include "kstat.h"
#include "riscos.h"

#define KEYED   0x40000000L
#define MAGIC_SEM 0x4D455353u           /* "SSEM" */
#define MAGIC_MSG 0x47534D53u           /* "SMSG" */

#define SEMMSL  250                     /* semaphores in a set */
#define SEMVMX  32767                   /* a semaphore's highest value */
#define SEMOPM  500                     /* operations in one semop */
#define MSGMAX  8192                    /* a message's most text */
#define MSGMNB  16384                   /* a queue's bytes, unless IPC_SET says */
#define MSGCAP  65536                   /* the most IPC_SET may give a queue */

/* What every object starts with, in its file. */
typedef struct {
	uint32_t     magic;
	volatile int lock;                  /* 0 free, 1 held, 2 held and waited for */
	volatile int seq;                   /* changes: waiters sleep on it */
	volatile int removed;
	int32_t      key;
	uint32_t     uid, gid, cuid, cgid, mode;
	int64_t      ctime;
} head_t;

typedef struct { int32_t value, pid, ncnt, zcnt; } sem_t_;
typedef struct {
	head_t   h;
	int64_t  otime;
	uint32_t nsems, pad;
	sem_t_   sem[];
} semset_t;

typedef struct {
	head_t   h;
	int64_t  stime, rtime;
	uint32_t qbytes, cbytes, qnum, lspid, lrpid, used, pad[2];
	unsigned char data[MSGCAP];         /* messages, end to end: type, length, text */
} queue_t;

/* --- small things -------------------------------------------------------- */

static long now_seconds(void)
{
	struct timespec ts;
	__riscos_sys_time(SYS_clock_gettime, CLOCK_REALTIME, (long)&ts, 0, 0, 0, 0);
	return ts.tv_sec;
}

static long own_pid(void)
{
	return __riscos_sys_process(SYS_getpid, 0, 0, 0, 0, 0, 0);
}

static void lock(head_t *h)
{
	int c = 0;
	if (__atomic_compare_exchange_n(&h->lock, &c, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
	if (c != 2) c = __atomic_exchange_n(&h->lock, 2, __ATOMIC_ACQUIRE);
	while (c != 0) {
		(void)__riscos_sys_thread(SYS_futex, (long)&h->lock, FUTEX_WAIT, 2, 0, 0, 0);
		c = __atomic_exchange_n(&h->lock, 2, __ATOMIC_ACQUIRE);
	}
}

static void unlock(head_t *h)
{
	if (__atomic_exchange_n(&h->lock, 0, __ATOMIC_RELEASE) == 2)
		(void)__riscos_sys_thread(SYS_futex, (long)&h->lock, FUTEX_WAKE, 1, 0, 0, 0);
}

/* Something changed: every waiter looks again. */
static void changed(head_t *h)
{
	__atomic_add_fetch(&h->seq, 1, __ATOMIC_RELEASE);
	(void)__riscos_sys_thread(SYS_futex, (long)&h->seq, FUTEX_WAKE, INT_MAX, 0, 0, 0);
}

/* Waits, without the lock, for seq to move from seen, until the absolute
 * monotonic time limit (NULL: none).  0, -EINTR or -EAGAIN (timed out). */
static long wait_change(head_t *h, int seen, const struct timespec *limit)
{
	long e;
	if (limit) {
		e = __riscos_sys_thread(SYS_futex, (long)&h->seq, 9 /* FUTEX_WAIT_BITSET */, seen,
		                        (long)limit, 0, (long)0xffffffffu);
		if (e == -ETIMEDOUT) return -EAGAIN;
	} else
		e = __riscos_sys_thread(SYS_futex, (long)&h->seq, FUTEX_WAIT, seen, 0, 0, 0);
	return e == -EINTR ? -EINTR : 0;
}

/* Whether the caller may read (4) or write/alter (2) h. */
static int may(const head_t *h, unsigned want)
{
	long euid = __riscos_sys_system(SYS_geteuid, 0, 0, 0, 0, 0, 0);
	long egid = __riscos_sys_system(SYS_getegid, 0, 0, 0, 0, 0, 0);
	unsigned bits;

	if (euid == 0) return 1;
	if ((unsigned long)euid == h->uid || (unsigned long)euid == h->cuid) bits = h->mode >> 6;
	else if ((unsigned long)egid == h->gid || (unsigned long)egid == h->cgid) bits = h->mode >> 3;
	else bits = h->mode;
	return (bits & want) == want;
}

static int owner(const head_t *h)
{
	long euid = __riscos_sys_system(SYS_geteuid, 0, 0, 0, 0, 0, 0);
	return euid == 0 || (unsigned long)euid == h->uid || (unsigned long)euid == h->cuid;
}

static void name_of(int kind, long id, char *name, size_t size)
{
	snprintf(name, size, "/dev/shm/.sysv%s-%ld", kind == 's' ? "sem" : "msg", id);
}

/* --- the objects, mapped -------------------------------------------------- */

/* Mappings this task holds, by kind and id; dropped when the object they
 * map has been removed. */
#define MAPPED 64
static struct { long id; int kind; void *at; size_t size; long pid; } mapped[MAPPED];
static volatile int table_lock;

static void table_take(void)
{
	while (__atomic_exchange_n(&table_lock, 1, __ATOMIC_ACQUIRE))
		__riscos_sys_thread(SYS_sched_yield, 0, 0, 0, 0, 0, 0);
}

static void table_give(void)
{
	__atomic_store_n(&table_lock, 0, __ATOMIC_RELEASE);
}

static long map_fd(long fd, size_t size, void **at)
{
	long m = __riscos_sys_memory(SYS_mmap, 0, (long)size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (m < 0 && m > -4096) return m;
	*at = (void *)m;
	return 0;
}

/* The object kind and id name, mapped, or -EINVAL if there is none (or it
 * was removed, -EIDRM if this task had it mapped). */
static long find(int kind, long id, head_t **out)
{
	char name[48];
	struct kstat st;
	void *at;
	long fd, e;
	int slot = -1;
	uint32_t magic = kind == 's' ? MAGIC_SEM : MAGIC_MSG;

	if (id <= 0 || id > 0x7fffffffL) return -EINVAL;
	table_take();
	for (int i = 0; i < MAPPED; i++)
		if (mapped[i].at && mapped[i].id == id && mapped[i].kind == kind) {
			head_t *h = mapped[i].at;
			if (h->removed) {
				(void)__riscos_sys_memory(SYS_munmap, (long)mapped[i].at, (long)mapped[i].size, 0, 0, 0, 0);
				mapped[i].at = NULL;
				table_give();
				return -EIDRM;
			}
			table_give();
			*out = h;
			return 0;
		}
	table_give();
	name_of(kind, id, name, sizeof name);
	fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name, O_RDWR | O_CLOEXEC, 0, 0, 0);
	if (fd < 0) return fd == -ENOENT ? -EINVAL : fd;
	if ((e = __riscos_sys_file(SYS_fstat, fd, (long)&st, 0, 0, 0, 0)) < 0 ||
	    (size_t)st.st_size < sizeof(head_t) || (e = map_fd(fd, (size_t)st.st_size, &at)) < 0) {
		__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
		return e < 0 ? e : -EINVAL;
	}
	__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
	/* Its maker fills it in after making it: a moment, at most. */
	for (int tries = 0; ((head_t *)at)->magic != magic && tries < 1000; tries++)
		__riscos_sys_thread(SYS_sched_yield, 0, 0, 0, 0, 0, 0);
	if (((head_t *)at)->magic != magic || ((head_t *)at)->removed) {
		(void)__riscos_sys_memory(SYS_munmap, (long)at, (long)st.st_size, 0, 0, 0, 0);
		return -EINVAL;
	}
	table_take();
	for (int i = 0; i < MAPPED; i++)
		if (mapped[i].at == NULL) { slot = i; break; }
	if (slot >= 0) {
		mapped[slot].id = id; mapped[slot].kind = kind; mapped[slot].at = at;
		mapped[slot].size = (size_t)st.st_size;
	}
	table_give();
	if (slot < 0) {
		(void)__riscos_sys_memory(SYS_munmap, (long)at, (long)st.st_size, 0, 0, 0, 0);
		return -ENOMEM;
	}
	*out = at;
	return 0;
}

/* semget and msgget: the id for key, made if asked. */
static long get(int kind, long key, long flags, size_t size, unsigned nsems)
{
	char name[48];
	long id, fd, e, mode = flags & 0777;
	head_t *h;
	void *at;

	if (key == IPC_PRIVATE) {
		static int made;
		struct timespec ts;
		if (kind == 's' && nsems == 0) return -EINVAL;
		for (int tries = 0;; tries++) {
			__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&ts, 0, 0, 0, 0);
			id = ((__riscos_tid() & 0xfff) << 18 ^ (long)(ts.tv_nsec >> 4) ^
			      __atomic_add_fetch(&made, 1, __ATOMIC_RELAXED)) & 0x3fffffffL;
			if (id == 0) continue;
			name_of(kind, id, name, sizeof name);
			fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name,
			                       O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666, 0, 0);
			if (fd >= 0) break;
			if (fd != -EEXIST || tries == 32) return fd == -EEXIST ? -ENOSPC : fd;
		}
	} else {
		id = KEYED | (key & 0x3fffffffL);
		name_of(kind, id, name, sizeof name);
		fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name, O_RDWR | O_CLOEXEC, 0, 0, 0);
		if (fd >= 0) {
			__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
			if ((flags & IPC_CREAT) && (flags & IPC_EXCL)) return -EEXIST;
			if ((e = find(kind, id, &h)) < 0) return e;
			if (!may(h, (unsigned)((mode >> 6) | (mode >> 3) | mode) & 6)) return -EACCES;
			if (kind == 's' && nsems > ((semset_t *)h)->nsems) return -EINVAL;
			return id;
		}
		if (fd != -ENOENT) return fd;
		if (!(flags & IPC_CREAT)) return -ENOENT;
		if (kind == 's' && nsems == 0) return -EINVAL;
		fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name,
		                       O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666, 0, 0);
		if (fd == -EEXIST) return get(kind, key, flags & ~IPC_CREAT, size, nsems);
		if (fd < 0) return fd;
	}
	/* Made now: open to every user (the rights are the object's own,
	 * above), its size, and its head, the magic last. */
	(void)__riscos_sys_file(SYS_fchmod, fd, 0666, 0, 0, 0, 0);
	if ((e = __riscos_sys_file(SYS_ftruncate, fd, (long)size, 0, 0, 0, 0)) < 0 ||
	    (e = map_fd(fd, size, &at)) < 0) {
		__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
		__riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
		return e;
	}
	__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
	h = at;
	h->key = (int32_t)key;
	h->uid = h->cuid = (uint32_t)__riscos_sys_system(SYS_geteuid, 0, 0, 0, 0, 0, 0);
	h->gid = h->cgid = (uint32_t)__riscos_sys_system(SYS_getegid, 0, 0, 0, 0, 0, 0);
	h->mode = (uint32_t)mode;
	h->ctime = now_seconds();
	if (kind == 's') ((semset_t *)h)->nsems = nsems;
	else ((queue_t *)h)->qbytes = MSGMNB;
	__atomic_store_n(&h->magic, kind == 's' ? MAGIC_SEM : MAGIC_MSG, __ATOMIC_RELEASE);
	(void)__riscos_sys_memory(SYS_munmap, (long)at, (long)size, 0, 0, 0, 0);
	return id;
}

/* IPC_RMID: marked, waiters woken, the name gone. */
static long remove_(int kind, long id, head_t *h)
{
	char name[48];

	if (!owner(h)) return -EPERM;
	lock(h);
	h->removed = 1;
	changed(h);
	unlock(h);
	name_of(kind, id, name, sizeof name);
	(void)__riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
	return 0;
}

static void perm_out(const head_t *h, struct ipc_perm *p)
{
	memset(p, 0, sizeof *p);
	p->__ipc_perm_key = h->key;
	p->uid = h->uid; p->gid = h->gid; p->cuid = h->cuid; p->cgid = h->cgid;
	p->mode = h->mode;
}

static long perm_set(head_t *h, const struct ipc_perm *p)
{
	if (!owner(h)) return -EPERM;
	h->uid = p->uid; h->gid = p->gid;
	h->mode = (h->mode & ~0777u) | (p->mode & 0777u);
	h->ctime = now_seconds();
	return 0;
}

/* The absolute monotonic time a relative limit ends at. */
static const struct timespec *limit_of(const struct timespec *rel, struct timespec *abs)
{
	if (!rel) return NULL;
	__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)abs, 0, 0, 0, 0);
	abs->tv_sec += rel->tv_sec;
	abs->tv_nsec += rel->tv_nsec;
	if (abs->tv_nsec >= 1000000000L) { abs->tv_sec++; abs->tv_nsec -= 1000000000L; }
	return abs;
}

/* --- semaphores ----------------------------------------------------------- */

/* SEM_UNDO's adjustments, this task's (by its pid: a fork's child starts
 * with none, as Linux's does). */
#define UNDOS 64
static struct { long id; int num, adjust; } undo[UNDOS];
static long undo_pid;

static void undo_note(long id, int num, int by)
{
	int free_at = -1;
	long pid = own_pid();

	table_take();
	if (undo_pid != pid) { memset(undo, 0, sizeof undo); undo_pid = pid; }
	for (int i = 0; i < UNDOS; i++) {
		if (undo[i].id == id && undo[i].num == num) { undo[i].adjust -= by; table_give(); return; }
		if (free_at < 0 && undo[i].id == 0) free_at = i;
	}
	if (free_at >= 0) { undo[free_at].id = id; undo[free_at].num = num; undo[free_at].adjust = -by; }
	table_give();
}

static void undo_forget(long id, int num)
{
	table_take();
	for (int i = 0; i < UNDOS; i++)
		if (undo[i].id == id && (num < 0 || undo[i].num == num)) undo[i].id = 0;
	table_give();
}

/* As the task calls exit: each adjustment applied, clamped at 0 and at
 * SEMVMX as Linux does. */
hidden void __riscos_sem_undo_all(void)
{
	if (undo_pid == 0 || undo_pid != own_pid()) return;
	for (int i = 0; i < UNDOS; i++) {
		head_t *h;
		semset_t *s;
		if (undo[i].id == 0 || undo[i].adjust == 0) continue;
		if (find('s', undo[i].id, &h) < 0) continue;
		s = (semset_t *)h;
		lock(h);
		if (!h->removed && (unsigned)undo[i].num < s->nsems) {
			long v = s->sem[undo[i].num].value + undo[i].adjust;
			s->sem[undo[i].num].value = (int32_t)(v < 0 ? 0 : v > SEMVMX ? SEMVMX : v);
			s->sem[undo[i].num].pid = (int32_t)own_pid();
			changed(h);
		}
		unlock(h);
		undo[i].id = 0;
	}
}

static long sem_op(long id, struct sembuf *ops, unsigned long nops, const struct timespec *timeout)
{
	struct timespec abs;
	const struct timespec *limit;
	head_t *h;
	semset_t *s;
	long e, pid = own_pid();
	int alter = 0;

	if (nops == 0 || nops > SEMOPM) return nops == 0 ? -EINVAL : -E2BIG;
	if (timeout && (timeout->tv_sec < 0 || timeout->tv_nsec < 0 || timeout->tv_nsec >= 1000000000L))
		return -EINVAL;
	if ((e = find('s', id, &h)) < 0) return e == -EINVAL ? -EINVAL : e;
	s = (semset_t *)h;
	for (unsigned long i = 0; i < nops; i++) {
		if (ops[i].sem_num >= s->nsems) return -EFBIG;
		if (ops[i].sem_op != 0) alter = 1;
	}
	if (!may(h, alter ? 2 : 4)) return -EACCES;
	limit = limit_of(timeout, &abs);
	for (;;) {
		unsigned long i, blocked = nops;
		int seen;
		lock(h);
		if (h->removed) { unlock(h); return -EIDRM; }
		for (i = 0; i < nops; i++) {
			long v = s->sem[ops[i].sem_num].value;
			/* Earlier operations on the same semaphore in this call. */
			for (unsigned long k = 0; k < i; k++)
				if (ops[k].sem_num == ops[i].sem_num) v += ops[k].sem_op;
			if (ops[i].sem_op > 0 && v + ops[i].sem_op > SEMVMX) { unlock(h); return -ERANGE; }
			if ((ops[i].sem_op < 0 && v + ops[i].sem_op < 0) || (ops[i].sem_op == 0 && v != 0)) {
				blocked = i;
				break;
			}
		}
		if (blocked == nops) {
			for (i = 0; i < nops; i++) {
				s->sem[ops[i].sem_num].value += ops[i].sem_op;
				s->sem[ops[i].sem_num].pid = (int32_t)pid;
				if ((ops[i].sem_flg & SEM_UNDO) && ops[i].sem_op != 0)
					undo_note(id, ops[i].sem_num, ops[i].sem_op);
			}
			s->otime = now_seconds();
			changed(h);
			unlock(h);
			return 0;
		}
		if (ops[blocked].sem_flg & IPC_NOWAIT) { unlock(h); return -EAGAIN; }
		if (ops[blocked].sem_op < 0) s->sem[ops[blocked].sem_num].ncnt++;
		else s->sem[ops[blocked].sem_num].zcnt++;
		seen = h->seq;
		unlock(h);
		e = wait_change(h, seen, limit);
		lock(h);
		if (ops[blocked].sem_op < 0) s->sem[ops[blocked].sem_num].ncnt--;
		else s->sem[ops[blocked].sem_num].zcnt--;
		unlock(h);
		if (e < 0) return e;
	}
}

union semun_ { int val; struct semid_ds *buf; unsigned short *array; };

static long sem_ctl(long id, long num, long cmd, union semun_ arg)
{
	head_t *h;
	semset_t *s;
	long e, answer = 0;

	cmd &= ~0x100L;                         /* IPC_64 */
	if (cmd == IPC_INFO || cmd == SEM_INFO) {
		struct seminfo *si = (struct seminfo *)arg.buf;
		if (si) {
			memset(si, 0, sizeof *si);
			si->semmni = 32000; si->semmsl = SEMMSL; si->semmns = 32000 * SEMMSL;
			si->semopm = SEMOPM; si->semvmx = SEMVMX; si->semaem = SEMVMX;
			si->semmnu = si->semmns; si->semume = UNDOS; si->semmap = si->semmns;
		}
		return 0;
	}
	if ((e = find('s', id, &h)) < 0) return e == -EIDRM ? -EIDRM : e;
	s = (semset_t *)h;
	switch (cmd) {
	case IPC_RMID:
		undo_forget(id, -1);
		return remove_('s', id, h);
	case IPC_STAT:
		if (!may(h, 4)) return -EACCES;
		memset(arg.buf, 0, sizeof *arg.buf);
		perm_out(h, &arg.buf->sem_perm);
		arg.buf->sem_otime = s->otime;
		arg.buf->sem_ctime = h->ctime;
		arg.buf->sem_nsems = s->nsems;
		return 0;
	case IPC_SET:
		lock(h);
		e = perm_set(h, &arg.buf->sem_perm);
		unlock(h);
		return e;
	case GETALL:
		if (!may(h, 4)) return -EACCES;
		lock(h);
		for (unsigned i = 0; i < s->nsems; i++) arg.array[i] = (unsigned short)s->sem[i].value;
		unlock(h);
		return 0;
	case SETALL:
		if (!may(h, 2)) return -EACCES;
		for (unsigned i = 0; i < s->nsems; i++)
			if (arg.array[i] > SEMVMX) return -ERANGE;
		lock(h);
		for (unsigned i = 0; i < s->nsems; i++) {
			s->sem[i].value = arg.array[i];
			s->sem[i].pid = (int32_t)own_pid();
		}
		h->ctime = now_seconds();
		changed(h);
		unlock(h);
		undo_forget(id, -1);
		return 0;
	}
	if (num < 0 || (unsigned long)num >= s->nsems) return -EINVAL;
	switch (cmd) {
	case GETVAL: case GETPID: case GETNCNT: case GETZCNT:
		if (!may(h, 4)) return -EACCES;
		lock(h);
		answer = cmd == GETVAL ? s->sem[num].value : cmd == GETPID ? s->sem[num].pid
		         : cmd == GETNCNT ? s->sem[num].ncnt : s->sem[num].zcnt;
		unlock(h);
		return answer;
	case SETVAL:
		if (!may(h, 2)) return -EACCES;
		if (arg.val < 0 || arg.val > SEMVMX) return -ERANGE;
		lock(h);
		s->sem[num].value = arg.val;
		s->sem[num].pid = (int32_t)own_pid();
		h->ctime = now_seconds();
		changed(h);
		unlock(h);
		undo_forget(id, num);
		return 0;
	default:
		return -EINVAL;
	}
}

/* --- message queues ------------------------------------------------------- */

/* A message in a queue: its type, its length, its text, padded to 8. */
typedef struct { int64_t type; uint64_t length; } message_t;
#define RECORD(n) ((sizeof(message_t) + (n) + 7) & ~(size_t)7)

static long msg_send(long id, const void *msgp, size_t size, long flags)
{
	head_t *h;
	queue_t *q;
	long e;
	int64_t type;

	if ((long)size < 0 || size > MSGMAX) return -EINVAL;
	memcpy(&type, msgp, sizeof type);
	if (type < 1) return -EINVAL;
	if ((e = find('m', id, &h)) < 0) return e;
	q = (queue_t *)h;
	if (!may(h, 2)) return -EACCES;
	for (;;) {
		int seen;
		lock(h);
		if (h->removed) { unlock(h); return -EIDRM; }
		if (q->cbytes + size <= q->qbytes && q->qnum < q->qbytes &&
		    q->used + RECORD(size) <= sizeof q->data) {
			message_t m = { type, size };
			memcpy(q->data + q->used, &m, sizeof m);
			memcpy(q->data + q->used + sizeof m, (const char *)msgp + sizeof(long), size);
			q->used += (uint32_t)RECORD(size);
			q->cbytes += (uint32_t)size;
			q->qnum++;
			q->lspid = (uint32_t)own_pid();
			q->stime = now_seconds();
			changed(h);
			unlock(h);
			return 0;
		}
		if (flags & IPC_NOWAIT) { unlock(h); return -EAGAIN; }
		seen = h->seq;
		unlock(h);
		if ((e = wait_change(h, seen, NULL)) < 0) return e;
	}
}

static long msg_receive(long id, void *msgp, size_t size, long want, long flags)
{
	head_t *h;
	queue_t *q;
	long e;

	if ((long)size < 0) return -EINVAL;
	if (flags & 040000) return -ENOSYS;      /* MSG_COPY */
	if ((e = find('m', id, &h)) < 0) return e;
	q = (queue_t *)h;
	if (!may(h, 4)) return -EACCES;
	for (;;) {
		uint32_t at = 0, found = UINT32_MAX;
		int64_t best = INT64_MAX;
		int seen;
		lock(h);
		if (h->removed) { unlock(h); return -EIDRM; }
		while (at < q->used) {
			message_t m;
			memcpy(&m, q->data + at, sizeof m);
			if (want == 0 ||
			    (want > 0 && !(flags & MSG_EXCEPT) && m.type == want) ||
			    (want > 0 && (flags & MSG_EXCEPT) && m.type != want)) {
				found = at;
				break;
			}
			if (want < 0 && m.type <= -want && m.type < best) { best = m.type; found = at; }
			at += (uint32_t)RECORD(m.length);
		}
		if (found != UINT32_MAX) {
			message_t m;
			size_t n, record;
			memcpy(&m, q->data + found, sizeof m);
			if (m.length > size && !(flags & MSG_NOERROR)) { unlock(h); return -E2BIG; }
			n = m.length < size ? m.length : size;
			memcpy(msgp, &m.type, sizeof(long));
			memcpy((char *)msgp + sizeof(long), q->data + found + sizeof m, n);
			record = RECORD(m.length);
			memmove(q->data + found, q->data + found + record, q->used - found - record);
			q->used -= (uint32_t)record;
			q->cbytes -= (uint32_t)m.length;
			q->qnum--;
			q->lrpid = (uint32_t)own_pid();
			q->rtime = now_seconds();
			changed(h);
			unlock(h);
			return (long)n;
		}
		if (flags & IPC_NOWAIT) { unlock(h); return -ENOMSG; }
		seen = h->seq;
		unlock(h);
		if ((e = wait_change(h, seen, NULL)) < 0) return e;
	}
}

static long msg_ctl(long id, long cmd, struct msqid_ds *buf)
{
	head_t *h;
	queue_t *q;
	long e;

	cmd &= ~0x100L;                         /* IPC_64 */
	if (cmd == IPC_INFO || cmd == MSG_INFO) {
		struct msginfo *mi = (struct msginfo *)buf;
		if (mi) {
			memset(mi, 0, sizeof *mi);
			mi->msgmax = MSGMAX; mi->msgmnb = MSGMNB; mi->msgmni = 32000;
			mi->msgssz = 16; mi->msgtql = 32000; mi->msgpool = MSGCAP / 1024; mi->msgmap = 32000;
		}
		return 0;
	}
	if ((e = find('m', id, &h)) < 0) return e;
	q = (queue_t *)h;
	switch (cmd) {
	case IPC_RMID:
		return remove_('m', id, h);
	case IPC_STAT:
		if (!may(h, 4)) return -EACCES;
		memset(buf, 0, sizeof *buf);
		lock(h);
		perm_out(h, &buf->msg_perm);
		buf->msg_stime = q->stime; buf->msg_rtime = q->rtime; buf->msg_ctime = h->ctime;
		buf->__msg_cbytes = q->cbytes; buf->msg_qnum = q->qnum; buf->msg_qbytes = q->qbytes;
		buf->msg_lspid = (pid_t)q->lspid; buf->msg_lrpid = (pid_t)q->lrpid;
		unlock(h);
		return 0;
	case IPC_SET:
		if (buf->msg_qbytes > MSGCAP) return -EINVAL;
		if (buf->msg_qbytes > MSGMNB && __riscos_sys_system(SYS_geteuid, 0, 0, 0, 0, 0, 0) != 0)
			return -EPERM;
		lock(h);
		if ((e = perm_set(h, &buf->msg_perm)) == 0) {
			q->qbytes = (uint32_t)buf->msg_qbytes;
			changed(h);
		}
		unlock(h);
		return e;
	default:
		return -EINVAL;
	}
}

hidden long __riscos_sys_sysvipc(long n, long a, long b, long c, long d, long e, long f)
{
	(void)f;
	switch (n) {
	case SYS_semget:
		if (b < 0 || b > SEMMSL) return -EINVAL;
		return get('s', a, c, sizeof(semset_t) + (size_t)(b > 0 ? b : 1) * sizeof(sem_t_), (unsigned)b);
	case SYS_semop:
		return sem_op(a, (struct sembuf *)b, (unsigned long)c, NULL);
	case SYS_semtimedop:
		return sem_op(a, (struct sembuf *)b, (unsigned long)c, (const struct timespec *)d);
	case SYS_semctl: {
		union semun_ arg;
		arg.buf = (struct semid_ds *)d;
		if ((c & ~0x100L) == SETVAL) arg.val = (int)d;
		return sem_ctl(a, b, c, arg);
	}
	case SYS_msgget:
		return get('m', a, b, sizeof(queue_t), 0);
	case SYS_msgsnd:
		return msg_send(a, (const void *)b, (size_t)c, d);
	case SYS_msgrcv:
		return msg_receive(a, (void *)b, (size_t)c, d, e);
	case SYS_msgctl:
		return msg_ctl(a, b, (struct msqid_ds *)c);
	default:
		return -ENOSYS;
	}
}
