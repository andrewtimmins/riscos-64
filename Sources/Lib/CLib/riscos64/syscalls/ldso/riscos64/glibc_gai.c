/* glibc's front door: asynchronous name lookup (getaddrinfo_a, gai_error,
 * gai_suspend, gai_cancel), which Emacs (emacs-pgtk, the Wayland one),
 * NeoMutt and x3270 import (Doc.Plans.DebianApps-Compat, the catalogue
 * sweep of 25/11/2026).  Written from glibc's manual and getaddrinfo_a(3):
 * nothing of glibc's code.  In libc.so only (ldso/riscos64).
 *
 * Each GAI_NOWAIT batch is looked up by one detached thread, request by
 * request, with getaddrinfo; GAI_WAIT looks them up in the caller.  A
 * request already being looked up cannot be cancelled (EAI_NOTCANCELED),
 * as glibc says of one its helper thread has started. */

#define _GNU_SOURCE
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* glibc's <netdb.h> layout (musl has none of this; a glibc host's has,
 * for the host test). */
#ifndef __GLIBC__
struct gaicb {
	const char *ar_name;
	const char *ar_service;
	const struct addrinfo *ar_request;
	struct addrinfo *ar_result;
	int __return;
	int __glibc_reserved[5];
};
#define GAI_WAIT 0
#define GAI_NOWAIT 1
#endif
#ifndef EAI_INPROGRESS
#define EAI_INPROGRESS -100
#define EAI_CANCELED -101
#define EAI_NOTCANCELED -102
#define EAI_ALLDONE -103
#define EAI_INTR -104
#endif

/* One lock and one condition for every request: gai_suspend waits on it,
 * and each finished request wakes it. */
static pthread_mutex_t gai_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gai_done = PTHREAD_COND_INITIALIZER;

struct batch {
	struct gaicb **list;
	int n;
	struct sigevent ev;
	int notify;
};

static void lookup(struct gaicb *g)
{
	struct addrinfo *res = 0;
	int r = getaddrinfo(g->ar_name, g->ar_service, g->ar_request, &res);
	pthread_mutex_lock(&gai_lock);
	g->ar_result = r ? 0 : res;
	g->__return = r;
	pthread_cond_broadcast(&gai_done);
	pthread_mutex_unlock(&gai_lock);
}

static void notify(const struct sigevent *ev)
{
	if (ev->sigev_notify == SIGEV_SIGNAL)
		sigqueue(getpid(), ev->sigev_signo, ev->sigev_value);
	else if (ev->sigev_notify == SIGEV_THREAD && ev->sigev_notify_function)
		ev->sigev_notify_function(ev->sigev_value);
}

static void *worker(void *arg)
{
	struct batch *b = arg;
	for (int i = 0; i < b->n; i++)
		if (b->list[i])
			lookup(b->list[i]);
	if (b->notify)
		notify(&b->ev);
	free(b->list);
	free(b);
	return 0;
}

int getaddrinfo_a(int mode, struct gaicb *list[], int n, struct sigevent *sevp)
{
	if (mode != GAI_WAIT && mode != GAI_NOWAIT) {
		errno = EINVAL;
		return EAI_SYSTEM;
	}
	if (n < 0) {
		errno = EINVAL;
		return EAI_SYSTEM;
	}
	pthread_mutex_lock(&gai_lock);
	for (int i = 0; i < n; i++)
		if (list[i]) {
			list[i]->__return = EAI_INPROGRESS;
			list[i]->ar_result = 0;
		}
	pthread_mutex_unlock(&gai_lock);
	if (mode == GAI_WAIT) {
		for (int i = 0; i < n; i++)
			if (list[i])
				lookup(list[i]);
		return 0;
	}
	struct batch *b = calloc(1, sizeof *b);
	if (!b)
		return EAI_MEMORY;
	b->list = malloc((n ? n : 1) * sizeof *b->list);
	if (!b->list) {
		free(b);
		return EAI_MEMORY;
	}
	memcpy(b->list, list, n * sizeof *list);
	b->n = n;
	if (sevp && sevp->sigev_notify != SIGEV_NONE) {
		b->ev = *sevp;
		b->notify = 1;
	}
	pthread_t t;
	pthread_attr_t a;
	pthread_attr_init(&a);
	pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
	int e = pthread_create(&t, &a, worker, b);
	pthread_attr_destroy(&a);
	if (e) {
		free(b->list);
		free(b);
		pthread_mutex_lock(&gai_lock);
		for (int i = 0; i < n; i++)
			if (list[i])
				list[i]->__return = EAI_AGAIN;
		pthread_mutex_unlock(&gai_lock);
		return EAI_AGAIN;
	}
	return 0;
}

int gai_error(struct gaicb *req)
{
	pthread_mutex_lock(&gai_lock);
	int r = req->__return;
	pthread_mutex_unlock(&gai_lock);
	return r;
}

int gai_cancel(struct gaicb *req)
{
	/* Once queued a request is its thread's: finished, or not cancelled. */
	return gai_error(req) == EAI_INPROGRESS ? EAI_NOTCANCELED : EAI_ALLDONE;
}

int gai_suspend(const struct gaicb *const list[], int n, const struct timespec *timeout)
{
	struct timespec end;
	if (timeout) {
		clock_gettime(CLOCK_REALTIME, &end);
		end.tv_sec += timeout->tv_sec;
		end.tv_nsec += timeout->tv_nsec;
		if (end.tv_nsec >= 1000000000L) {
			end.tv_sec++;
			end.tv_nsec -= 1000000000L;
		}
	}
	int r = 0;
	pthread_mutex_lock(&gai_lock);
	for (;;) {
		int any = 0, pending = 0;
		for (int i = 0; i < n; i++) {
			if (!list[i])
				continue;
			any = 1;
			if (list[i]->__return == EAI_INPROGRESS)
				pending = 1;
			else
				goto out;   /* one has finished */
		}
		if (!any || !pending) {
			r = EAI_ALLDONE;
			break;
		}
		int e = timeout ? pthread_cond_timedwait(&gai_done, &gai_lock, &end)
		                : pthread_cond_wait(&gai_done, &gai_lock);
		if (e == ETIMEDOUT) {
			r = EAI_AGAIN;
			break;
		}
	}
out:
	pthread_mutex_unlock(&gai_lock);
	return r;
}
