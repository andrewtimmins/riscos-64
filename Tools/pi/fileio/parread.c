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

/* parread: readers of different files on one disc at once, as a POSIX
 * program sees them (17/12/2026, tfslocks; Tools.pi.fileio parread.sh
 * runs it on a board).
 *
 *   parread <directory> <files> <megabytes> <seconds> [writers [output]]
 *
 * In <directory>: <files> files of <megabytes> each (pr0, pr1, ...), made
 * once with known contents (each 64 KB piece a function of the file and
 * the piece) and kept between runs, so that a second run on another
 * kernel reads the same files.  Then, each for <seconds>:
 *   one     one reader, file 0, opened, read through in 64 KB read()s and
 *           closed, round and round
 *   many    <files> readers, one a file, the same
 *   mixed   the same, with [writers] more threads (default 2) each
 *           writing a file of its own 64 KB at a time and removing it
 * One line per figure, "parread: name value unit": MB/s in all, and each
 * 64 KB read's latency (p50, p99, max), plus lookups a second (stat of
 * every file in turn, from every reader thread at once, in "stat").
 * Every byte every reader reads is checked against what it should be,
 * and the last lines are each file's MD5 and "parread: ok" or
 * "parread: FAILED".
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define PIECE 65536u
#define LATS  200000u

static const char *dir;
static int         nfiles, nwriters;
static uint64_t    file_bytes;
static atomic_bool stop;
static atomic_int  bad;

static double now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* Piece k of file f: words of a simple generator seeded by both. */
static void piece_of(int f, uint64_t k, uint8_t *p)
{
  uint64_t s = 0x9E3779B97F4A7C15ull * (uint64_t)(f + 1) ^ (k * 0xBF58476D1CE4E5B9ull) ^ 1;

  for (unsigned i = 0; i < PIECE; i += 8) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    memcpy(p + i, &s, 8);
  }
}

static void name_of(char *out, size_t size, const char *stem, int f)
{
  snprintf(out, size, "%s/%s%d", dir, stem, f);
}

/* --- MD5 (RFC 1321) ------------------------------------------------------- */

typedef struct {
  uint32_t a, b, c, d;
  uint64_t bytes;
  uint8_t  buf[64];
} md5_t;

static const uint32_t K[64] = {
  0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
  0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
  0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
  0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
  0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
  0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
  0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
  0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
static const uint8_t R[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                               5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                               4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                               6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };

static void md5_block(md5_t *m, const uint8_t *p)
{
  uint32_t w[16], a = m->a, b = m->b, c = m->c, d = m->d;

  for (int i = 0; i < 16; i++)
    w[i] = (uint32_t)p[i * 4] | (uint32_t)p[i * 4 + 1] << 8 | (uint32_t)p[i * 4 + 2] << 16 |
           (uint32_t)p[i * 4 + 3] << 24;
  for (int i = 0; i < 64; i++) {
    uint32_t f, g, t;

    if (i < 16)      { f = (b & c) | (~b & d); g = (uint32_t)i; }
    else if (i < 32) { f = (d & b) | (~d & c); g = (5u * i + 1u) % 16u; }
    else if (i < 48) { f = b ^ c ^ d;          g = (3u * i + 5u) % 16u; }
    else             { f = c ^ (b | ~d);       g = (7u * i) % 16u; }
    t = d;
    d = c;
    c = b;
    f += a + K[i] + w[g];
    b += (f << R[i]) | (f >> (32 - R[i]));
    a = t;
  }
  m->a += a; m->b += b; m->c += c; m->d += d;
}

static void md5_start(md5_t *m)
{
  m->a = 0x67452301; m->b = 0xefcdab89; m->c = 0x98badcfe; m->d = 0x10325476; m->bytes = 0;
}

static void md5_add(md5_t *m, const uint8_t *p, size_t n)
{
  while (n != 0) {
    unsigned at = (unsigned)(m->bytes % 64), take = 64 - at < n ? 64 - at : (unsigned)n;

    memcpy(m->buf + at, p, take);
    m->bytes += take;
    p += take;
    n -= take;
    if (m->bytes % 64 == 0)
      md5_block(m, m->buf);
  }
}

static void md5_end(md5_t *m, char out[33])
{
  uint64_t bits = m->bytes * 8;
  uint8_t  pad = 0x80, zero = 0, len[8];

  md5_add(m, &pad, 1);
  while (m->bytes % 64 != 56)
    md5_add(m, &zero, 1);
  for (int i = 0; i < 8; i++)
    len[i] = (uint8_t)(bits >> (8 * i));
  md5_add(m, len, 8);
  uint32_t v[4] = { m->a, m->b, m->c, m->d };
  for (int i = 0; i < 16; i++)
    sprintf(out + 2 * i, "%02x", (unsigned)(uint8_t)(v[i / 4] >> (8 * (i % 4))));
}

/* --- the files ------------------------------------------------------------ */

static int make_files(void)
{
  uint8_t *p = malloc(PIECE);

  for (int f = 0; f < nfiles; f++) {
    char        name[512];
    struct stat st;
    int         fd;

    name_of(name, sizeof name, "pr", f);
    if (stat(name, &st) == 0 && (uint64_t)st.st_size == file_bytes)
      continue;                           /* kept from a run before */
    if ((fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) {
      printf("parread: cannot make %s: %s\n", name, strerror(errno));
      return 1;
    }
    for (uint64_t k = 0; k < file_bytes / PIECE; k++) {
      piece_of(f, k, p);
      if (write(fd, p, PIECE) != (ssize_t)PIECE) {
        printf("parread: cannot write %s: %s\n", name, strerror(errno));
        close(fd);
        return 1;
      }
    }
    fsync(fd);
    close(fd);
  }
  free(p);
  return 0;
}

typedef struct {
  int           file;
  bool          writer;
  uint64_t      bytes;
  unsigned long n;
  double        *lat;
} job_t;

static void *reader(void *arg)
{
  job_t   *j = arg;
  uint8_t *got = malloc(PIECE), *want = malloc(PIECE);
  char     name[512];

  name_of(name, sizeof name, j->writer ? "pw" : "pr", j->file);
  while (!atomic_load(&stop)) {
    if (j->writer) {
      int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);

      if (fd < 0) {
        atomic_fetch_add(&bad, 1);
        break;
      }
      piece_of(100 + j->file, 0, want);
      for (uint64_t k = 0; k < file_bytes / PIECE && !atomic_load(&stop); k++) {
        if (write(fd, want, PIECE) != (ssize_t)PIECE) {
          atomic_fetch_add(&bad, 1);
          break;
        }
        j->bytes += PIECE;
      }
      close(fd);
      unlink(name);
      continue;
    }
    int fd = open(name, O_RDONLY);

    if (fd < 0) {
      printf("parread: cannot open %s: %s\n", name, strerror(errno));
      atomic_fetch_add(&bad, 1);
      break;
    }
    for (uint64_t k = 0; k < file_bytes / PIECE && !atomic_load(&stop); k++) {
      double  t0 = now();
      ssize_t r = read(fd, got, PIECE);

      if (j->n < LATS)
        j->lat[j->n] = now() - t0;
      j->n++;
      if (r != (ssize_t)PIECE) {
        printf("parread: short read of %s at %llu\n", name, (unsigned long long)k);
        atomic_fetch_add(&bad, 1);
        break;
      }
      piece_of(j->file, k, want);
      if (memcmp(got, want, PIECE) != 0) {
        printf("parread: FAILED: %s piece %llu is not what was written\n", name,
               (unsigned long long)k);
        atomic_fetch_add(&bad, 1);
      }
      j->bytes += PIECE;
    }
    close(fd);
  }
  free(got);
  free(want);
  return NULL;
}

static int cmp(const void *a, const void *b)
{
  double x = *(const double *)a, y = *(const double *)b;

  return x < y ? -1 : x > y;
}

static void phase(const char *what, int readers, int writers, double seconds)
{
  int           all = readers + writers;
  job_t        *j = calloc((size_t)all, sizeof *j);
  pthread_t    *id = calloc((size_t)all, sizeof *id);
  double        t0, t1, *lat;
  uint64_t      rb = 0, wb = 0;
  unsigned long n = 0;

  for (int i = 0; i < all; i++) {
    j[i].file = i < readers ? i : i - readers;
    j[i].writer = i >= readers;
    j[i].lat = malloc(LATS * sizeof(double));
  }
  atomic_store(&stop, false);
  t0 = now();
  for (int i = 0; i < all; i++)
    pthread_create(&id[i], NULL, reader, &j[i]);
  {
    struct timespec s = { (time_t)seconds, 0 };
    nanosleep(&s, NULL);
  }
  atomic_store(&stop, true);
  for (int i = 0; i < all; i++)
    pthread_join(id[i], NULL);
  t1 = now();
  for (int i = 0; i < all; i++) {
    if (j[i].writer)
      wb += j[i].bytes;
    else {
      rb += j[i].bytes;
      n += j[i].n < LATS ? j[i].n : LATS;
    }
  }
  lat = malloc((n + 1) * sizeof(double));
  n = 0;
  for (int i = 0; i < readers; i++)
    for (unsigned long k = 0; k < j[i].n && k < LATS; k++)
      lat[n++] = j[i].lat[k];
  qsort(lat, n, sizeof(double), cmp);
  printf("parread: %s-readers %d\n", what, readers);
  printf("parread: %s-read %.1f MB/s\n", what, (double)rb / (t1 - t0) / 1048576.0);
  if (writers)
    printf("parread: %s-write %.1f MB/s\n", what, (double)wb / (t1 - t0) / 1048576.0);
  printf("parread: %s-p50 %.0f us\n", what, n ? lat[n / 2] * 1e6 : 0.0);
  printf("parread: %s-p99 %.0f us\n", what, n ? lat[n * 99 / 100] * 1e6 : 0.0);
  printf("parread: %s-max %.0f us\n", what, n ? lat[n - 1] * 1e6 : 0.0);
  fflush(stdout);
  for (int i = 0; i < all; i++)
    free(j[i].lat);
  free(lat);
  free(j);
  free(id);
}

/* Every reader stats every file in turn: the lookups (the kernel's names
 * lock and the driver's directory lock) and nothing else. */
static atomic_ulong stats;

static void *statter(void *arg)
{
  (void)arg;
  while (!atomic_load(&stop))
    for (int f = 0; f < nfiles && !atomic_load(&stop); f++) {
      char        name[512];
      struct stat st;

      name_of(name, sizeof name, "pr", f);
      if (stat(name, &st) != 0)
        atomic_fetch_add(&bad, 1);
      atomic_fetch_add(&stats, 1);
    }
  return NULL;
}

static void stat_phase(int threads, double seconds)
{
  pthread_t *id = calloc((size_t)threads, sizeof *id);
  double     t0, t1;

  atomic_store(&stop, false);
  atomic_store(&stats, 0);
  t0 = now();
  for (int i = 0; i < threads; i++)
    pthread_create(&id[i], NULL, statter, NULL);
  {
    struct timespec s = { (time_t)seconds, 0 };
    nanosleep(&s, NULL);
  }
  atomic_store(&stop, true);
  for (int i = 0; i < threads; i++)
    pthread_join(id[i], NULL);
  t1 = now();
  printf("parread: stat-%d %.0f per second\n", threads, (double)atomic_load(&stats) / (t1 - t0));
  fflush(stdout);
  free(id);
}

int main(int argc, char **argv)
{
  double seconds;

  if (argc < 5) {
    fprintf(stderr, "parread <directory> <files> <megabytes> <seconds> [writers]\n");
    return 2;
  }
  dir = argv[1];
  nfiles = atoi(argv[2]);
  file_bytes = (uint64_t)atoll(argv[3]) << 20;
  seconds = atof(argv[4]);
  nwriters = argc > 5 ? atoi(argv[5]) : 2;
  /* Its lines to a file of its own if asked (parread.sh): a program's
   * stdout redirected by *WimpTask's { > } came back as 26 bytes of
   * nothing on the Pi 5, 17/12/2026. */
  if (argc > 6 && freopen(argv[6], "w", stdout) == NULL)
    return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (nfiles < 1 || nfiles > 64 || file_bytes < PIECE)
    return 2;
  if (make_files() != 0)
    return 1;
  phase("one", 1, 0, seconds);
  phase("many", nfiles, 0, seconds);
  phase("mixed", nfiles, nwriters, seconds);
  stat_phase(1, seconds / 2);
  stat_phase(nfiles, seconds / 2);
  /* Each file whole, once more, and its MD5. */
  for (int f = 0; f < nfiles; f++) {
    char     name[512], hex[33];
    uint8_t *got = malloc(PIECE), *want = malloc(PIECE);
    md5_t    m;
    int      fd;

    name_of(name, sizeof name, "pr", f);
    md5_start(&m);
    if ((fd = open(name, O_RDONLY)) < 0) {
      atomic_fetch_add(&bad, 1);
      continue;
    }
    for (uint64_t k = 0; k < file_bytes / PIECE; k++) {
      if (read(fd, got, PIECE) != (ssize_t)PIECE) {
        atomic_fetch_add(&bad, 1);
        break;
      }
      piece_of(f, k, want);
      if (memcmp(got, want, PIECE) != 0)
        atomic_fetch_add(&bad, 1);
      md5_add(&m, got, PIECE);
    }
    close(fd);
    md5_end(&m, hex);
    printf("parread: md5 pr%d %s\n", f, hex);
    free(got);
    free(want);
  }
  printf("parread: %s\n", atomic_load(&bad) == 0 ? "ok" : "FAILED");
  return atomic_load(&bad) == 0 ? 0 : 1;
}
