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
/* aiwrite: AIEngine's saved prompt state as the disc sees it, without the
 * model (17/12/2026: both boards froze seconds after AIEngine wrote a 69 MB
 * state).  aiwrite <POSIX file> [<MB> [<chunk KB>] [read]]: writes MB
 * (default 70) in fwrite calls of chunk KB (default 1216, one layer's K or
 * V as llama.cpp writes it), then reads it back in the same chunks if
 * "read", saying how long each took and printing a line each 10 MB.
 * "aiwrite -spin <n> <seconds>": n threads at priority 1 spinning flat
 * out (yielding now and then, as ggml's workers do) for the time given,
 * the engine's load without the model; with a file after it, the write
 * as well while they spin.
 * "aiwrite -engine <file> [<MB of model> [<seconds>]]": the engine's
 * pattern exactly, without the model: <MB> (default 550) of memory
 * claimed and touched, as the model is; a 66 MB state written as
 * llama.cpp writes one (a header, the tokens, then per layer a few small
 * writes and one of 1216 KB copied out of a larger buffer first); then at
 * once 3 threads at priority 1 multiplying matrices for <seconds>
 * (default 120) while the written data goes back to the disc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <stdint.h>

#include "kernel.h"
#include "swis.h"
#include "osthread.h"

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

static volatile bool spin_on = true;
static volatile unsigned long spins;
static volatile double sink;

/* Real compute, as ggml's workers: 128x128 matrix products over and over,
 * yielding between them. */
static void matmul(void *arg)
{
  (void)arg;
  static __thread float a[128 * 128], b[128 * 128], c[128 * 128];
  for (int i = 0; i < 128 * 128; i++) { a[i] = (float)(i % 7); b[i] = (float)(i % 5); }
  while (spin_on) {
    for (int i = 0; i < 128; i++)
      for (int j = 0; j < 128; j++) {
        float t = 0;
        for (int k = 0; k < 128; k++) t += a[i * 128 + k] * b[k * 128 + j];
        c[i * 128 + j] = t;
      }
    sink += c[5];
    spins++;
    (void)_swix(OS_Thread, _IN(0), 5);
  }
}

static int engine_mode(int argc, char **argv)
{
  const char *file = argv[2];
  long mb = argc > 3 ? atol(argv[3]) : 550, secs = argc > 4 ? atol(argv[4]) : 120;
  size_t model = (size_t)mb << 20, layer = 1216u * 1024;
  char *m = malloc(model), *kv = malloc(layer * 2 + 4096), *tmp = NULL;
  osthread_t th[3];
  osthread_attr_t at = OSTHREAD_ATTR_DEFAULT;
  if (!m || !kv) { printf("no memory\n"); return 1; }
  for (size_t i = 0; i < model; i += 4096) m[i] = (char)i;          /* touched, as a loaded model */
  for (size_t i = 0; i < layer * 2; i++) kv[i] = (char)(i * 13);
  printf("%ld MB claimed and touched\n", mb);
  fflush(stdout);
  FILE *f = fopen(file, "wb");
  if (!f) { printf("cannot open %s\n", file); return 1; }
  double a = now();
  uint32_t u = 0x47475346, toks[1141];
  for (int i = 0; i < 1141; i++) toks[i] = (uint32_t)i;
  fwrite(&u, 4, 1, f);
  fwrite(&u, 4, 1, f);
  u = 1141;
  fwrite(&u, 4, 1, f);
  fwrite(toks, sizeof toks, 1, f);
  for (int l = 0; l < 28; l++)
    for (int kvn = 0; kvn < 2; kvn++) {
      uint32_t hdr[3] = { (uint32_t)l, 8, (uint32_t)layer };
      fwrite(&hdr[0], 4, 1, f);
      fwrite(&hdr[1], 4, 1, f);
      fwrite(&hdr[2], 8, 1, f);
      tmp = realloc(tmp, layer);                     /* ggml_backend_tensor_get into a temporary */
      memcpy(tmp, kv + (size_t)kvn * layer, layer);
      if (fwrite(tmp, layer, 1, f) != 1) { printf("write failed at layer %d\n", l); return 1; }
    }
  fclose(f);
  printf("state written: 66 MB in %.1f s\n", now() - a);
  fflush(stdout);
  at.priority = 1;
  at.name = "aiwrite matmul";
  at.stack_size = 256 * 1024;
  for (int i = 0; i < 3; i++) osthread_create(&th[i], &at, matmul, NULL);
  a = now();
  double next = 5;
  while (now() - a < secs) {
    (void)_swix(OS_Thread, _IN(0), 5);
    if (now() - a > next) { printf("computing, %.0f s, %lu products\n", now() - a, spins); fflush(stdout); next += 5; }
  }
  spin_on = false;
  for (int i = 0; i < 3; i++) osthread_join(&th[i]);
  printf("done: %lu products\n", spins);
  return 0;
}

static void spinner(void *arg)
{
  (void)arg;
  while (spin_on) {
    for (volatile int i = 0; i < 200000; i++) { }
    spins++;
    (void)_swix(OS_Thread, _IN(0), 5);      /* Yield, as ggml's sched_yield */
  }
}

int main(int argc, char **argv)
{
  osthread_t th[8];
  int nspin = 0;
  long secs = 0;
  double started = now();
  if (argc > 2 && !strcmp(argv[1], "-o")) {      /* the output to a file (WimpTask gives no other) */
    if (!freopen(argv[2], "w", stdout)) return 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    argv += 2;
    argc -= 2;
  }
  if (argc > 2 && !strcmp(argv[1], "-engine")) return engine_mode(argc, argv);
  if (argc > 3 && !strcmp(argv[1], "-spin")) {
    osthread_attr_t at = OSTHREAD_ATTR_DEFAULT;
    secs = atol(argv[3]);
    nspin = atoi(argv[2]);
    if (nspin > 8) nspin = 8;
    at.priority = 1;
    at.name = "aiwrite spin";
    for (int i = 0; i < nspin; i++) osthread_create(&th[i], &at, spinner, NULL);
    printf("%d threads spinning\n", nspin);
    fflush(stdout);
    argv += 3;
    argc -= 3;
    if (argc < 2) {
      double a = now();
      while (now() - a < secs) (void)_swix(OS_Thread, _IN(0), 5);
    }
  }
  if (argc < 2) { printf("aiwrite <file> [MB [chunk KB [read]]]\n"); return 1; }
  long mb = argc > 2 ? atol(argv[2]) : 70, kb = argc > 3 ? atol(argv[3]) : 1216;
  int rd = argc > 4 && !strcmp(argv[4], "read");
  size_t chunk = (size_t)kb * 1024, total = (size_t)mb << 20, done = 0, next = 10u << 20;
  char *buf = malloc(chunk);
  if (!buf) { printf("no memory for %ld KB\n", kb); return 1; }
  for (size_t i = 0; i < chunk; i++) buf[i] = (char)(i * 131 + 7);
  FILE *f = fopen(argv[1], "wb");
  if (!f) { printf("cannot open %s\n", argv[1]); return 1; }
  double a = now();
  while (done < total) {
    size_t n = total - done < chunk ? total - done : chunk;
    if (fwrite(buf, n, 1, f) != 1) { printf("write failed at %zu bytes\n", done); return 1; }
    done += n;
    if (done >= next) { printf("written %zu MB, %.1f s\n", done >> 20, now() - a); fflush(stdout); next += 10u << 20; }
  }
  fclose(f);
  printf("wrote %ld MB in %.1f s\n", mb, now() - a);
  if (rd) {
    f = fopen(argv[1], "rb");
    a = now();
    done = 0;
    while (f && fread(buf, 1, chunk, f) > 0) done += chunk;
    if (f) fclose(f);
    printf("read %zu MB in %.1f s\n", done >> 20, now() - a);
  }
  while (nspin && now() - started < secs) (void)_swix(OS_Thread, _IN(0), 5);   /* the spin goes on for its time */
  spin_on = false;
  for (int i = 0; i < nspin; i++) osthread_join(&th[i]);
  if (nspin) printf("spinners stopped after %lu rounds\n", spins);
  return 0;
}
