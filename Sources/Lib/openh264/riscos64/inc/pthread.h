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
/* pthread.h: the part of POSIX threads OpenH264 names (its decoder's
 * events, wels_decoder_thread.cpp, and the types WelsThreadLib.h
 * declares), over KernelLib's C11 threads.  Never more than that. */

#ifndef RISCOS64_PTHREAD_H
#define RISCOS64_PTHREAD_H

#include "threads.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef thrd_t pthread_t;
typedef mtx_t  pthread_mutex_t;
typedef cnd_t  pthread_cond_t;
typedef int    pthread_mutexattr_t;
typedef int    pthread_condattr_t;

static inline int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a)
{ (void)a; return mtx_init(m, mtx_plain) == thrd_success ? 0 : -1; }
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { mtx_destroy(m); return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m)
{ return mtx_lock(m) == thrd_success ? 0 : -1; }
static inline int pthread_mutex_unlock(pthread_mutex_t *m)
{ return mtx_unlock(m) == thrd_success ? 0 : -1; }
static inline int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a)
{ (void)a; return cnd_init(c) == thrd_success ? 0 : -1; }
static inline int pthread_cond_destroy(pthread_cond_t *c) { cnd_destroy(c); return 0; }
static inline int pthread_cond_signal(pthread_cond_t *c)
{ return cnd_signal(c) == thrd_success ? 0 : -1; }
static inline int pthread_cond_broadcast(pthread_cond_t *c)
{ return cnd_broadcast(c) == thrd_success ? 0 : -1; }
static inline int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m)
{ return cnd_wait(c, m) == thrd_success ? 0 : -1; }
static inline int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m,
                                         const struct timespec *until)
{
  int r = cnd_timedwait(c, m, until);
  return r == thrd_success ? 0 : r == thrd_timedout ? 110 /* ETIMEDOUT */ : -1;
}

#ifdef __cplusplus
}
#endif

#endif
