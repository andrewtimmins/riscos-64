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
/* WelsThreadLib.c: OpenH264's thread layer (upstream common/inc/
 * WelsThreadLib.h) on KernelLib's C11 threads, in place of upstream's
 * common/src/WelsThreadLib.cpp, which is for pthreads and Windows.
 *
 * The events are counting semaphores, as upstream's POSIX build has them
 * (sem_t*), and the semaphores (riscos64/inc/semaphore.h) are here too.  WelsQueryLogicalProcessInfo says one CPU, so the decoder
 * and encoder each run in their caller's thread; a stream's work is then
 * one thread inside one OS_SIMD claim, and several streams use several
 * CPUs.  Raise it only with each worker thread making its own claim. */

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "errno.h"
#include "stdlib.h"
#include "threads.h"
#include "time.h"

#include "pthread.h"
#include "semaphore.h"

typedef thrd_t   WELS_THREAD_HANDLE;
typedef mtx_t    WELS_MUTEX;
typedef sem_t   *WELS_EVENT;
typedef int32_t  WELS_THREAD_ERROR_CODE;
typedef int32_t  WELS_THREAD_ATTR;
typedef void *(*LPWELS_THREAD_ROUTINE)(void *);
typedef struct { int32_t ProcessorCount; } WelsLogicalProcessInfo;

#define ERROR_OK       0
#define ERROR_GENERAL  ((int32_t)-1)
#define WAIT_OBJECT_0  0

/* The prototypes, as WelsThreadLib.h gives them to C++ (a reference is a
 * pointer here). */
WELS_THREAD_ERROR_CODE WelsMutexInit(WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsMutexLock(WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsMutexUnlock(WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsMutexDestroy(WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsEventOpen(WELS_EVENT *p_event, const char *event_name);
WELS_THREAD_ERROR_CODE WelsEventClose(WELS_EVENT *event, const char *event_name);
WELS_THREAD_ERROR_CODE WelsEventSignal(WELS_EVENT *event, WELS_MUTEX *mutex, int *condition);
WELS_THREAD_ERROR_CODE WelsEventWait(WELS_EVENT *event, WELS_MUTEX *mutex, int *condition);
WELS_THREAD_ERROR_CODE WelsEventWaitWithTimeOut(WELS_EVENT *event, uint32_t ms, WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsMultipleEventsWaitSingleBlocking(uint32_t count, WELS_EVENT *list,
                                                            WELS_EVENT *master, WELS_MUTEX *mutex);
WELS_THREAD_ERROR_CODE WelsThreadCreate(WELS_THREAD_HANDLE *thread, LPWELS_THREAD_ROUTINE routine,
                                        void *arg, WELS_THREAD_ATTR attr);
WELS_THREAD_ERROR_CODE WelsThreadSetName(const char *thread_name);
WELS_THREAD_ERROR_CODE WelsThreadJoin(WELS_THREAD_HANDLE thread);
WELS_THREAD_HANDLE     WelsThreadSelf(void);
WELS_THREAD_ERROR_CODE WelsQueryLogicalProcessInfo(WelsLogicalProcessInfo *info);
void                   WelsSleep(uint32_t ms);

/* --- mutexes ------------------------------------------------------------- */

WELS_THREAD_ERROR_CODE WelsMutexInit(WELS_MUTEX *m)
{
  return mtx_init(m, mtx_plain) == thrd_success ? ERROR_OK : ERROR_GENERAL;
}

WELS_THREAD_ERROR_CODE WelsMutexLock(WELS_MUTEX *m)
{
  return mtx_lock(m) == thrd_success ? ERROR_OK : ERROR_GENERAL;
}

WELS_THREAD_ERROR_CODE WelsMutexUnlock(WELS_MUTEX *m)
{
  return mtx_unlock(m) == thrd_success ? ERROR_OK : ERROR_GENERAL;
}

WELS_THREAD_ERROR_CODE WelsMutexDestroy(WELS_MUTEX *m)
{
  mtx_destroy(m);
  return ERROR_OK;
}

/* --- events: counting semaphores ------------------------------------------ */

int sem_init(sem_t *s, int shared, unsigned value)
{
  (void)shared;
  if (mtx_init(&s->m, mtx_plain) != thrd_success)
    return -1;
  if (cnd_init(&s->c) != thrd_success) {
    mtx_destroy(&s->m);
    return -1;
  }
  s->count = value;
  return 0;
}

int sem_destroy(sem_t *s)
{
  cnd_destroy(&s->c);
  mtx_destroy(&s->m);
  return 0;
}

int sem_post(sem_t *s)
{
  mtx_lock(&s->m);
  s->count++;
  cnd_signal(&s->c);
  mtx_unlock(&s->m);
  return 0;
}

/* Waits until the count is above 0 (or until, if not NULL; not at all if
 * try_only), then takes one. */
static int sem_take(sem_t *s, const struct timespec *until, bool try_only)
{
  int r = 0;
  mtx_lock(&s->m);
  while (s->count == 0) {
    if (try_only) {
      errno = EAGAIN;
      r = -1;
      break;
    }
    if (until != NULL) {
      if (cnd_timedwait(&s->c, &s->m, until) == thrd_timedout && s->count == 0) {
        errno = ETIMEDOUT;
        r = -1;
        break;
      }
    } else
      cnd_wait(&s->c, &s->m);
  }
  if (r == 0)
    s->count--;
  mtx_unlock(&s->m);
  return r;
}

int sem_wait(sem_t *s) { return sem_take(s, NULL, false); }
int sem_trywait(sem_t *s) { return sem_take(s, NULL, true); }
int sem_timedwait(sem_t *s, const struct timespec *until) { return sem_take(s, until, false); }

WELS_THREAD_ERROR_CODE WelsEventOpen(WELS_EVENT *p_event, const char *event_name)
{
  sem_t *s = malloc(sizeof *s);
  (void)event_name;
  *p_event = NULL;
  if (s == NULL)
    return ERROR_GENERAL;
  if (sem_init(s, 0, 0) != 0) {
    free(s);
    return ERROR_GENERAL;
  }
  *p_event = s;
  return ERROR_OK;
}

WELS_THREAD_ERROR_CODE WelsEventClose(WELS_EVENT *event, const char *event_name)
{
  (void)event_name;
  if (*event != NULL) {
    sem_destroy(*event);
    free(*event);
    *event = NULL;
  }
  return ERROR_OK;
}

/* Upstream's POSIX build: the condition counted down, the event posted
 * when it reaches 0. */
WELS_THREAD_ERROR_CODE WelsEventSignal(WELS_EVENT *event, WELS_MUTEX *mutex, int *condition)
{
  (void)mutex;
  (*condition)--;
  if (*condition <= 0 && event != NULL && *event != NULL)
    sem_post(*event);
  return ERROR_OK;
}

WELS_THREAD_ERROR_CODE WelsEventWait(WELS_EVENT *event, WELS_MUTEX *mutex, int *condition)
{
  (void)mutex;
  (void)condition;
  return sem_wait(*event) == 0 ? ERROR_OK : ERROR_GENERAL;
}

WELS_THREAD_ERROR_CODE WelsEventWaitWithTimeOut(WELS_EVENT *event, uint32_t ms, WELS_MUTEX *mutex)
{
  struct timespec until;
  (void)mutex;
  if (ms == (uint32_t)-1)
    return sem_wait(*event) == 0 ? ERROR_OK : ERROR_GENERAL;
  timespec_get(&until, TIME_UTC);
  until.tv_sec += ms / 1000u;
  until.tv_nsec += (long)(ms % 1000u) * 1000000L;
  if (until.tv_nsec >= 1000000000L) {
    until.tv_sec++;
    until.tv_nsec -= 1000000000L;
  }
  return sem_timedwait(*event, &until) == 0 ? ERROR_OK : ERROR_GENERAL;
}

/* The master event counts the signals; the list is then looked through
 * for the one that was signalled (upstream's POSIX build). */
WELS_THREAD_ERROR_CODE WelsMultipleEventsWaitSingleBlocking(uint32_t count, WELS_EVENT *list,
                                                            WELS_EVENT *master, WELS_MUTEX *mutex)
{
  (void)mutex;
  if (count == 0)
    return ERROR_GENERAL;
  if (master != NULL && *master != NULL)
    (void)sem_wait(*master);
  for (;;) {
    for (uint32_t i = 0; i < count; i++)
      if (sem_trywait(list[i]) == 0)
        return WAIT_OBJECT_0 + (int32_t)i;
    thrd_yield();
  }
}

/* --- threads ------------------------------------------------------------------ */

typedef struct {
  LPWELS_THREAD_ROUTINE routine;
  void                 *arg;
} start_t;

static int trampoline(void *p)
{
  start_t s = *(start_t *)p;
  free(p);
  (void)s.routine(s.arg);
  return 0;
}

WELS_THREAD_ERROR_CODE WelsThreadCreate(WELS_THREAD_HANDLE *thread, LPWELS_THREAD_ROUTINE routine,
                                        void *arg, WELS_THREAD_ATTR attr)
{
  start_t *s = malloc(sizeof *s);
  (void)attr;
  if (s == NULL)
    return ERROR_GENERAL;
  s->routine = routine;
  s->arg = arg;
  if (thrd_create(thread, trampoline, s) != thrd_success) {
    free(s);
    return ERROR_GENERAL;
  }
  return ERROR_OK;
}

WELS_THREAD_ERROR_CODE WelsThreadSetName(const char *thread_name)
{
  (void)thread_name;
  return ERROR_OK;
}

WELS_THREAD_ERROR_CODE WelsThreadJoin(WELS_THREAD_HANDLE thread)
{
  return thrd_join(thread, NULL) == thrd_success ? ERROR_OK : ERROR_GENERAL;
}

WELS_THREAD_HANDLE WelsThreadSelf(void)
{
  return thrd_current();
}

WELS_THREAD_ERROR_CODE WelsQueryLogicalProcessInfo(WelsLogicalProcessInfo *info)
{
  info->ProcessorCount = 1;
  return ERROR_OK;
}

void WelsSleep(uint32_t ms)
{
  struct timespec d = { (time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L };
  thrd_sleep(&d, NULL);
}
