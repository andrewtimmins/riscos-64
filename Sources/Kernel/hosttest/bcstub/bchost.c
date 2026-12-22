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

/* The kernel calls c.blockcache makes, on POSIX threads (bctest.c).
 *
 * The kernel's mutex_t, waitq_t and ksem_t are its own structures (the
 * real headers are used); each is given a host lock and condition
 * variable of its own the first time it is used, kept in its head field,
 * which nothing but its own c.mutex or c.waitq looks at.  A waitq wait
 * returns after the next wake, as the kernel's does (callers look again),
 * and is never woken by another queue's wake, so a lost wake hangs here
 * as it would on the machine: one that lasts BCHOST_STUCK_S is said. */

#include "bchost.h"

#include "area.h"
#include "block.h"
#include "kmessages.h"
#include "log.h"
uint64_t clock_monotonic_ns(void);
uint64_t clock_centiseconds(void);
#include "memmap.h"
#include "mutex.h"
#include "output.h"
#include "pagecache.h"
#include "pages.h"
#include "process.h"
#include "reclaim.h"
#include "sched.h"
#include "spinlock.h"
#include "thread.h"
#include "waitq.h"

uint64_t bchost_total_pages = 32768;          /* 128 MB */
uint64_t bchost_hog;
uint64_t bchost_reclaim_high = 1024;
uint64_t bchost_pages_used;
uint64_t bchost_klogs;
int      bchost_quiet;
struct reclaim_shrinker *bchost_shrinker;

readahead_t readahead = { 32, 8, 64, 0, 64, 32 };
unsigned    readahead_replays;

/* --- host locks, made at first use ---------------------------------------- */

typedef struct {
  pthread_mutex_t m;
  pthread_cond_t  cv;
  uint64_t        epoch;
} hostlock_t;

static hostlock_t *hostlock(void *volatile *slot)
{
  hostlock_t *h = __atomic_load_n((hostlock_t **)slot, __ATOMIC_ACQUIRE), *expected = NULL;

  if (h != NULL)
    return h;
  h = calloc(1, sizeof *h);
  pthread_mutex_init(&h->m, NULL);
  pthread_cond_init(&h->cv, NULL);
  if (!__atomic_compare_exchange_n((hostlock_t **)slot, &expected, h, false, __ATOMIC_ACQ_REL,
                                   __ATOMIC_ACQUIRE)) {
    pthread_mutex_destroy(&h->m);
    pthread_cond_destroy(&h->cv);
    free(h);
    h = expected;
  }
  return h;
}

static void deadline_in(struct timespec *ts, unsigned s)
{
  clock_gettime(CLOCK_REALTIME, ts);
  ts->tv_sec += s;
}

/* One wait on h's condition variable, said if it lasts. */
static void host_wait(hostlock_t *h, const char *why)
{
  struct timespec ts;

  deadline_in(&ts, BCHOST_STUCK_S);
  if (pthread_cond_timedwait(&h->cv, &h->m, &ts) == ETIMEDOUT)
    fprintf(stderr, "bchost: %s has waited %u s for \"%s\"\n",
            thread_self()->name, BCHOST_STUCK_S, why);
}

/* --- spinlock, mutex ------------------------------------------------------ */

uint64_t spinlock_acquire(spinlock_t *lock)
{
  unsigned spins = 0;

  while (__atomic_exchange_n(&lock->locked, 1u, __ATOMIC_ACQUIRE) != 0)
    if (++spins > 64u)
      sched_yield();
  return 0;
}

void spinlock_release(spinlock_t *lock, uint64_t daif)
{
  (void)daif;
  __atomic_store_n(&lock->locked, 0u, __ATOMIC_RELEASE);
}

void mutex_lock(mutex_t *m)
{
  pthread_mutex_lock(&hostlock((void *volatile *)&m->head)->m);
  __atomic_store_n(&m->owner, thread_self(), __ATOMIC_RELAXED);
}

void mutex_unlock(mutex_t *m)
{
  __atomic_store_n(&m->owner, NULL, __ATOMIC_RELAXED);
  pthread_mutex_unlock(&hostlock((void *volatile *)&m->head)->m);
}

bool mutex_trylock(mutex_t *m)
{
  if (pthread_mutex_trylock(&hostlock((void *volatile *)&m->head)->m) != 0)
    return false;
  __atomic_store_n(&m->owner, thread_self(), __ATOMIC_RELAXED);
  return true;
}

bool mutex_held(const mutex_t *m)
{
  return __atomic_load_n(&m->owner, __ATOMIC_RELAXED) == thread_self();
}

/* --- waitq, ksem ---------------------------------------------------------- */

void waitq_wait_while(waitq_t *q, const volatile uint64_t *word, uint64_t value,
                      const char *why)
{
  hostlock_t *h = hostlock((void *volatile *)&q->head);
  thread_t   *self = thread_self();
  uint64_t    e;

  pthread_mutex_lock(&h->m);
  if (__atomic_load_n(word, __ATOMIC_ACQUIRE) != value) {
    pthread_mutex_unlock(&h->m);
    return;
  }
  self->host_wait = why;
  e = h->epoch;
  while (h->epoch == e)
    host_wait(h, why);
  self->host_wait = NULL;
  pthread_mutex_unlock(&h->m);
}

void waitq_wake_all(waitq_t *q)
{
  hostlock_t *h = hostlock((void *volatile *)&q->head);

  pthread_mutex_lock(&h->m);
  h->epoch++;
  pthread_cond_broadcast(&h->cv);
  pthread_mutex_unlock(&h->m);
}

void ksem_init(ksem_t *s, unsigned count)
{
  s->lock = (spinlock_t)SPINLOCK_INIT;
  s->count = count;
  s->head = s->tail = NULL;
}

void ksem_down(ksem_t *s, const char *why)
{
  hostlock_t *h = hostlock((void *volatile *)&s->head);
  thread_t   *self = thread_self();

  pthread_mutex_lock(&h->m);
  self->host_wait = why;
  while (s->count == 0)
    host_wait(h, why);
  self->host_wait = NULL;
  s->count--;
  pthread_mutex_unlock(&h->m);
}

bool ksem_try_down(ksem_t *s)
{
  hostlock_t *h = hostlock((void *volatile *)&s->head);
  bool        got;

  pthread_mutex_lock(&h->m);
  got = s->count != 0;
  if (got)
    s->count--;
  pthread_mutex_unlock(&h->m);
  return got;
}

void ksem_up(ksem_t *s)
{
  hostlock_t *h = hostlock((void *volatile *)&s->head);

  pthread_mutex_lock(&h->m);
  s->count++;
  pthread_cond_broadcast(&h->cv);
  pthread_mutex_unlock(&h->m);
}

/* --- threads and the scheduler -------------------------------------------- */

static __thread thread_t *current;
static thread_t          *all_threads;
static pthread_mutex_t    all_lock = PTHREAD_MUTEX_INITIALIZER;

static thread_t *thread_new(const char *name)
{
  thread_t *t = calloc(1, sizeof *t);

  t->name = name;
  t->state = THREAD_RUNNING;
  pthread_mutex_init(&t->m, NULL);
  pthread_cond_init(&t->cv, NULL);
  pthread_mutex_lock(&all_lock);
  t->all_next = all_threads;
  all_threads = t;
  pthread_mutex_unlock(&all_lock);
  return t;
}

thread_t *thread_self(void)
{
  if (current == NULL)
    current = thread_new("a host thread");
  return current;
}

static void *trampoline(void *arg)
{
  thread_t *t = arg;

  current = t;
  t->entry(t->arg);
  return NULL;
}

thread_t *thread_create(const char *name, void (*entry)(void *), void *arg,
                        unsigned priority, int affinity)
{
  thread_t *t = thread_new(name);

  (void)priority;
  (void)affinity;
  t->entry = entry;
  t->arg = arg;
  if (pthread_create(&t->pt, NULL, trampoline, t) != 0)
    return NULL;
  pthread_detach(t->pt);
  return t;
}

void thread_sleep(unsigned centiseconds)
{
  struct timespec ts = { centiseconds / 100u, (long)(centiseconds % 100u) * 10000000L };
  nanosleep(&ts, NULL);
}

void thread_exit(void)
{
  pthread_exit(NULL);
}

void sched_wake(struct thread *t)
{
  pthread_mutex_lock(&t->m);
  t->woken = true;
  pthread_cond_signal(&t->cv);
  pthread_mutex_unlock(&t->m);
}

bool sched_wake_sleeper(struct thread *t)
{
  sched_wake(t);
  return true;
}

void sched_sleep_prepare(uint64_t wake_at)
{
  thread_t *self = thread_self();

  pthread_mutex_lock(&self->m);
  self->state = THREAD_SLEEPING;
  self->wake_at = wake_at;
  pthread_mutex_unlock(&self->m);
}

void sched_block(void)
{
  thread_t *self = thread_self();

  pthread_mutex_lock(&self->m);
  while (!self->woken) {
    if (self->wake_at != 0) {
      uint64_t now = clock_monotonic_ns();
      if (now >= self->wake_at)
        break;
      /* The condition variable is on CLOCK_REALTIME: wait by that clock
       * for the same span. */
      {
        struct timespec rt;
        uint64_t span = self->wake_at - now, at;
        clock_gettime(CLOCK_REALTIME, &rt);
        at = (uint64_t)rt.tv_sec * 1000000000ull + (uint64_t)rt.tv_nsec + span;
        rt.tv_sec = (time_t)(at / 1000000000ull);
        rt.tv_nsec = (long)(at % 1000000000ull);
        (void)pthread_cond_timedwait(&self->cv, &self->m, &rt);
      }
    } else
      pthread_cond_wait(&self->cv, &self->m);
  }
  self->woken = false;
  self->wake_at = 0;
  self->state = THREAD_RUNNING;
  pthread_mutex_unlock(&self->m);
}

void bchost_report_threads(FILE *f)
{
  pthread_mutex_lock(&all_lock);
  for (thread_t *t = all_threads; t != NULL; t = t->all_next)
    fprintf(f, "  %-20s %s\n", t->name,
            t->host_wait != NULL ? t->host_wait : "(not in a bchost wait)");
  pthread_mutex_unlock(&all_lock);
}

/* --- memory --------------------------------------------------------------- */

uint64_t pages_alloc(unsigned count)
{
  uint64_t used = __atomic_add_fetch(&bchost_pages_used, count, __ATOMIC_RELAXED);
  void    *p;

  if (used > bchost_total_pages) {
    __atomic_sub_fetch(&bchost_pages_used, count, __ATOMIC_RELAXED);
    return 0;
  }
  p = aligned_alloc(PAGE_SIZE, (size_t)count * PAGE_SIZE);
  if (p == NULL) {
    __atomic_sub_fetch(&bchost_pages_used, count, __ATOMIC_RELAXED);
    return 0;
  }
  return (uint64_t)(uintptr_t)p;
}

void pages_free(uint64_t pa, unsigned count)
{
  free((void *)(uintptr_t)pa);
  __atomic_sub_fetch(&bchost_pages_used, count, __ATOMIC_RELAXED);
}

uint64_t pages_free_count(void)
{
  uint64_t taken = __atomic_load_n(&bchost_pages_used, __ATOMIC_RELAXED) +
                   __atomic_load_n(&bchost_hog, __ATOMIC_RELAXED);
  return taken >= bchost_total_pages ? 0 : bchost_total_pages - taken;
}

void *phys_to_virt(uint64_t pa)
{
  return (void *)(uintptr_t)pa;
}

void *system_heap_claim(uint64_t size)
{
  return malloc(size);
}

void system_heap_free(void *block)
{
  free(block);
}

uint64_t reclaim_high(void)
{
  return bchost_reclaim_high;
}

void reclaim_register(reclaim_shrinker_t *s)
{
  __atomic_store_n(&bchost_shrinker, s, __ATOMIC_RELEASE);
}

void reclaim_read_stats(reclaim_stats_t *out)
{
  memset(out, 0, sizeof *out);
}

/* --- the rest ------------------------------------------------------------- */

uint64_t clock_monotonic_ns(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint64_t clock_centiseconds(void)
{
  return clock_monotonic_ns() / 10000000ull;
}

void klog(const char *format, ...)
{
  va_list ap;

  __atomic_add_fetch(&bchost_klogs, 1, __ATOMIC_RELAXED);
  if (bchost_quiet)
    return;
  va_start(ap, format);
  fputs("klog: ", stderr);
  vfprintf(stderr, format, ap);
  fputc('\n', stderr);
  va_end(ap);
}

void output_printf(const char *format, ...)
{
  va_list ap;

  va_start(ap, format);
  vprintf(format, ap);
  va_end(ap);
}

const os_error_t *kernel_error(int32_t number, const char *token_default, ...)
{
  static __thread os_error_t e;
  const char *colon = strchr(token_default, ':');

  e.errnum = number;
  snprintf(e.errmess, sizeof e.errmess, "%s", colon != NULL ? colon + 1 : token_default);
  return &e;
}

void process_io_storage(bool write, uint64_t bytes)
{
  (void)write;
  (void)bytes;
}

void block_io_start(struct blockcache_dev *c, uint64_t sector, uint32_t count)
{
  (void)c;
  (void)sector;
  (void)count;
}

void block_io_done(struct blockcache_dev *c, bool write, uint64_t sector, uint32_t count,
                   uint32_t merged, uint64_t ns)
{
  (void)c;
  (void)write;
  (void)sector;
  (void)count;
  (void)merged;
  (void)ns;
}
