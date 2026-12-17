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

/* Host test of the interfaces' send queues (c.if, "sending"), built with
 * c.if itself included, and the stack's lock, OS_Worker and a driver's
 * Transmit played by pthreads.  What it proves, for 27/11/2026's 2 to 4 s
 * stalls (a Transmit that waited for the Wi-Fi bus with the stack's lock
 * held):
 *
 *   - no Transmit is ever called with the stack's lock held, while
 *     if_output_frame, under it, comes back at once though the driver
 *     takes 5 ms a frame;
 *   - frames reach the driver in the order they were given, through a
 *     driver that says it has no room (ENOBUFS) now and then;
 *   - IFQ_MAXLEN wait at most, the rest refused (ENOBUFS) and counted;
 *   - a sender stopped while it is in the driver's Transmit comes back
 *     once that call has, and what was queued is dropped and counted;
 *   - every packet goes back to the pool;
 *   - with no worker (OS_Worker refused), frames go under the lock as
 *     before, and those the driver had no room for go from if_poll.
 */

#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../c/if"

/* --- the stack's lock -------------------------------------------------------- */

/* Whether the calling thread holds it: a Transmit on the sender while the
 * test's own thread has the lock is what the sender is for, not a fault
 * (one run in two failed on that under load, 03/12/2026). */
static pthread_mutex_t       stack_mutex = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local int     lock_held;

void inet_lock(void)
{
  pthread_mutex_lock(&stack_mutex);
  lock_held = 1;
}

void inet_unlock(void)
{
  lock_held = 0;
  pthread_mutex_unlock(&stack_mutex);
}

/* --- packets ----------------------------------------------------------------- */

#define POOL 200
static pkt_t      pool_pkts[POOL];
static pkt_t     *pool_free;
static atomic_int pool_out;            /* taken and not yet given back */

static pthread_mutex_t freed_mutex = PTHREAD_MUTEX_INITIALIZER;

pkt_t *pkt_get(void)
{
  pkt_t *p;

  pthread_mutex_lock(&freed_mutex);
  p = pool_free;
  if (p != NULL)
    pool_free = p->next;
  pthread_mutex_unlock(&freed_mutex);
  if (p == NULL)
    return NULL;
  memset(p, 0, sizeof *p);
  p->data = p->buf + PKT_HEAD;
  atomic_fetch_add(&pool_out, 1);
  return p;
}

void pkt_free(pkt_t *p)
{
  pthread_mutex_lock(&freed_mutex);
  p->next = pool_free;
  pool_free = p;
  atomic_fetch_sub(&pool_out, 1);
  pthread_mutex_unlock(&freed_mutex);
}

void pkt_free_unlocked(pkt_t *p)
{
  pkt_free(p);
}

void pkt_free_list(pkt_t *p)
{
  while (p != NULL) {
    pkt_t *next = p->next;
    pkt_free(p);
    p = next;
  }
}

/* --- what c.if calls that does not matter here -------------------------------- */

static atomic_int retries;

void inet_softnet(void) {}
void inet_changed(void) {}
void ip_input(ifnet_t *ifp, pkt_t *p) { (void)ifp; pkt_free(p); }
void arp_input(ifnet_t *ifp, pkt_t *p) { (void)ifp; pkt_free(p); }
void ip6_input(ifnet_t *ifp, pkt_t *p) { (void)ifp; pkt_free(p); }
void nd6_ifup(ifnet_t *ifp) { (void)ifp; }
void nd6_ifdown(ifnet_t *ifp) { (void)ifp; }
void route_if_changed(ifnet_t *ifp) { (void)ifp; }
void route_if_gone(ifnet_t *ifp) { (void)ifp; }
void inet_log(const char *line) { (void)line; }
void inet_status(unsigned reason, ifnet_t *ifp) { (void)reason; (void)ifp; }
void inet_retry_soon(void) { atomic_fetch_add(&retries, 1); }
void inet_send_entry(void) {}

/* --- the driver -------------------------------------------------------------- */

#define SWIBASE 0x81CC0u

static atomic_int  sent_in_lock;        /* Transmits called with the stack's lock held */
static atomic_int  in_transmit;         /* a Transmit running now */
static atomic_int  next_expected;       /* the sequence number the next frame should have */
static atomic_int  out_of_order;
static atomic_int  delivered;
static atomic_int  delay_us;            /* each Transmit takes this long */
static atomic_int  refuse_every;        /* every nth Transmit says ENOBUFS (0 never) */
static atomic_int  transmits;
static atomic_int  block_forever;       /* Transmit waits until this goes 0 */

static _kernel_oserror no_room = { 0x20E00 + ENOBUFS, "no room" };

static _kernel_oserror *driver_transmit(const dci_buf_t *b)
{
  int n = atomic_fetch_add(&transmits, 1) + 1;
  int seq;

  if (lock_held)
    atomic_fetch_add(&sent_in_lock, 1);
  atomic_store(&in_transmit, 1);
  while (atomic_load(&block_forever))
    usleep(1000);
  if (atomic_load(&delay_us) != 0)
    usleep((useconds_t)atomic_load(&delay_us));
  atomic_store(&in_transmit, 0);
  if (atomic_load(&refuse_every) != 0 && n % atomic_load(&refuse_every) == 0)
    return &no_room;
  memcpy(&seq, b->data, sizeof seq);
  if (seq != atomic_load(&next_expected))
    atomic_fetch_add(&out_of_order, 1);
  atomic_store(&next_expected, seq + 1);
  atomic_fetch_add(&delivered, 1);
  return NULL;
}

/* --- OS_Worker ----------------------------------------------------------------- */

static pthread_mutex_t w_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  w_cond = PTHREAD_COND_INITIALIZER;
static bool            w_wanted, w_stopping, w_exists;
static pthread_t       w_thread;
static long            w_handle;
static bool            refuse_workers;

static void *worker_main(void *arg)
{
  (void)arg;
  for (;;) {
    _kernel_swi_regs r = { { 0 } };
    pthread_mutex_lock(&w_mutex);
    while (!w_wanted && !w_stopping)
      pthread_cond_wait(&w_cond, &w_mutex);
    if (w_stopping) {
      pthread_mutex_unlock(&w_mutex);
      return NULL;
    }
    w_wanted = false;
    pthread_mutex_unlock(&w_mutex);
    r.r[0] = w_handle;
    (void)inet_send(&r, NULL);
  }
}

static _kernel_oserror bad = { 1, "bad" };

_kernel_oserror *_swix(int swi_no, unsigned int mask, ...)
{
  va_list ap;
  long    a[10] = { 0 };
  int     n_in = 0;

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i)) {
      a[i] = va_arg(ap, long);
      n_in = i + 1;
    }
  (void)n_in;
  if (swi_no == OS_Worker) {
    if (a[0] == 3) {                      /* start: R1-R5, out R0 */
      unsigned long *out = va_arg(ap, unsigned long *);
      va_end(ap);
      if (refuse_workers)
        return &bad;
      w_wanted = w_stopping = false;
      w_handle = 77;
      w_exists = true;
      pthread_create(&w_thread, NULL, worker_main, NULL);
      *out = (unsigned long)w_handle;
      return NULL;
    }
    va_end(ap);
    if (!w_exists || a[1] != w_handle)
      return &bad;
    pthread_mutex_lock(&w_mutex);
    if (a[0] == 1)
      w_wanted = true;
    else if (a[0] == 2)
      w_stopping = true;
    pthread_cond_broadcast(&w_cond);
    pthread_mutex_unlock(&w_mutex);
    if (a[0] == 2) {
      pthread_join(w_thread, NULL);       /* as OS_Worker 2 waits for the routine */
      w_exists = false;
    }
    return NULL;
  }
  va_end(ap);
  if (swi_no == OS_Clock && a[0] == 3) {
    usleep((useconds_t)(a[3] / 1000));
    return NULL;
  }
  if (swi_no == (int)(SWIBASE + DCI4Transmit))
    return driver_transmit((const dci_buf_t *)a[3]);
  return &bad;
}

/* --- the tests ------------------------------------------------------------------ */

static int failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok)
    failures++;
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
}

static dib_t dib = { .dib_swibase = SWIBASE, .dib_unit = 0 };
static int   seq_next;

static double now_ms(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}

static int send_one(ifnet_t *ifp)
{
  static const uint8_t dest[6] = { 1, 2, 3, 4, 5, 6 };
  pkt_t *p;
  int    e;

  inet_lock();
  p = pkt_get();
  memcpy(p->data, &seq_next, sizeof seq_next);
  p->len = 64;
  e = if_output_frame(ifp, 0x0800, dest, p);
  if (e == 0)
    seq_next++;
  inet_unlock();
  return e;
}

static bool wait_until(atomic_int *v, int want, int ms)
{
  for (int i = 0; i < ms && atomic_load(v) != want; i++)
    usleep(1000);
  return atomic_load(v) == want;
}

static ifnet_t *up(void)
{
  ifnet_t *ifp = &ifnets[1];

  memset(ifp, 0, sizeof *ifp);
  ifp->used = true;
  ifp->dib = &dib;
  strcpy(ifp->name, "wl0");
  tx_start(1, ifp->name);
  ifp->flags = IFF_UP | IFF_RUNNING;
  return ifp;
}

static void reset_driver(void)
{
  atomic_store(&next_expected, seq_next);
  atomic_store(&delivered, 0);
  atomic_store(&out_of_order, 0);
  atomic_store(&sent_in_lock, 0);
  atomic_store(&transmits, 0);
  atomic_store(&refuse_every, 0);
  atomic_store(&delay_us, 0);
}

static void *unblock_later(void *arg)
{
  (void)arg;
  usleep(50000);
  atomic_store(&block_forever, 0);
  return NULL;
}

int main(void)
{
  char     what[200];
  ifnet_t *ifp;
  double   t0, longest = 0;
  int      refused = 0;

  for (int i = 0; i < POOL; i++)
    pkt_free(&pool_pkts[i]);
  atomic_store(&pool_out, 0);

  /* 1: a slow driver; the lock never held across it. */
  ifp = up();
  check(txq[1].worker != 0, "the interface has a sender of its own");
  reset_driver();
  atomic_store(&delay_us, 5000);
  for (int i = 0; i < 40; i++) {
    double t = now_ms();
    if (send_one(ifp) != 0)
      refused++;
    t = now_ms() - t;
    if (t > longest)
      longest = t;
  }
  snprintf(what, sizeof what, "40 frames queued through a driver taking 5 ms each, each "
           "if_output_frame back in %.2f ms at most, none refused (%d)", longest, refused);
  check(longest < 3.0 && refused == 0, what);
  check(wait_until(&delivered, 40, 2000), "and all 40 reached the driver");
  check(atomic_load(&sent_in_lock) == 0, "no Transmit was called with the stack's lock held");
  check(atomic_load(&out_of_order) == 0, "in the order they were given");
  check(wait_until(&pool_out, 0, 200), "every packet went back to the pool");

  /* 2: a driver with no room now and then. */
  reset_driver();
  atomic_store(&refuse_every, 3);
  for (int i = 0; i < 45; i++)
    (void)send_one(ifp);
  check(wait_until(&delivered, 45, 3000), "45 frames through a driver that said ENOBUFS to "
        "every third Transmit all reached it");
  check(atomic_load(&out_of_order) == 0 && atomic_load(&sent_in_lock) == 0,
        "in order, and never with the lock held");
  check(wait_until(&pool_out, 0, 200), "every packet went back to the pool");

  /* 3: IFQ_MAXLEN wait, the rest are refused and counted. */
  reset_driver();
  ifp->oerrors = 0;
  atomic_store(&block_forever, 1);
  (void)send_one(ifp);                     /* the sender takes it into the blocked Transmit */
  wait_until(&in_transmit, 1, 500);
  refused = 0;
  for (int i = 0; i < (int)IFQ_MAXLEN + 10; i++)
    if (send_one(ifp) == ENOBUFS)
      refused++;
  snprintf(what, sizeof what, "with the driver stuck, IFQ_MAXLEN + 10 more given: %d refused "
           "(ENOBUFS), %u counted as errors", refused, ifp->oerrors);
  check(refused == 11 && ifp->oerrors == 11, what);

  /* 4: stopped while the sender is in the driver's Transmit. */
  {
    pthread_t unblocker;
    t0 = now_ms();
    /* The driver let go in 50 ms, from another thread, while tx_stop waits. */
    pthread_create(&unblocker, NULL, unblock_later, NULL);
    tx_stop(1);
    t0 = now_ms() - t0;
    pthread_join(unblocker, NULL);
  }
  snprintf(what, sizeof what, "tx_stop with the sender in a Transmit came back once it had "
           "(%.0f ms), and the sender has gone", t0);
  check(t0 >= 40 && !w_exists && txq[1].worker == 0, what);
  check(txq[1].count == 0 && atomic_load(&pool_out) == 0,
        "what was queued was dropped, and every packet went back to the pool");
  check(send_one(ifp) == ENETDOWN, "and nothing more is queued on it");

  /* 5: no worker: under the lock, as before. */
  refuse_workers = true;
  ifp = up();
  check(txq[1].worker == 0, "with OS_Worker refused, the interface has no sender");
  reset_driver();
  atomic_store(&refuse_every, 2);
  atomic_store(&retries, 0);
  for (int i = 0; i < 10; i++) {
    (void)send_one(ifp);
    inet_lock();
    if_poll();                            /* what inet_retry_soon asks for */
    inet_unlock();
  }
  for (int i = 0; i < 20 && atomic_load(&delivered) < 10; i++) {
    inet_lock();
    if_poll();
    inet_unlock();
  }
  snprintf(what, sizeof what, "10 frames sent under the lock, in order, those refused "
           "(ENOBUFS) retried from if_poll (%d retries asked for)", atomic_load(&retries));
  check(atomic_load(&delivered) == 10 && atomic_load(&out_of_order) == 0 &&
            atomic_load(&retries) > 0, what);
  tx_stop(1);
  check(atomic_load(&pool_out) == 0, "every packet went back to the pool");

  printf("%d checks, %d failed\n", checks, failures);
  return failures != 0;
}
