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
/* semaphore.h: the counting semaphores OpenH264's events are (upstream's
 * POSIX build: WelsThreadLib.h's WELS_EVENT is a sem_t *), done in
 * riscos64/WelsThreadLib.c on KernelLib's C11 threads.  Each returns 0,
 * or -1 with errno ETIMEDOUT or EAGAIN. */

#ifndef RISCOS64_SEMAPHORE_H
#define RISCOS64_SEMAPHORE_H

#include "threads.h"

typedef struct {
  mtx_t    m;
  cnd_t    c;
  unsigned count;
} sem_t;

#ifdef __cplusplus
extern "C" {
#endif
struct timespec;
int sem_init(sem_t *s, int shared, unsigned value);
int sem_destroy(sem_t *s);
int sem_post(sem_t *s);
int sem_wait(sem_t *s);
int sem_trywait(sem_t *s);
int sem_timedwait(sem_t *s, const struct timespec *until);
#ifdef __cplusplus
}
#endif

#endif
