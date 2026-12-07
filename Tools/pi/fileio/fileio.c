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

/* fileio: what a POSIX program's file reads and writes cost on a disc, as
 * Linux's own tools would measure them (Tools.pi.fileio run.sh runs it on
 * the boards; 26/11/2026, tfileio).
 *
 *   fileio <directory> [megabytes]      default 64
 *
 * In <directory>, with clock_gettime(CLOCK_MONOTONIC):
 *   write   <megabytes> in 64 KB write()s, then fsync and close: MB/s with
 *           and without the fsync
 *   read    the file back in 64 KB read()s, twice: the second is cached
 *   pread   512 bytes at random offsets, 20000 times: microseconds each
 *   pread4k 4096 bytes at random offsets, 20000 times
 *   small   500 files of 1 to 8 KB made, written and closed in one
 *           directory, as a tar unpack: files a second
 *   check   every byte of the big file read back against what was written
 * then everything it made removed.  One line per figure, "fileio: name
 * value unit", for run.sh to collect.
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static uint8_t pattern(uint64_t at)
{
  return (uint8_t)((at * 131u) ^ (at >> 9) ^ (at >> 17));
}

static void fill(uint8_t *b, uint64_t at, size_t n)
{
  for (size_t i = 0; i < n; i++)
    b[i] = pattern(at + i);
}

int main(int argc, char *argv[])
{
  static uint8_t piece[65536], back[65536];
  char           path[1024], dir[1024], name[1100];
  uint64_t       mb = argc > 2 ? strtoull(argv[2], NULL, 10) : 64, total, at;
  double         t0, t1, t2;
  int            fd, bad = 0;
  unsigned       seed = 12345;

  if (argc < 2) {
    fprintf(stderr, "fileio <directory> [megabytes]\n");
    return 2;
  }
  total = mb * 1024u * 1024u;
  snprintf(path, sizeof path, "%s/fileio-big", argv[1]);
  snprintf(dir, sizeof dir, "%s/fileio-small", argv[1]);

  /* write */
  if ((fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) {
    printf("fileio: FAILED open %s: %s\n", path, strerror(errno));
    return 1;
  }
  t0 = now();
  for (at = 0; at < total; at += sizeof piece) {
    fill(piece, at, sizeof piece);
    if (write(fd, piece, sizeof piece) != (ssize_t)sizeof piece) {
      printf("fileio: FAILED write at %llu: %s\n", (unsigned long long)at, strerror(errno));
      return 1;
    }
  }
  t1 = now();
  if (fsync(fd) != 0)
    printf("fileio: FAILED fsync: %s\n", strerror(errno));
  close(fd);
  t2 = now();
  printf("fileio: write %.1f MB/s (64 KB writes, %llu MB, before fsync)\n",
         (double)total / (t1 - t0) / 1e6, (unsigned long long)mb);
  printf("fileio: write+fsync %.1f MB/s\n", (double)total / (t2 - t0) / 1e6);

  /* read, twice */
  for (int pass = 0; pass < 2; pass++) {
    if ((fd = open(path, O_RDONLY)) < 0)
      return 1;
    t0 = now();
    for (at = 0; at < total; at += sizeof back)
      if (read(fd, back, sizeof back) != (ssize_t)sizeof back) {
        printf("fileio: FAILED read at %llu\n", (unsigned long long)at);
        return 1;
      }
    t1 = now();
    close(fd);
    printf("fileio: read%s %.1f MB/s (64 KB reads)\n", pass == 0 ? "" : "-again",
           (double)total / (t1 - t0) / 1e6);
  }

  /* pread, 512 and 4096 bytes, at random, the file open throughout */
  if ((fd = open(path, O_RDONLY)) < 0)
    return 1;
  for (int size = 512; size <= 4096; size *= 8) {
    const int n = 20000;

    t0 = now();
    for (int i = 0; i < n; i++) {
      seed = seed * 1103515245u + 12345u;
      at = ((uint64_t)seed % (total / (uint64_t)size)) * (uint64_t)size;
      if (pread(fd, back, (size_t)size, (off_t)at) != size || back[0] != pattern(at)) {
        printf("fileio: FAILED pread at %llu\n", (unsigned long long)at);
        bad++;
        break;
      }
    }
    t1 = now();
    printf("fileio: pread%s %.2f us (%d bytes at random, %d times)\n", size == 512 ? "" : "4k",
           (t1 - t0) / n * 1e6, size, n);
  }
  close(fd);

  /* small files, as a tar unpack */
  mkdir(dir, 0755);
  t0 = now();
  for (int i = 0; i < 500; i++) {
    size_t n = 1024u + (size_t)(i * 37 % 7168);

    snprintf(name, sizeof name, "%s/f%03d", dir, i);
    if ((fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0 ||
        write(fd, piece, n) != (ssize_t)n) {
      printf("fileio: FAILED small file %d: %s\n", i, strerror(errno));
      bad++;
      break;
    }
    close(fd);
  }
  t1 = now();
  printf("fileio: small %.0f files/s (500 of 1 to 8 KB, one directory, no fsync)\n",
         500.0 / (t1 - t0));
  for (int i = 0; i < 500; i++) {
    struct stat st;
    size_t      n = 1024u + (size_t)(i * 37 % 7168);

    snprintf(name, sizeof name, "%s/f%03d", dir, i);
    if (stat(name, &st) != 0 || (size_t)st.st_size != n) {
      printf("fileio: FAILED small file %d is %lld long, not %zu\n", i,
             (long long)st.st_size, n);
      bad++;
      break;
    }
  }

  /* check */
  if ((fd = open(path, O_RDONLY)) < 0)
    return 1;
  for (at = 0; at < total && !bad; at += sizeof back) {
    if (read(fd, back, sizeof back) != (ssize_t)sizeof back)
      bad++;
    fill(piece, at, sizeof piece);
    if (memcmp(piece, back, sizeof back) != 0) {
      printf("fileio: FAILED the big file differs at %llu\n", (unsigned long long)at);
      bad++;
    }
  }
  close(fd);

  for (int i = 0; i < 500; i++) {
    snprintf(name, sizeof name, "%s/f%03d", dir, i);
    unlink(name);
  }
  rmdir(dir);
  unlink(path);
  printf("fileio: %s\n", bad == 0 ? "ok" : "FAILED");
  return bad == 0 ? 0 : 1;
}
