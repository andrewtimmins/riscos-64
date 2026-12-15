/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* The main loops of the PulseAudio client interface: pa_mainloop (poll),
 * pa_threaded_mainloop (pa_mainloop on its own thread, with the lock and
 * condition programs use), pa_signal and pa_mainloop_api_once.  Written
 * from the interface's documented behaviour; RiscOS-64's own. */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pulse.h"

typedef int (*pa_poll_func)(struct pollfd *ufds, unsigned long nfds, int timeout, void *userdata);

struct pa_io_event {
  struct pa_mainloop      *m;
  struct pa_io_event      *next;
  int                      fd, dead;
  pa_io_event_flags_t      events;
  pa_io_event_cb_t         cb;
  pa_io_event_destroy_cb_t destroy;
  void                    *userdata;
  struct pollfd           *pfd;
};

struct pa_time_event {
  struct pa_mainloop        *m;
  struct pa_time_event      *next;
  int                        dead, enabled;
  pa_usec_t                  when;        /* the monotonic clock's */
  struct timeval             tv;          /* as given */
  pa_time_event_cb_t         cb;
  pa_time_event_destroy_cb_t destroy;
  void                      *userdata;
};

struct pa_defer_event {
  struct pa_mainloop         *m;
  struct pa_defer_event      *next;
  int                         dead, enabled;
  pa_defer_event_cb_t         cb;
  pa_defer_event_destroy_cb_t destroy;
  void                       *userdata;
};

typedef struct pa_mainloop {
  pa_mainloop_api  api;
  pa_io_event     *ios;
  pa_time_event   *times;
  pa_defer_event  *defers;
  int              n_dead;
  struct pollfd   *pollfds;
  unsigned         n_pollfds, cap_pollfds;
  int              timeout;
  int              wake[2];
  int              quit, retval;
  int              state;                 /* 0 idle, 1 prepared, 2 polled */
  int              n_ready;
  pa_poll_func     poll_func;
  void            *poll_userdata;
} pa_mainloop;

/* The wall clock's time tv (or the monotonic clock's, PA_TIMEVAL_RTCLOCK
 * set) as a monotonic deadline. */
static pa_usec_t deadline(const struct timeval *tv)
{
  pa_usec_t t;
  struct timeval now;
  pa_usec_t wall;

  if (tv == NULL)
    return PA_USEC_INVALID;
  t = (pa_usec_t)tv->tv_sec * PA_USEC_PER_SEC + (pa_usec_t)(tv->tv_usec & ~PA_TIMEVAL_RTCLOCK);
  if (tv->tv_usec & PA_TIMEVAL_RTCLOCK)
    return t;
  gettimeofday(&now, NULL);
  wall = (pa_usec_t)now.tv_sec * PA_USEC_PER_SEC + (pa_usec_t)now.tv_usec;
  return t > wall ? pa_rtclock_now() + (t - wall) : pa_rtclock_now();
}

/* --- the api's entries ------------------------------------------------------------ */

/* Any change to the events from outside the loop's own dispatch (another
 * thread, under a threaded main loop's lock) must end a poll that was
 * started without it, as PulseAudio's main loop does. */
static void wake(pa_mainloop *m)
{
  char c = 0;
  if (m->wake[1] >= 0 && m->state == 1)
    (void)!write(m->wake[1], &c, 1);
}

static pa_io_event *ml_io_new(pa_mainloop_api *a, int fd, pa_io_event_flags_t events,
                              pa_io_event_cb_t cb, void *userdata)
{
  pa_mainloop *m = a->userdata;
  pa_io_event *e = pa_xmalloc0(sizeof *e);
  e->m = m;
  e->fd = fd;
  e->events = events;
  e->cb = cb;
  e->userdata = userdata;
  e->next = m->ios;
  m->ios = e;
  wake(m);
  return e;
}

static void ml_io_enable(pa_io_event *e, pa_io_event_flags_t events)
{
  e->events = events;
  wake(e->m);
}

static void ml_io_free(pa_io_event *e)
{
  if (!e->dead) {
    e->dead = 1;
    e->m->n_dead++;
    if (e->destroy)
      e->destroy(&e->m->api, e, e->userdata);
  }
}

static void ml_io_set_destroy(pa_io_event *e, pa_io_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static pa_time_event *ml_time_new(pa_mainloop_api *a, const struct timeval *tv,
                                  pa_time_event_cb_t cb, void *userdata)
{
  pa_mainloop   *m = a->userdata;
  pa_time_event *e = pa_xmalloc0(sizeof *e);
  e->m = m;
  e->cb = cb;
  e->userdata = userdata;
  e->enabled = tv != NULL;
  if (tv != NULL) {
    e->tv = *tv;
    e->when = deadline(tv);
  }
  e->next = m->times;
  m->times = e;
  wake(m);
  return e;
}

static void ml_time_restart(pa_time_event *e, const struct timeval *tv)
{
  e->enabled = tv != NULL;
  if (tv != NULL) {
    e->tv = *tv;
    e->when = deadline(tv);
  }
  wake(e->m);
}

static void ml_time_free(pa_time_event *e)
{
  if (!e->dead) {
    e->dead = 1;
    e->enabled = 0;
    e->m->n_dead++;
    if (e->destroy)
      e->destroy(&e->m->api, e, e->userdata);
  }
}

static void ml_time_set_destroy(pa_time_event *e, pa_time_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static pa_defer_event *ml_defer_new(pa_mainloop_api *a, pa_defer_event_cb_t cb, void *userdata)
{
  pa_mainloop    *m = a->userdata;
  pa_defer_event *e = pa_xmalloc0(sizeof *e);
  e->m = m;
  e->cb = cb;
  e->userdata = userdata;
  e->enabled = 1;
  e->next = m->defers;
  m->defers = e;
  wake(m);
  return e;
}

static void ml_defer_enable(pa_defer_event *e, int b)
{
  e->enabled = b;
  if (b)
    wake(e->m);
}

static void ml_defer_free(pa_defer_event *e)
{
  if (!e->dead) {
    e->dead = 1;
    e->enabled = 0;
    e->m->n_dead++;
    if (e->destroy)
      e->destroy(&e->m->api, e, e->userdata);
  }
}

static void ml_defer_set_destroy(pa_defer_event *e, pa_defer_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static void ml_quit(pa_mainloop_api *a, int retval)
{
  pa_mainloop *m = a->userdata;
  m->quit = 1;
  m->retval = retval;
  if (m->wake[1] >= 0) {
    char c = 0;
    (void)!write(m->wake[1], &c, 1);
  }
}

static const pa_mainloop_api ml_api = {
  NULL, ml_io_new, ml_io_enable, ml_io_free, ml_io_set_destroy, ml_time_new, ml_time_restart,
  ml_time_free, ml_time_set_destroy, ml_defer_new, ml_defer_enable, ml_defer_free,
  ml_defer_set_destroy, ml_quit
};

/* --- pa_mainloop ----------------------------------------------------------------- */

EXPORT pa_mainloop *pa_mainloop_new(void)
{
  pa_mainloop *m = pa_xmalloc0(sizeof *m);
  m->api = ml_api;
  m->api.userdata = m;
  if (pipe(m->wake) != 0) {
    m->wake[0] = m->wake[1] = -1;
  } else {
    for (int i = 0; i < 2; i++) {
      fcntl(m->wake[i], F_SETFL, fcntl(m->wake[i], F_GETFL) | O_NONBLOCK);
      fcntl(m->wake[i], F_SETFD, FD_CLOEXEC);
    }
  }
  return m;
}

static void collect(pa_mainloop *m, int all)
{
  pa_io_event **i;
  pa_time_event **t;
  pa_defer_event **d;

  if (m->n_dead == 0 && !all)
    return;
  for (i = &m->ios; *i != NULL;) {
    pa_io_event *e = *i;
    if (all && !e->dead) {
      e->dead = 1;
      if (e->destroy)
        e->destroy(&m->api, e, e->userdata);
    }
    if (e->dead) {
      *i = e->next;
      pa_xfree(e);
    } else
      i = &e->next;
  }
  for (t = &m->times; *t != NULL;) {
    pa_time_event *e = *t;
    if (all && !e->dead) {
      e->dead = 1;
      if (e->destroy)
        e->destroy(&m->api, e, e->userdata);
    }
    if (e->dead) {
      *t = e->next;
      pa_xfree(e);
    } else
      t = &e->next;
  }
  for (d = &m->defers; *d != NULL;) {
    pa_defer_event *e = *d;
    if (all && !e->dead) {
      e->dead = 1;
      if (e->destroy)
        e->destroy(&m->api, e, e->userdata);
    }
    if (e->dead) {
      *d = e->next;
      pa_xfree(e);
    } else
      d = &e->next;
  }
  m->n_dead = 0;
}

EXPORT void pa_mainloop_free(pa_mainloop *m)
{
  if (m == NULL)
    return;
  collect(m, 1);
  if (m->wake[0] >= 0) {
    close(m->wake[0]);
    close(m->wake[1]);
  }
  pa_xfree(m->pollfds);
  pa_xfree(m);
}

EXPORT pa_mainloop_api *pa_mainloop_get_api(pa_mainloop *m)
{
  return &m->api;
}

EXPORT void pa_mainloop_set_poll_func(pa_mainloop *m, pa_poll_func poll_func, void *userdata)
{
  m->poll_func = poll_func;
  m->poll_userdata = userdata;
}

EXPORT void pa_mainloop_wakeup(pa_mainloop *m)
{
  char c = 0;
  if (m->wake[1] >= 0)
    (void)!write(m->wake[1], &c, 1);
}

EXPORT void pa_mainloop_quit(pa_mainloop *m, int retval)
{
  ml_quit(&m->api, retval);
}

EXPORT int pa_mainloop_get_retval(const pa_mainloop *m)
{
  return m->retval;
}

static int any_defer(pa_mainloop *m)
{
  for (pa_defer_event *e = m->defers; e != NULL; e = e->next)
    if (e->enabled && !e->dead)
      return 1;
  return 0;
}

EXPORT int pa_mainloop_prepare(pa_mainloop *m, int timeout)
{
  unsigned n = 1;
  pa_usec_t now, soonest = PA_USEC_INVALID;

  if (m->quit)
    return -2;
  collect(m, 0);
  for (pa_io_event *e = m->ios; e != NULL; e = e->next)
    n++;
  if (n > m->cap_pollfds) {
    m->cap_pollfds = n + 8;
    m->pollfds = pa_xrealloc(m->pollfds, sizeof(struct pollfd) * m->cap_pollfds);
  }
  m->n_pollfds = 0;
  m->pollfds[m->n_pollfds].fd = m->wake[0];
  m->pollfds[m->n_pollfds].events = POLLIN;
  m->pollfds[m->n_pollfds++].revents = 0;
  for (pa_io_event *e = m->ios; e != NULL; e = e->next) {
    struct pollfd *p = &m->pollfds[m->n_pollfds++];
    p->fd = e->fd;
    p->events = (short)(((e->events & PA_IO_EVENT_INPUT) ? POLLIN : 0) |
                        ((e->events & PA_IO_EVENT_OUTPUT) ? POLLOUT : 0));
    p->revents = 0;
    e->pfd = p;
  }
  if (any_defer(m)) {
    m->timeout = 0;
  } else {
    for (pa_time_event *e = m->times; e != NULL; e = e->next)
      if (e->enabled && !e->dead && e->when < soonest)
        soonest = e->when;
    m->timeout = timeout;
    if (soonest != PA_USEC_INVALID) {
      int t;
      now = pa_rtclock_now();
      t = soonest <= now ? 0 : (int)((soonest - now + 999) / 1000);
      if (m->timeout < 0 || t < m->timeout)
        m->timeout = t;
    }
  }
  m->state = 1;
  return 0;
}

EXPORT int pa_mainloop_poll(pa_mainloop *m)
{
  int r;
  if (m->quit)
    return -2;
  if (m->state != 1)
    return -1;
  if (m->poll_func != NULL)
    r = m->poll_func(m->pollfds, m->n_pollfds, m->timeout, m->poll_userdata);
  else
    r = poll(m->pollfds, m->n_pollfds, m->timeout);
  if (r < 0) {
    if (getenv("RISCOS_PULSE_DEBUG"))
      fprintf(stderr, "libpulse: poll %u fds, timeout %d: errno %d\n", m->n_pollfds, m->timeout, errno);
    r = 0;                                /* EINTR, or anything else: go round again */
  }
  m->n_ready = r;
  m->state = 2;
  return r;
}

EXPORT int pa_mainloop_dispatch(pa_mainloop *m)
{
  int n = 0;
  pa_usec_t now;

  if (m->quit)
    return -2;
  if (m->state != 2)
    return -1;
  m->state = 0;
  if (m->pollfds[0].revents) {
    char buf[64];
    while (read(m->wake[0], buf, sizeof buf) > 0)
      ;
  }
  for (pa_defer_event *e = m->defers; e != NULL && !m->quit; e = e->next)
    if (e->enabled && !e->dead) {
      e->cb(&m->api, e, e->userdata);
      n++;
    }
  now = pa_rtclock_now();
  for (pa_time_event *e = m->times; e != NULL && !m->quit; e = e->next)
    if (e->enabled && !e->dead && e->when <= now) {
      struct timeval tv = e->tv;
      e->enabled = 0;
      e->cb(&m->api, e, &tv, e->userdata);
      n++;
    }
  for (pa_io_event *e = m->ios; e != NULL && !m->quit; e = e->next)
    if (!e->dead && e->pfd != NULL && e->pfd->revents) {
      short r = e->pfd->revents;
      pa_io_event_flags_t f = (pa_io_event_flags_t)(((r & POLLIN) ? PA_IO_EVENT_INPUT : 0) |
                                                    ((r & POLLOUT) ? PA_IO_EVENT_OUTPUT : 0) |
                                                    ((r & POLLHUP) ? PA_IO_EVENT_HANGUP : 0) |
                                                    ((r & (POLLERR | POLLNVAL)) ? PA_IO_EVENT_ERROR : 0));
      e->pfd->revents = 0;
      e->cb(&m->api, e, e->fd, f, e->userdata);
      n++;
    }
  for (pa_io_event *e = m->ios; e != NULL; e = e->next)
    e->pfd = NULL;
  return m->quit ? -2 : n;
}

EXPORT int pa_mainloop_iterate(pa_mainloop *m, int block, int *retval)
{
  int r;
  if ((r = pa_mainloop_prepare(m, block ? -1 : 0)) < 0 || (r = pa_mainloop_poll(m)) < 0 ||
      (r = pa_mainloop_dispatch(m)) < 0) {
    if (r == -2 && retval != NULL)
      *retval = m->retval;
    return r;
  }
  return r;
}

EXPORT int pa_mainloop_run(pa_mainloop *m, int *retval)
{
  int r;
  while ((r = pa_mainloop_iterate(m, 1, retval)) >= 0)
    ;
  if (getenv("RISCOS_PULSE_DEBUG"))
    fprintf(stderr, "libpulse: main loop ends: %d (quit %d, state %d, errno %d)\n", r, m->quit, m->state, errno);
  return r == -2 ? 0 : -1;
}

/* --- pa_mainloop_api_once ---------------------------------------------------------- */

typedef struct {
  void (*cb)(pa_mainloop_api *m, void *userdata);
  void *userdata;
} once_t;

static void once_run(pa_mainloop_api *a, pa_defer_event *e, void *userdata)
{
  once_t *o = userdata;
  o->cb(a, o->userdata);
  a->defer_free(e);
}

static void once_free(pa_mainloop_api *a, pa_defer_event *e, void *userdata)
{
  (void)a;
  (void)e;
  pa_xfree(userdata);
}

EXPORT void pa_mainloop_api_once(pa_mainloop_api *m, void (*callback)(pa_mainloop_api *m, void *userdata),
                                 void *userdata)
{
  once_t *o = pa_xmalloc(sizeof *o);
  pa_defer_event *e;
  o->cb = callback;
  o->userdata = userdata;
  e = m->defer_new(m, once_run, o);
  m->defer_set_destroy(e, once_free);
}

/* --- pa_threaded_mainloop ----------------------------------------------------------- */

typedef struct pa_threaded_mainloop {
  pa_mainloop    *m;
  pthread_mutex_t mutex;
  pthread_cond_t  cond, accept_cond;
  pthread_t       thread;
  int             running, n_waiting_for_accept, accepted;
} pa_threaded_mainloop;

static int tml_poll(struct pollfd *ufds, unsigned long nfds, int timeout, void *userdata)
{
  pa_threaded_mainloop *t = userdata;
  int r;
  pthread_mutex_unlock(&t->mutex);
  r = poll(ufds, nfds, timeout);
  pthread_mutex_lock(&t->mutex);
  return r;
}

EXPORT pa_threaded_mainloop *pa_threaded_mainloop_new(void)
{
  pa_threaded_mainloop *t = pa_xmalloc0(sizeof *t);
  pthread_mutexattr_t a;
  t->m = pa_mainloop_new();
  pthread_mutexattr_init(&a);
  pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
  pthread_mutex_init(&t->mutex, &a);
  pthread_mutexattr_destroy(&a);
  pthread_cond_init(&t->cond, NULL);
  pthread_cond_init(&t->accept_cond, NULL);
  pa_mainloop_set_poll_func(t->m, tml_poll, t);
  return t;
}

static void *tml_thread(void *arg)
{
  pa_threaded_mainloop *t = arg;
  sigset_t s;
  sigfillset(&s);
  pthread_sigmask(SIG_BLOCK, &s, NULL);
  pthread_mutex_lock(&t->mutex);
  pa_mainloop_run(t->m, NULL);
  pthread_mutex_unlock(&t->mutex);
  return NULL;
}

EXPORT int pa_threaded_mainloop_start(pa_threaded_mainloop *t)
{
  if (t->running)
    return -1;
  t->m->quit = 0;
  if (pthread_create(&t->thread, NULL, tml_thread, t) != 0)
    return -1;
  t->running = 1;
  return 0;
}

EXPORT int pa_threaded_mainloop_in_thread(pa_threaded_mainloop *t)
{
  return t->running && pthread_equal(pthread_self(), t->thread);
}

EXPORT void pa_threaded_mainloop_stop(pa_threaded_mainloop *t)
{
  if (!t->running || pa_threaded_mainloop_in_thread(t))
    return;
  pthread_mutex_lock(&t->mutex);
  pa_mainloop_quit(t->m, 0);
  pthread_mutex_unlock(&t->mutex);
  pthread_join(t->thread, NULL);
  t->running = 0;
}

EXPORT void pa_threaded_mainloop_free(pa_threaded_mainloop *t)
{
  if (t == NULL)
    return;
  pa_threaded_mainloop_stop(t);
  pa_mainloop_free(t->m);
  pthread_mutex_destroy(&t->mutex);
  pthread_cond_destroy(&t->cond);
  pthread_cond_destroy(&t->accept_cond);
  pa_xfree(t);
}

EXPORT void pa_threaded_mainloop_lock(pa_threaded_mainloop *t)
{
  pthread_mutex_lock(&t->mutex);
}

EXPORT void pa_threaded_mainloop_unlock(pa_threaded_mainloop *t)
{
  pthread_mutex_unlock(&t->mutex);
}

EXPORT void pa_threaded_mainloop_wait(pa_threaded_mainloop *t)
{
  pthread_cond_wait(&t->cond, &t->mutex);
}

EXPORT void pa_threaded_mainloop_signal(pa_threaded_mainloop *t, int wait_for_accept)
{
  pthread_cond_broadcast(&t->cond);
  if (wait_for_accept) {
    t->n_waiting_for_accept++;
    while (!t->accepted)
      pthread_cond_wait(&t->accept_cond, &t->mutex);
    t->accepted = 0;
    t->n_waiting_for_accept--;
  }
}

EXPORT void pa_threaded_mainloop_accept(pa_threaded_mainloop *t)
{
  t->accepted = 1;
  pthread_cond_signal(&t->accept_cond);
}

EXPORT int pa_threaded_mainloop_get_retval(const pa_threaded_mainloop *t)
{
  return pa_mainloop_get_retval(t->m);
}

EXPORT pa_mainloop_api *pa_threaded_mainloop_get_api(pa_threaded_mainloop *t)
{
  return pa_mainloop_get_api(t->m);
}

EXPORT void pa_threaded_mainloop_set_name(pa_threaded_mainloop *t, const char *name)
{
  (void)t;
  (void)name;
}

typedef struct {
  pa_threaded_mainloop *t;
  void (*cb)(pa_threaded_mainloop *m, void *userdata);
  void *userdata;
} tonce_t;

static void tonce_run(pa_mainloop_api *a, void *userdata)
{
  tonce_t *o = userdata;
  (void)a;
  pthread_mutex_unlock(&o->t->mutex);
  o->cb(o->t, o->userdata);
  pthread_mutex_lock(&o->t->mutex);
  pa_xfree(o);
}

EXPORT void pa_threaded_mainloop_once_unlocked(pa_threaded_mainloop *t,
                                               void (*cb)(pa_threaded_mainloop *m, void *userdata),
                                               void *userdata)
{
  tonce_t *o = pa_xmalloc(sizeof *o);
  o->t = t;
  o->cb = cb;
  o->userdata = userdata;
  pa_mainloop_api_once(pa_mainloop_get_api(t->m), tonce_run, o);
  pa_mainloop_wakeup(t->m);
}

/* --- pa_signal: signals delivered in the main loop through a pipe -------------- */

typedef struct pa_signal_event pa_signal_event;
typedef void (*pa_signal_cb_t)(pa_mainloop_api *api, pa_signal_event *e, int sig, void *userdata);
typedef void (*pa_signal_destroy_cb_t)(pa_mainloop_api *api, pa_signal_event *e, void *userdata);

struct pa_signal_event {
  pa_signal_event       *next;
  int                    sig;
  struct sigaction       saved;
  pa_signal_cb_t         cb;
  pa_signal_destroy_cb_t destroy;
  void                  *userdata;
};

static pa_mainloop_api *sig_api;
static pa_io_event     *sig_io;
static int              sig_pipe[2] = { -1, -1 };
static pa_signal_event *sig_events;

static void sig_handler(int sig)
{
  int saved = errno;
  unsigned char c = (unsigned char)sig;
  (void)!write(sig_pipe[1], &c, 1);
  errno = saved;
}

static void sig_read(pa_mainloop_api *a, pa_io_event *e, int fd, pa_io_event_flags_t f, void *userdata)
{
  unsigned char c;
  (void)e;
  (void)f;
  (void)userdata;
  while (read(fd, &c, 1) == 1)
    for (pa_signal_event *s = sig_events; s != NULL; s = s->next)
      if (s->sig == c)
        s->cb(a, s, s->sig, s->userdata);
}

EXPORT int pa_signal_init(pa_mainloop_api *api)
{
  if (sig_api != NULL || pipe(sig_pipe) != 0)
    return -1;
  for (int i = 0; i < 2; i++) {
    fcntl(sig_pipe[i], F_SETFL, fcntl(sig_pipe[i], F_GETFL) | O_NONBLOCK);
    fcntl(sig_pipe[i], F_SETFD, FD_CLOEXEC);
  }
  sig_api = api;
  sig_io = api->io_new(api, sig_pipe[0], PA_IO_EVENT_INPUT, sig_read, NULL);
  return 0;
}

EXPORT void pa_signal_free(pa_signal_event *e)
{
  pa_signal_event **q;
  for (q = &sig_events; *q != NULL; q = &(*q)->next)
    if (*q == e) {
      *q = e->next;
      break;
    }
  sigaction(e->sig, &e->saved, NULL);
  if (e->destroy)
    e->destroy(sig_api, e, e->userdata);
  pa_xfree(e);
}

EXPORT void pa_signal_done(void)
{
  while (sig_events != NULL)
    pa_signal_free(sig_events);
  if (sig_api != NULL && sig_io != NULL)
    sig_api->io_free(sig_io);
  if (sig_pipe[0] >= 0) {
    close(sig_pipe[0]);
    close(sig_pipe[1]);
  }
  sig_pipe[0] = sig_pipe[1] = -1;
  sig_io = NULL;
  sig_api = NULL;
}

EXPORT pa_signal_event *pa_signal_new(int sig, pa_signal_cb_t callback, void *userdata)
{
  pa_signal_event *e;
  struct sigaction sa;
  if (sig_api == NULL || sig <= 0 || sig > 255)
    return NULL;
  e = pa_xmalloc0(sizeof *e);
  e->sig = sig;
  e->cb = callback;
  e->userdata = userdata;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = sig_handler;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESTART;
  if (sigaction(sig, &sa, &e->saved) != 0) {
    pa_xfree(e);
    return NULL;
  }
  e->next = sig_events;
  sig_events = e;
  return e;
}

EXPORT void pa_signal_set_destroy(pa_signal_event *e, pa_signal_destroy_cb_t callback)
{
  e->destroy = callback;
}
