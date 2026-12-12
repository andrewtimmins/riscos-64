/* musl's src/aio/aio.c for RiscOS-64, rewritten (12/12/2026, tfsfeat,
 * Doc.Plans.FSFeatures 1.4) on the kernel's rings (OS_Descriptor &28 and
 * &29): one ring for the task, made at its first request, and one
 * completion thread that reads the ring's completions and finishes each
 * aiocb, rather than a thread for every request.  The requests run on the
 * kernel's ring workers, as many at once as were asked for, so many reads
 * are inside the block layer together.
 *
 * Kept from the threaded version (and from musl): the aiocb's __err and
 * __ret, __aio_fut and aio_suspend (musl's own), sigevent notification
 * (SIGEV_SIGNAL by rt_sigqueueinfo, SIGEV_THREAD on a thread of its own),
 * __aio_fail for lio_listio, and the errors POSIX asks for: a bad
 * descriptor is the request's error (the kernel completes it with
 * BadDescriptor, EBADF), an aio_reqprio other than 0 is EINVAL.
 * Ordering: a write to a descriptor that is not seekable or is O_APPEND,
 * and every fsync, is IOSQE_IO_DRAIN, so it starts after everything
 * before it and before everything after, which is at least the order
 * POSIX asks for; everything else is unordered.
 *
 * aio_cancel: ASYNC_CANCEL for each request asked about; one not started
 * ends ECANCELED (AIO_CANCELED), one started runs to its end
 * (AIO_NOTCANCELED), none outstanding is AIO_ALLDONE.  close waits for
 * the descriptor's requests, cancelling those not started. */

#include <aio.h>
#include <pthread.h>
#include <limits.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include "syscall.h"
#include "atomic.h"
#include "pthread_impl.h"
#include "aio_impl.h"
#include "../../riscos/riscos.h"

#define malloc __libc_malloc
#define calloc __libc_calloc
#define free __libc_free

#define OS_DESCRIPTOR 0x87ul
#define RING_ENTRIES  256u
#define OP_READ  22
#define OP_WRITE 23
#define OP_FSYNC 3
#define OP_CANCEL 14
#define DRAIN 2u
#define ERR_CANCELLED 0x56A
#define ERR_RUNNING   0x56B

struct sqe {
	uint8_t opcode, flags;
	uint16_t ioprio;
	int32_t fd;
	uint64_t off, addr;
	uint32_t len, op_flags;
	uint64_t user_data, pad[3];
};

struct cqe {
	uint64_t user_data;
	int32_t res;
	uint32_t flags;
};

/* A cancel's own completion, waited for by aio_cancel: user_data is its
 * address with bit 0 set. */
struct cancel_wait {
	volatile int done;
	int res;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int ring_fd = -1, ring_failed;
static unsigned char *block;
static volatile uint32_t *sq_head, *sq_tail, *cq_head, *cq_tail;
static uint32_t sq_mask, sq_entries, cq_mask;
static struct sqe *sqes;
static struct cqe *cqes;
static struct aiocb *outstanding;     /* every aiocb in the ring, by __next/__prev */
volatile int __aio_fut;

static uint32_t ld32(volatile uint32_t *p)
{
	return __atomic_load_n(p, __ATOMIC_ACQUIRE);
}

static long ring_call(long r0, long r1, long r2, long r3, long r4, long r5, long *out0)
{
	long r[10] = { r0, r1, r2, r3, r4, r5 };
	long e = __riscos_call(OS_DESCRIPTOR, r);
	if (e < 0) return e;
	if (out0) *out0 = r[0];
	return 0;
}

static int errno_of(int32_t res)
{
	unsigned number = (unsigned)(-res);
	long e = __riscos_error(&number);
	return e < 0 ? (int)-e : EIO;
}

static void notify(struct aiocb *cb);

static void finish(struct aiocb *cb, int32_t res)
{
	pthread_mutex_lock(&lock);
	if (cb->__next) ((struct aiocb *)cb->__next)->__prev = cb->__prev;
	if (cb->__prev) ((struct aiocb *)cb->__prev)->__next = cb->__next;
	else if (outstanding == cb) outstanding = cb->__next;
	cb->__next = cb->__prev = 0;
	pthread_mutex_unlock(&lock);

	cb->__ret = res >= 0 ? res : -1;
	if (a_swap(&cb->__err, res >= 0 ? 0 : errno_of(res)) != EINPROGRESS)
		__wake(&cb->__err, -1, 1);
	if (a_swap(&__aio_fut, 0))
		__wake(&__aio_fut, -1, 1);
	notify(cb);
}

static void *completer(void *unused)
{
	(void)unused;
	for (;;) {
		uint32_t head = *cq_head, tail = ld32(cq_tail);
		if (head == tail) {
			__wait((volatile int *)cq_tail, 0, (int)tail, 1);
			continue;
		}
		struct cqe c = cqes[head & cq_mask];
		a_store((volatile int *)cq_head, (int)(head + 1));
		if (c.user_data & 1) {
			struct cancel_wait *w = (void *)(uintptr_t)(c.user_data & ~(uint64_t)1);
			w->res = c.res;
			a_store(&w->done, 1);
			__wake(&w->done, -1, 1);
		} else if (c.user_data) {
			finish((void *)(uintptr_t)c.user_data, c.res);
		}
	}
	return 0;
}

/* The task's ring and its completion thread, made once; under lock. */
static int ring_ready(void)
{
	long size = 0, fd = -1;
	pthread_attr_t a;
	pthread_t td;
	sigset_t all, was;

	if (ring_fd >= 0) return 0;
	if (ring_failed) return -1;
	{
		long r[10] = { 40, 0, RING_ENTRIES, 0, -1 };
		if (__riscos_call(OS_DESCRIPTOR, r) < 0) goto fail;
		size = r[1];
	}
	if (!(block = calloc(1, size))) goto fail;
	if (ring_call(40, (long)block, RING_ENTRIES, 0, -1, 0, &fd) < 0) {
		free(block);
		block = 0;
		goto fail;
	}
	sq_head = (void *)(block + 0);
	sq_tail = (void *)(block + 4);
	sq_mask = *(uint32_t *)(block + 8);
	sq_entries = *(uint32_t *)(block + 12);
	cq_head = (void *)(block + 24);
	cq_tail = (void *)(block + 28);
	cq_mask = *(uint32_t *)(block + 32);
	sqes = (void *)(block + 64);
	cqes = (void *)(block + 64 + sq_entries * sizeof(struct sqe));
	ring_fd = (int)fd;

	pthread_attr_init(&a);
	pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
	pthread_attr_setstacksize(&a, 16384);
	sigfillset(&all);
	pthread_sigmask(SIG_BLOCK, &all, &was);
	int err = pthread_create(&td, &a, completer, 0);
	pthread_sigmask(SIG_SETMASK, &was, 0);
	if (err) {
		__syscall(SYS_close, ring_fd);
		ring_fd = -1;
		free(block);
		block = 0;
		goto fail;
	}
	return 0;
fail:
	errno = EAGAIN;
	return -1;
}

/* One entry queued and handed in, under lock: 0, or -1 with errno
 * (EAGAIN when the ring is full). */
static int queue(int op, int fd, uint64_t addr, uint32_t len, uint64_t off, unsigned flags,
                 uint32_t op_flags, uint64_t data)
{
	uint32_t tail = *sq_tail;
	struct sqe *s;
	long taken = 0;

	if (tail - ld32(sq_head) >= sq_entries) {
		errno = EAGAIN;
		return -1;
	}
	s = &sqes[tail & sq_mask];
	memset(s, 0, sizeof *s);
	s->opcode = (uint8_t)op;
	s->flags = (uint8_t)flags;
	s->fd = fd;
	s->addr = addr;
	s->len = len;
	s->off = off;
	s->op_flags = op_flags;
	s->user_data = data;
	a_store((volatile int *)sq_tail, (int)(tail + 1));
	if (ring_call(41, ring_fd, 1, 0, 0, -1, &taken) < 0 || taken != 1) {
		/* Not taken: the kernel has not read it, so it is withdrawn. */
		a_store((volatile int *)sq_tail, (int)tail);
		errno = EAGAIN;
		return -1;
	}
	return 0;
}

struct fail_note {
	void (*fn)(union sigval);
	union sigval val;
};

static void *note_thread(void *p)
{
	struct fail_note n = *(struct fail_note *)p;
	free(p);
	n.fn(n.val);
	return 0;
}

static int notify_thread(struct aiocb *cb)
{
	struct sigevent sev = cb->aio_sigevent;
	pthread_attr_t a;
	pthread_t td;
	struct fail_note *n = malloc(sizeof *n);

	if (sev.sigev_notify_attributes)
		a = *sev.sigev_notify_attributes;
	else
		pthread_attr_init(&a);
	pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
	if (!n) return -1;
	n->fn = sev.sigev_notify_function;
	n->val = sev.sigev_value;
	if (pthread_create(&td, &a, note_thread, n)) {
		free(n);
		return -1;
	}
	return 0;
}

static void notify(struct aiocb *cb)
{
	struct sigevent sev = cb->aio_sigevent;

	if (sev.sigev_notify == SIGEV_SIGNAL) {
		siginfo_t si = {
			.si_signo = sev.sigev_signo,
			.si_value = sev.sigev_value,
			.si_code = SI_ASYNCIO,
			.si_pid = getpid(),
			.si_uid = getuid()
		};
		__syscall(SYS_rt_sigqueueinfo, si.si_pid, si.si_signo, &si);
	}
	if (sev.sigev_notify == SIGEV_THREAD)
		(void)notify_thread(cb);
}

hidden int __aio_fail(struct aiocb *cb, int err)
{
	cb->__ret = -1;
	a_store(&cb->__err, err);
	if (a_swap(&__aio_fut, 0))
		__wake(&__aio_fut, -1, 1);
	if (cb->aio_sigevent.sigev_notify == SIGEV_THREAD) {
		if (notify_thread(cb)) {
			cb->__err = errno = EAGAIN;
			return -1;
		}
	} else
		notify(cb);
	return 0;
}

static int submit(struct aiocb *cb, int op)
{
	int fd = cb->aio_fildes, kind, flags = 0, ret;
	uint64_t off = (uint64_t)cb->aio_offset;
	sigset_t all, was;

	if (op == LIO_READ || op == LIO_WRITE) {
		if (fd < 0 || fcntl(fd, F_GETFD) < 0)
			return __aio_fail(cb, EBADF);
		if (cb->aio_reqprio != 0) {
			cb->__ret = -1;
			cb->__err = errno = EINVAL;
			return -1;
		}
		/* Not seekable (a pipe, a socket): at its position, in order;
		 * O_APPEND: at the end, in order. */
		if (lseek(fd, 0, SEEK_CUR) < 0) {
			off = (uint64_t)-1;
			flags = DRAIN;
		} else if (op == LIO_WRITE && (fcntl(fd, F_GETFL) & O_APPEND)) {
			flags = DRAIN;
		}
		kind = op == LIO_READ ? OP_READ : OP_WRITE;
	} else {
		if (fd < 0 || fcntl(fd, F_GETFD) < 0) {
			errno = EBADF;
			return -1;
		}
		kind = OP_FSYNC;
		flags = DRAIN;                  /* after the writes before it */
	}

	sigfillset(&all);
	pthread_sigmask(SIG_BLOCK, &all, &was);
	pthread_mutex_lock(&lock);
	if ((ret = ring_ready()) == 0) {
		cb->__err = EINPROGRESS;
		cb->__ret = 0;
		cb->__prev = 0;
		cb->__next = outstanding;
		if (outstanding) outstanding->__prev = cb;
		outstanding = cb;
		ret = queue(kind, fd, (uint64_t)(uintptr_t)cb->aio_buf,
		            kind == OP_FSYNC ? 0 : (uint32_t)(cb->aio_nbytes > UINT32_MAX ? UINT32_MAX : cb->aio_nbytes),
		            kind == OP_FSYNC ? 0 : off, flags,
		            kind == OP_FSYNC && op == O_DSYNC ? 1u : 0u, (uint64_t)(uintptr_t)cb);
		if (ret) {
			outstanding = cb->__next;
			if (outstanding) outstanding->__prev = 0;
			cb->__next = 0;
			cb->__ret = -1;
			cb->__err = EAGAIN;
		}
	}
	pthread_mutex_unlock(&lock);
	pthread_sigmask(SIG_SETMASK, &was, 0);
	return ret;
}

int aio_read(struct aiocb *cb)
{
	return submit(cb, LIO_READ);
}

int aio_write(struct aiocb *cb)
{
	return submit(cb, LIO_WRITE);
}

int aio_fsync(int op, struct aiocb *cb)
{
	if (op != O_SYNC && op != O_DSYNC) {
		errno = EINVAL;
		return -1;
	}
	return submit(cb, op);
}

ssize_t aio_return(struct aiocb *cb)
{
	return cb->__ret;
}

int aio_error(const struct aiocb *cb)
{
	a_barrier();
	return cb->__err & 0x7fffffff;
}

/* Waits for cb's completion, its __err no longer EINPROGRESS. */
static void wait_done(struct aiocb *cb)
{
	int e;
	a_cas(&cb->__err, EINPROGRESS, EINPROGRESS|0x80000000);
	while ((e = cb->__err) == (EINPROGRESS|0x80000000))
		__wait(&cb->__err, 0, e, 1);
}

static int cancel(int fd, struct aiocb *only, int closing)
{
	sigset_t all, was;
	int ret = AIO_ALLDONE;

	if (only && fd != only->aio_fildes) {
		errno = EINVAL;
		return -1;
	}
	if (fd < 0 || fcntl(fd, F_GETFD) < 0) {
		errno = EBADF;
		return -1;
	}
	sigfillset(&all);
	pthread_sigmask(SIG_BLOCK, &all, &was);
	for (;;) {
		struct aiocb *cb = 0;
		struct cancel_wait w = { 0, 0 };
		int queued;

		/* The next of fd's requests not yet asked about. */
		pthread_mutex_lock(&lock);
		for (struct aiocb *p = outstanding; p; p = p->__next)
			if (p->aio_fildes == fd && (!only || p == only) && p->__td == 0) {
				cb = p;
				break;
			}
		if (!cb) {
			pthread_mutex_unlock(&lock);
			break;
		}
		cb->__td = cb;                  /* asked about */
		queued = queue(OP_CANCEL, -1, 0, 0, (uint64_t)(uintptr_t)cb, 0, 0,
		               (uint64_t)(uintptr_t)&w | 1u) == 0;
		pthread_mutex_unlock(&lock);
		if (queued)
			while (!ld32((volatile uint32_t *)&w.done))
				__wait(&w.done, 0, 0, 1);
		if (queued && w.res == 0) {
			wait_done(cb);          /* it ends ECANCELED */
			if (ret == AIO_ALLDONE) ret = AIO_CANCELED;
		} else if (queued && w.res == -ERR_RUNNING) {
			if (closing) wait_done(cb);
			ret = AIO_NOTCANCELED;
		} else if (!queued) {
			wait_done(cb);
			ret = AIO_NOTCANCELED;
		}
		/* Not found: it completed meanwhile. */
	}
	/* Those asked about and still running carry on; the mark goes. */
	pthread_mutex_lock(&lock);
	for (struct aiocb *p = outstanding; p; p = p->__next)
		if (p->aio_fildes == fd) p->__td = 0;
	pthread_mutex_unlock(&lock);
	pthread_sigmask(SIG_SETMASK, &was, 0);
	return ret;
}

int aio_cancel(int fd, struct aiocb *cb)
{
	return cancel(fd, cb, 0);
}

int __aio_close(int fd)
{
	a_barrier();
	if (ring_fd >= 0 && fd != ring_fd) {
		int any = 0;
		pthread_mutex_lock(&lock);
		for (struct aiocb *p = outstanding; p; p = p->__next)
			if (p->aio_fildes == fd) any = 1;
		pthread_mutex_unlock(&lock);
		if (any) (void)cancel(fd, 0, 1);
	}
	return fd;
}

void __aio_atfork(int who)
{
	if (who < 0) {
		pthread_mutex_lock(&lock);
		return;
	}
	if (who == 0) {
		pthread_mutex_unlock(&lock);
		return;
	}
	/* The child: the kernel gave it no ring (it is its parent's), and no
	 * requests; it makes its own at its first. */
	ring_fd = -1;
	ring_failed = 0;
	block = 0;
	outstanding = 0;
	pthread_mutex_init(&lock, 0);
}
