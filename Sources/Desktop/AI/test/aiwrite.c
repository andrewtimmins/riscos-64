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
 * "read", saying how long each took and printing a line each 10 MB. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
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
  return 0;
}
