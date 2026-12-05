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

/* osthread.h for test.connflow: the mutex c.connect uses, on pthreads. */

#ifndef osthread_h
#define osthread_h

#include <pthread.h>

typedef pthread_mutex_t osmutex_t;
#define OSMUTEX_INIT PTHREAD_MUTEX_INITIALIZER

static inline void osmutex_lock(osmutex_t *m)
{
  pthread_mutex_lock(m);
}

static inline void osmutex_unlock(osmutex_t *m)
{
  pthread_mutex_unlock(m);
}

#endif
