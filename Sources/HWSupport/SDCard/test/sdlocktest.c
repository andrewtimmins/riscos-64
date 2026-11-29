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

/* c.sdlock on the host: levels, the holder, a task's end letting go, and
 * many threads at once, with OS_Futex modelled by a mutex and a condition
 * variable (a wait counted, so that the test sees waiters sleep). */

#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "sdlock.h"

static unsigned checks, failed;
static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  }
}

static pthread_mutex_t fm = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  fc = PTHREAD_COND_INITIALIZER;
static unsigned long   waits, wakes;

int runtime_futex_wait(volatile uint32_t *word, uint32_t value, int64_t ns);
int runtime_futex_wait(volatile uint32_t *word, uint32_t value, int64_t ns)
{
  (void)ns;
  pthread_mutex_lock(&fm);
  if (__atomic_load_n(word, __ATOMIC_ACQUIRE) == value) {
    waits++;
    pthread_cond_wait(&fc, &fm);
  }
  pthread_mutex_unlock(&fm);
  return 0;
}

void runtime_futex_wake(volatile uint32_t *word, uint64_t count);
void runtime_futex_wake(volatile uint32_t *word, uint64_t count)
{
  (void)word;
  (void)count;
  pthread_mutex_lock(&fm);
  wakes++;
  pthread_cond_broadcast(&fc);
  pthread_mutex_unlock(&fm);
}

static _Thread_local uint64_t me;
static uint64_t               next_id = 100;

uint64_t sd_lock_self(void)
{
  if (me == 0)
    me = __atomic_add_fetch(&next_id, 1, __ATOMIC_RELAXED);
  return me;
}

/* --- many threads --------------------------------------------------------- */

#define THREADS 6
#define ROUNDS  200000
static volatile unsigned long counter;
static volatile int           inside;
static volatile bool          overlap;

static void *hammer(void *arg)
{
  (void)arg;
  for (int i = 0; i < ROUNDS; i++) {
    sd_lock_take();
    if (__atomic_add_fetch(&inside, 1, __ATOMIC_RELAXED) != 1)
      overlap = true;
    counter++;
    __atomic_sub_fetch(&inside, 1, __ATOMIC_RELAXED);
    sd_lock_give();
  }
  return NULL;
}

/* --- a holder whose task ends ----------------------------------------------- */

static volatile int stage;

static void *ending_holder(void *arg)
{
  (void)arg;
  sd_lock_take();
  sd_lock_take();                         /* two levels */
  __atomic_store_n(&stage, 1, __ATOMIC_RELEASE);
  while (__atomic_load_n(&stage, __ATOMIC_ACQUIRE) != 2)
    usleep(1000);
  usleep(20000);                          /* the waiter asleep by now */
  check(sd_lock_ended(), "a task ending with the lock held lets it go");
  check(!sd_lock_ended(), "and a second end finds nothing held");
  return NULL;                            /* the thread ends, never giving back */
}

static volatile bool waiter_got;

static void *waiter(void *arg)
{
  (void)arg;
  __atomic_store_n(&stage, 2, __ATOMIC_RELEASE);
  sd_lock_take();
  waiter_got = true;
  check(sd_lock_depth() == 1, "the waiter holds one level once it has it");
  sd_lock_give();
  return NULL;
}

int main(void)
{
  pthread_t t[THREADS];

  /* Levels. */
  check(!sd_lock_mine(), "free at first");
  check(sd_lock_take(), "the first take takes it");
  check(sd_lock_mine() && sd_lock_depth() == 1, "held by the taker, one level");
  check(!sd_lock_take(), "the holder taking again does not wait on itself");
  check(sd_lock_depth() == 2, "two levels");
  check(!sd_lock_give(), "giving back the inner level keeps it");
  check(sd_lock_mine(), "still the holder's");
  check(sd_lock_give(), "giving back the outer level frees it");
  check(!sd_lock_mine(), "free again");
  check(!sd_lock_give(), "a give by a thread that does not hold it does nothing");
  check(!sd_lock_ended(), "an end with nothing held lets nothing go");

  /* An end lets every level go. */
  sd_lock_take();
  sd_lock_take();
  sd_lock_take();
  check(sd_lock_ended(), "an end with three levels held lets go");
  check(!sd_lock_mine(), "and nothing is held after");
  check(sd_lock_take(), "it can be taken again");
  sd_lock_give();

  /* A holder on another thread, a waiter asleep, the holder's task ending. */
  pthread_create(&t[0], NULL, ending_holder, NULL);
  while (__atomic_load_n(&stage, __ATOMIC_ACQUIRE) != 1)
    usleep(1000);
  check(!sd_lock_mine(), "another thread's lock is not this one's");
  waits = 0;
  pthread_create(&t[1], NULL, waiter, NULL);
  pthread_join(t[0], NULL);
  pthread_join(t[1], NULL);
  check(waiter_got, "the waiter has the lock after the holder's task ended");
  check(waits > 0, "and it slept for it, not spun");
  check(sd_lock_take(), "free at the end of it");
  sd_lock_give();

  /* Many threads at once. */
  waits = wakes = 0;
  for (int i = 0; i < THREADS; i++)
    pthread_create(&t[i], NULL, hammer, NULL);
  for (int i = 0; i < THREADS; i++)
    pthread_join(t[i], NULL);
  check(counter == (unsigned long)THREADS * ROUNDS, "every take counted, none lost");
  check(!overlap, "never two holders at once");
  check(!sd_lock_mine() && sd_lock_take(), "free after the threads");
  sd_lock_give();
  printf("sdlocktest: %u checks, %u failed (%lu sleeps, %lu wakes among %d threads)\n",
         checks, failed, waits, wakes, THREADS);
  return failed != 0;
}
