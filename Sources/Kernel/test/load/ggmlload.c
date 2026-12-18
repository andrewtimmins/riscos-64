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

/* ggmlload: llama.cpp's prompt prefill as the kernel sees it, without the
 * model (tkhang, 18/12/2026: the Pinebook and the Pi 5 were restarted by
 * the watchdog a minute or two into AIEngine's first long prefill).
 *
 * ggml's CPU thread pool (upstream ggml-cpu.c), on OS_Thread and OS_Futex
 * as AIEngine's shim (Sources.Lib.llama riscos64.ggml-threads.h) puts it:
 *
 *   - n threads, the main one among them, at time-shared priority 0;
 *   - each graph (one batch of tokens) started by the main thread with
 *     the pool's mutex held and a condition broadcast; a worker with no
 *     graph polls the graph counter (poll x 128K rounds of the yield
 *     instruction) and then waits on the condition;
 *   - in each graph, LAYERS x OPS operations, each a slice of a matrix
 *     product per thread over weights streamed from a large buffer (int8
 *     rows times float activations, as the Q4/Q8 dot products are), and
 *     after each ggml's barrier: a sequentially consistent fetch-and-add,
 *     the last one through moving the "passed" count on, the rest
 *     spinning on it with the yield instruction, never a system call;
 *   - between graphs, every other one, a short wait in the main thread
 *     (the engine sending its tokens), so the workers do go to sleep.
 *
 * ggmlload [-t <threads>] [-m <MB of weights>] [-s <seconds>] [-p <poll>]
 *          [-g <ms between graphs>] [-r <rows an op>] [-y] [-o <file>]
 * defaults: CPUs - 1 threads (at most 4, as AIEngine), 400 MB, 300 s,
 * poll 50 (ggml's), 20 ms; -y yields (OS_Thread 5) in the barrier's spin
 * instead, as aiwrite -spin did; -r 16 -g 0 is token generation's shape
 * (tiny ops, barriers by the thousand a second).  A line a second: graphs, barriers, the
 * slowest barrier, the time. */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "kernel.h"
#include "osthread.h"
#include "swis.h"

#define LAYERS  28
#define OPS     8
#define COLS    1024
#define TOKENS  16
#define MAXT    16

static int      n_threads = 0;
static long     weights_mb = 400, seconds = 300, poll = 50, gap_ms = 20, op_rows = 0;
static bool     os_yield;

static int8_t  *weights;
static size_t   rows_total;
static float    acts[TOKENS][COLS];
static float   *out;

static osmutex_t           pool_mutex = OSMUTEX_INIT;
static oscond_t            pool_cond = OSCOND_INIT;
static _Atomic int         n_graph;
static _Atomic int         n_barrier, n_barrier_passed;
static _Atomic bool        stop;
static _Atomic uint64_t    barriers;
static _Atomic uint64_t    slowest_ns;
static size_t              cursor;         /* row the graph's first op starts at */

static uint64_t now_ns(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static inline void relax(void)
{
  __asm__ volatile("yield" ::: "memory");
}

/* ggml_barrier, as upstream. */
static void barrier(void)
{
  uint64_t t0 = now_ns(), d;
  int      passed = atomic_load_explicit(&n_barrier_passed, memory_order_relaxed);
  int      arrived = atomic_fetch_add_explicit(&n_barrier, 1, memory_order_seq_cst);

  if (arrived == n_threads - 1) {
    atomic_store_explicit(&n_barrier, 0, memory_order_relaxed);
    atomic_fetch_add_explicit(&n_barrier_passed, 1, memory_order_seq_cst);
    atomic_fetch_add_explicit(&barriers, 1, memory_order_relaxed);
    return;
  }
  while (atomic_load_explicit(&n_barrier_passed, memory_order_relaxed) == passed) {
    if (os_yield)
      (void)_swix(OS_Thread, _IN(0), 5);
    else
      relax();
  }
  atomic_fetch_add_explicit(&n_barrier_passed, 0, memory_order_seq_cst);
  d = now_ns() - t0;
  {
    uint64_t was = atomic_load_explicit(&slowest_ns, memory_order_relaxed);
    while (d > was && !atomic_compare_exchange_weak(&slowest_ns, &was, d))
      ;
  }
}

/* One op: this thread's share of rows starting at first. */
static void op(int ith, size_t first, size_t rows)
{
  size_t from = first + rows * (size_t)ith / (size_t)n_threads;
  size_t to = first + rows * (size_t)(ith + 1) / (size_t)n_threads;

  for (size_t r = from; r < to; r++) {
    const int8_t *w = weights + (r % rows_total) * COLS;
    for (int t = 0; t < TOKENS; t++) {
      float s = 0;
      for (int k = 0; k < COLS; k++)
        s += (float)w[k] * acts[t][k];
      out[(r % 4096) * TOKENS + t] = s;
    }
  }
}

static void graph(int ith, size_t first)
{
  size_t rows = rows_total / (LAYERS * OPS);
  if (rows < 64)
    rows = 64;
  for (int l = 0; l < LAYERS; l++)
    for (int o = 0; o < OPS; o++) {
      op(ith, first + (size_t)(l * OPS + o) * rows, op_rows > 0 ? (size_t)op_rows : rows / 8);
      barrier();
    }
}

/* ggml_graph_compute_check_for_work: poll, then wait on the condition. */
static void worker(void *arg)
{
  int ith = (int)(intptr_t)arg, seen = 0;

  for (;;) {
    uint64_t rounds = 1024ul * 128 * (uint64_t)poll, i;
    int      g = 0;

    for (i = 0; i < rounds; i++) {
      if ((g = atomic_load_explicit(&n_graph, memory_order_relaxed)) != seen ||
          atomic_load(&stop))
        break;
      relax();
    }
    if (i == rounds) {
      osmutex_lock(&pool_mutex);
      while ((g = atomic_load(&n_graph)) == seen && !atomic_load(&stop))
        oscond_wait(&pool_cond, &pool_mutex, -1);
      osmutex_unlock(&pool_mutex);
    }
    if (atomic_load(&stop))
      return;
    seen = g;
    atomic_thread_fence(memory_order_seq_cst);
    graph(ith, cursor);
  }
}

int main(int argc, char **argv)
{
  osthread_t threads[MAXT];
  uint64_t   start, next_line, graphs = 0;
  long       cpus = sysconf(_SC_NPROCESSORS_ONLN);

  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-t") && i + 1 < argc) n_threads = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-m") && i + 1 < argc) weights_mb = atol(argv[++i]);
    else if (!strcmp(argv[i], "-s") && i + 1 < argc) seconds = atol(argv[++i]);
    else if (!strcmp(argv[i], "-p") && i + 1 < argc) poll = atol(argv[++i]);
    else if (!strcmp(argv[i], "-g") && i + 1 < argc) gap_ms = atol(argv[++i]);
    else if (!strcmp(argv[i], "-r") && i + 1 < argc) op_rows = atol(argv[++i]);
    else if (!strcmp(argv[i], "-o") && i + 1 < argc) {
      if (freopen(argv[++i], "w", stdout) == NULL) return 1;
    }
    else if (!strcmp(argv[i], "-y")) os_yield = true;
    else {
      fprintf(stderr, "ggmlload [-t threads] [-m MB] [-s seconds] [-p poll] [-g ms] [-r rows] [-y] [-o file]\n");
      return 1;
    }
  }
  if (n_threads <= 0)
    n_threads = cpus > 4 ? 4 : cpus > 1 ? (int)cpus - 1 : 1;
  if (n_threads > MAXT)
    n_threads = MAXT;
  osthread_set_scheduling(0, OSTHREAD_TIMESHARED, 0, -2);

  rows_total = ((size_t)weights_mb << 20) / COLS;
  weights = malloc(rows_total * COLS);
  out = malloc(4096 * TOKENS * sizeof(float));
  if (weights == NULL || out == NULL) {
    printf("ggmlload: no memory for %ld MB\n", weights_mb);
    return 1;
  }
  for (size_t i = 0; i < rows_total * COLS; i++)
    weights[i] = (int8_t)((i * 2654435761u) >> 24);
  for (int t = 0; t < TOKENS; t++)
    for (int k = 0; k < COLS; k++)
      acts[t][k] = (float)((t * 31 + k) % 17) / 17.0f;
  printf("ggmlload: %d threads of %ld CPUs, %ld MB of weights, %ld s, poll %ld, %ld ms "
         "between graphs, barrier spins with %s\n", n_threads, cpus, weights_mb, seconds,
         poll, gap_ms, os_yield ? "OS_Thread 5" : "the yield instruction");
  fflush(stdout);

  for (int i = 1; i < n_threads; i++) {
    osthread_attr_t attr = OSTHREAD_ATTR_DEFAULT;
    attr.stack_size = 256 * 1024;
    attr.name = "ggmlload worker";
    if (osthread_create(&threads[i], &attr, worker, (void *)(intptr_t)i) != NULL) {
      fprintf(stderr, "ggmlload: no thread %d\n", i);
      return 1;
    }
  }

  start = now_ns();
  next_line = start + 1000000000u;
  while (now_ns() - start < (uint64_t)seconds * 1000000000u) {
    /* ggml_graph_compute_kickoff */
    osmutex_lock(&pool_mutex);
    cursor = (cursor + rows_total / 7) % rows_total;
    atomic_thread_fence(memory_order_seq_cst);
    atomic_fetch_add(&n_graph, 1);
    oscond_broadcast(&pool_cond);
    osmutex_unlock(&pool_mutex);
    graph(0, cursor);
    graphs++;
    if (gap_ms > 0 && (graphs & 1) == 0)
      usleep((useconds_t)gap_ms * 1000u);
    if (now_ns() >= next_line) {
      printf("ggmlload: %4llu s: %llu graphs, %llu barriers, slowest barrier %llu us\n",
             (unsigned long long)((now_ns() - start) / 1000000000u),
             (unsigned long long)graphs, (unsigned long long)atomic_load(&barriers),
             (unsigned long long)(atomic_exchange(&slowest_ns, 0) / 1000u));
      fflush(stdout);
      next_line += 1000000000u;
    }
  }
  osmutex_lock(&pool_mutex);
  atomic_store(&stop, true);
  oscond_broadcast(&pool_cond);
  osmutex_unlock(&pool_mutex);
  for (int i = 1; i < n_threads; i++)
    osthread_join(&threads[i]);
  printf("ggmlload: done, %llu graphs, %llu barriers\n", (unsigned long long)graphs,
         (unsigned long long)atomic_load(&barriers));
  return 0;
}
