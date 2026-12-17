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

/* ggml-threads.h: ggml's CPU worker threads on the OS's own threads.
 *
 * Forced into upstream/ggml/src/ggml-cpu/ggml-cpu.c with -include, so that
 * upstream stays as released.  ggml-cpu.c names pthread_create, _join,
 * pthread_mutex_* and pthread_cond_* for its thread pool; here they become
 * OS_Thread and OS_Futex through CLib's h.osthread (Doc.Interface.Programs
 * "Threads", "Synchronisation"), never musl's pthreads: a native program
 * threads natively (Doc.Plans.AI 3.2).
 *
 * What runs on a worker: ggml_graph_compute_thread, which computes into
 * buffers the main thread allocated, and spins or waits on the pool's
 * atomics and its condition.  It calls no malloc, no stdio and nothing
 * that keeps thread-local state, which is what h.osthread asks of a thread
 * it makes (the thread pointer, and so errno, is its creator's).
 */

#ifndef RISCOS64_GGML_THREADS_H
#define RISCOS64_GGML_THREADS_H

#include <pthread.h>    /* first, so that its own declarations are not renamed */
#include <sched.h>
#include <stdlib.h>
#include <string.h>

#include "osthread.h"
#include "swis.h"

typedef struct {
  osthread_t thread;
  void     *(*func)(void *);
  void      *arg;
} ros_ggml_thread_t;

typedef osmutex_t ros_ggml_mutex_t;
typedef oscond_t  ros_ggml_cond_t;

static void ros_ggml_thread_entry(void *p)
{
  ros_ggml_thread_t *t = (ros_ggml_thread_t *) p;
  t->func(t->arg);
}

/* The handle is a pointer to the block, made on the creating thread (the
 * main one, which may call malloc). */
static inline int ros_ggml_thread_create(ros_ggml_thread_t **out, void *unused,
                                         void *(*func)(void *), void *arg)
{
  osthread_attr_t attr = OSTHREAD_ATTR_DEFAULT;
  ros_ggml_thread_t *t = (ros_ggml_thread_t *) calloc(1, sizeof *t);
  (void) unused;
  if (t == NULL) return 11;     /* EAGAIN */
  t->func = func;
  t->arg = arg;
  attr.stack_size = 256 * 1024;
  attr.name = "AIEngine worker";
  if (osthread_create(&t->thread, &attr, ros_ggml_thread_entry, t) != NULL) {
    free(t);
    return 11;
  }
  *out = t;
  return 0;
}

static inline int ros_ggml_thread_join(ros_ggml_thread_t *t, void *unused)
{
  (void) unused;
  if (t == NULL) return 0;
  osthread_join(&t->thread);
  free(t);
  return 0;
}

static inline int ros_ggml_mutex_init(ros_ggml_mutex_t *m, void *a)
{ (void) a; m->word = 0; return 0; }
static inline int ros_ggml_mutex_destroy(ros_ggml_mutex_t *m) { (void) m; return 0; }
static inline int ros_ggml_mutex_lock(ros_ggml_mutex_t *m) { osmutex_lock(m); return 0; }
static inline int ros_ggml_mutex_unlock(ros_ggml_mutex_t *m) { osmutex_unlock(m); return 0; }

static inline int ros_ggml_cond_init(ros_ggml_cond_t *c, void *a)
{ (void) a; c->sequence = 0; return 0; }
static inline int ros_ggml_cond_destroy(ros_ggml_cond_t *c) { (void) c; return 0; }
static inline int ros_ggml_cond_wait(ros_ggml_cond_t *c, ros_ggml_mutex_t *m)
{ oscond_wait(c, m, -1); return 0; }
static inline int ros_ggml_cond_broadcast(ros_ggml_cond_t *c) { oscond_broadcast(c); return 0; }

/* OS_Thread 5, Yield, for ggml's spin loops. */
static inline int ros_ggml_yield(void)
{
  (void) _swix(OS_Thread, _IN(0), 5);
  return 0;
}

#define pthread_t               ros_ggml_thread_t *
#define pthread_create          ros_ggml_thread_create
#define pthread_join            ros_ggml_thread_join
#define pthread_mutex_t         ros_ggml_mutex_t
#define pthread_mutex_init      ros_ggml_mutex_init
#define pthread_mutex_destroy   ros_ggml_mutex_destroy
#define pthread_mutex_lock      ros_ggml_mutex_lock
#define pthread_mutex_unlock    ros_ggml_mutex_unlock
#define pthread_cond_t          ros_ggml_cond_t
#define pthread_cond_init       ros_ggml_cond_init
#define pthread_cond_destroy    ros_ggml_cond_destroy
#define pthread_cond_wait       ros_ggml_cond_wait
#define pthread_cond_broadcast  ros_ggml_cond_broadcast
#define sched_yield             ros_ggml_yield

#endif
