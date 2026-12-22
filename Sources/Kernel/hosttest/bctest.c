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

/* c.blockcache, unchanged, on the host's threads (17/12/2026, tblockcache):
 * readers copying out of pinned buffers with lock free, writers waiting
 * for their pins, the worker, syncs and the shrinker, all at once, every
 * byte checked against a model.  The kernel calls it makes are stand-ins
 * on POSIX threads (bcstub/), the device is memory (below).
 *
 * Running it (in Sources/Kernel/hosttest; neither is in `all`):
 *
 *   gmake work/bctest work/bctest-tsan
 *   ./work/bctest [-t s] [-r R] [-w W] [-plain] [-delay us] [-bench]
 *   setarch -R ./work/bctest-tsan -t 120 -r 8 -w 2
 *
 * ThreadSanitizer needs address space randomisation off on this Linux
 * (setarch -R).  -bench: R readers each going through 1 MB of its own,
 * held in the cache, 64 KB at a time, for -t seconds, no writers: the
 * reads a second and MB/s, R=1 against R=8, are what copying outside the
 * lock buys.  -plain: a driver with read and write only (version 1, the
 * stage), else version 4 with readv and writev and four commands at once.
 *
 * The device (64 KB stripes, each command holding the stripes it touches,
 * so that the device itself is atomic a command; a delay of up to -delay
 * microseconds before each, so that commands overlap):
 *   - R readers' regions of 4 MB, never written: each reader goes through
 *     its own 64 KB at a time (a stream), with random 4 KB reads among them
 *     and every fourth read in the shared region;
 *   - the shared region, 1 MB, written by one thread a few sectors at a
 *     time as the readers read it: each 512-byte sector read must be one
 *     whole version of that sector (never torn), no older than the last
 *     write finished before the read began and no newer than the last one
 *     begun when it ended;
 *   - W writers' regions of 2 MB, each written and read back by its own
 *     writer, checked exactly;
 *   - and five sectors more than a multiple of eight, read by the sync
 *     thread: the short last buffer.
 * Meanwhile one thread syncs and flushes, and one calls the cache's
 * shrinker and takes memory away and gives it back, so that pinned and
 * busy buffers are passed over and the cache reuses its oldest.  At the
 * end, blockcache_sync, then the device is compared with the model. */

#include "bchost.h"

#include "block.h"
#include "blockcache.h"
#include "reclaim.h"

#define SECTOR        512u
#define WORDS         (SECTOR / 8u)
#define MB_SECTORS    2048u
#define READER_SECT   (4u * MB_SECTORS)
#define SHARED_SECT   (1u * MB_SECTORS)
#define WRITER_SECT   (2u * MB_SECTORS)
#define TAIL_SECT     5u
#define STRIPE        128u                 /* sectors, 64 KB */
#define REQ           128u                 /* sectors, 64 KB */
#define THREADS_MOST  16u

static unsigned opt_seconds = 60, opt_readers = 8, opt_writers = 2, opt_delay = 20;
static bool     opt_plain, opt_bench;

static uint64_t shared_first, writer_first, tail_first, dev_sectors;

static volatile int stop;
static uint64_t     failures, progress;
static uint64_t     reads_done, bytes_read, writes_done;

static void fail(const char *fmt, ...)
{
  va_list ap;

  if (__atomic_add_fetch(&failures, 1, __ATOMIC_RELAXED) > 20)
    return;
  va_start(ap, fmt);
  fputs("FAIL: ", stdout);
  vprintf(fmt, ap);
  fputc('\n', stdout);
  va_end(ap);
  fflush(stdout);
}

static uint64_t now_ns(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static uint64_t rnd(uint64_t *s)
{
  uint64_t x = *s;

  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return *s = x;
}

/* --- what a sector holds: its number, a version, and words from both ---- */

static uint64_t word(uint64_t s, uint64_t v, unsigned i)
{
  uint64_t x = s * 0x9E3779B97F4A7C15ull ^ v * 0xC2B2AE3D27D4EB4Full ^ (i + 1u) * 0x165667B19E3779F9ull;

  x ^= x >> 29;
  x *= 0xBF58476D1CE4E5B9ull;
  return x ^ (x >> 32);
}

static void fill_sector(uint8_t *p, uint64_t s, uint64_t v)
{
  uint64_t w[WORDS];

  w[0] = s;
  w[1] = v;
  for (unsigned i = 2; i < WORDS; i++)
    w[i] = word(s, v, i);
  memcpy(p, w, SECTOR);
}

/* The version the sector holds whole, or ~0 if it is torn or not s's. */
static uint64_t sector_version(const uint8_t *p, uint64_t s, bool quick)
{
  uint64_t w[WORDS];

  memcpy(w, p, quick ? 16u : SECTOR);
  if (w[0] != s)
    return ~0ull;
  if (!quick)
    for (unsigned i = 2; i < WORDS; i++)
      if (w[i] != word(s, w[1], i))
        return ~0ull;
  return w[1];
}

/* --- the device ----------------------------------------------------------- */

typedef struct {
  uint8_t         *data;
  uint64_t         sectors;
  pthread_rwlock_t stripe[1024];
  uint64_t         reads, writes, in, most_in;
} fakedev_t;

static fakedev_t dev;

static void stripes(uint64_t sector, uint64_t count, bool write, bool lock)
{
  uint64_t a = sector / STRIPE, b = (sector + count - 1u) / STRIPE;

  for (uint64_t k = a; k <= b; k++) {
    pthread_rwlock_t *l = &dev.stripe[k % 1024u];
    if (!lock)
      pthread_rwlock_unlock(l);
    else if (write)
      pthread_rwlock_wrlock(l);
    else
      pthread_rwlock_rdlock(l);
  }
}

static void dev_delay(void)
{
  static __thread uint64_t seed;

  if (opt_delay == 0)
    return;
  if (seed == 0)
    seed = (uint64_t)(uintptr_t)&seed | 1u;
  usleep((useconds_t)(rnd(&seed) % opt_delay));
}

static void dev_enter(void)
{
  uint64_t n = __atomic_add_fetch(&dev.in, 1, __ATOMIC_RELAXED), m;

  m = __atomic_load_n(&dev.most_in, __ATOMIC_RELAXED);
  while (n > m && !__atomic_compare_exchange_n(&dev.most_in, &m, n, false, __ATOMIC_RELAXED,
                                               __ATOMIC_RELAXED))
    ;
}

static const void *dev_rw(bool write, uint64_t sector, uint32_t count, void *buf)
{
  if (sector + count > dev.sectors || count == 0) {
    fail("device: command of %u sectors at %llu is out of range", count,
         (unsigned long long)sector);
    return NULL;
  }
  dev_enter();
  dev_delay();
  stripes(sector, count, write, true);
  if (write)
    memcpy(dev.data + sector * SECTOR, buf, (size_t)count * SECTOR);
  else
    memcpy(buf, dev.data + sector * SECTOR, (size_t)count * SECTOR);
  stripes(sector, count, write, false);
  __atomic_add_fetch(write ? &dev.writes : &dev.reads, 1, __ATOMIC_RELAXED);
  __atomic_sub_fetch(&dev.in, 1, __ATOMIC_RELAXED);
  return NULL;
}

static const void *dev_read(void *h, uint64_t sector, uint32_t count, void *to)
{
  (void)h;
  return dev_rw(false, sector, count, to);
}

static const void *dev_write(void *h, uint64_t sector, uint32_t count, const void *from)
{
  (void)h;
  return dev_rw(true, sector, count, (void *)(uintptr_t)from);
}

static const void *dev_rwv(bool write, uint64_t sector, const block_segment_t *seg, uint32_t n)
{
  uint64_t count = 0;

  for (uint32_t k = 0; k < n; k++) {
    if (seg[k].bytes == 0 || seg[k].bytes % SECTOR != 0 || seg[k].phys != (uintptr_t)seg[k].addr)
      fail("device: segment %u of %u is wrong (%u bytes)", k, n, seg[k].bytes);
    count += seg[k].bytes / SECTOR;
  }
  if (sector + count > dev.sectors || count == 0) {
    fail("device: vectored command of %llu sectors at %llu is out of range",
         (unsigned long long)count, (unsigned long long)sector);
    return NULL;
  }
  dev_enter();
  dev_delay();
  stripes(sector, count, write, true);
  {
    uint8_t *at = dev.data + sector * SECTOR;
    for (uint32_t k = 0; k < n; k++) {
      if (write)
        memcpy(at, seg[k].addr, seg[k].bytes);
      else
        memcpy(seg[k].addr, at, seg[k].bytes);
      at += seg[k].bytes;
    }
  }
  stripes(sector, count, write, false);
  __atomic_add_fetch(write ? &dev.writes : &dev.reads, 1, __ATOMIC_RELAXED);
  __atomic_sub_fetch(&dev.in, 1, __ATOMIC_RELAXED);
  return NULL;
}

static const void *dev_readv(void *h, uint64_t sector, const block_segment_t *seg, uint32_t n)
{
  (void)h;
  return dev_rwv(false, sector, seg, n);
}

static const void *dev_writev(void *h, uint64_t sector, const block_segment_t *seg, uint32_t n)
{
  (void)h;
  return dev_rwv(true, sector, seg, n);
}

static block_driver_t driver;
static blockcache_dev_t cache;

/* --- the shared region's versions, each sector's ------------------------- */

static uint64_t *committed;   /* the last version whose write has returned */
static uint64_t *started;     /* the last version whose write has begun */

/* --- readers -------------------------------------------------------------- */

static void check_read(const uint8_t *buf, uint64_t sector, uint32_t count,
                       const uint64_t *lo, bool quick, const char *who)
{
  for (uint32_t k = 0; k < count; k++) {
    uint64_t s = sector + k, v = sector_version(buf + (size_t)k * SECTOR, s, quick);
    if (s >= shared_first && s < shared_first + SHARED_SECT) {
      uint64_t i = s - shared_first, hi = __atomic_load_n(&started[i], __ATOMIC_ACQUIRE);
      if (v == ~0ull || v < lo[k] || v > hi)
        fail("%s: shared sector %llu read version %llx, wanted %llu to %llu%s", who,
             (unsigned long long)s, (unsigned long long)v, (unsigned long long)lo[k],
             (unsigned long long)hi, v == ~0ull ? " (torn or wrong sector)" : "");
    } else if (v != 0)
      fail("%s: sector %llu read version %llx, wanted 0", who, (unsigned long long)s,
           (unsigned long long)v);
  }
}

static void read_checked(uint64_t sector, uint32_t count, uint8_t *buf, bool quick,
                         const char *who)
{
  uint64_t          lo[REQ];
  const os_error_t *e;

  for (uint32_t k = 0; k < count; k++) {
    uint64_t s = sector + k;
    lo[k] = s >= shared_first && s < shared_first + SHARED_SECT
              ? __atomic_load_n(&committed[s - shared_first], __ATOMIC_ACQUIRE) : 0;
  }
  e = blockcache_read(&cache, sector, count, buf);
  if (e != NULL)
    fail("%s: read of %u at %llu: %s", who, count, (unsigned long long)sector, e->errmess);
  else
    check_read(buf, sector, count, lo, quick, who);
  __atomic_add_fetch(&reads_done, 1, __ATOMIC_RELAXED);
  __atomic_add_fetch(&bytes_read, (uint64_t)count * SECTOR, __ATOMIC_RELAXED);
  __atomic_add_fetch(&progress, 1, __ATOMIC_RELAXED);
}

typedef struct {
  unsigned  id;
  pthread_t pt;
  char      name[24];
} worker_arg_t;

static void *reader(void *arg)
{
  worker_arg_t *a = arg;
  uint64_t      seed = 0x1234567ull * (a->id + 1u), first = (uint64_t)a->id * READER_SECT;
  uint64_t      pos = 0, spos = (uint64_t)a->id * 256u % SHARED_SECT;
  uint64_t      size = opt_bench ? MB_SECTORS : READER_SECT;
  uint8_t      *buf = malloc(REQ * SECTOR);

  while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
    uint64_t r = rnd(&seed) % 8u;
    if (!opt_bench && r == 0) {
      /* 4 KB anywhere in its region, not on a buffer's boundary */
      read_checked(first + rnd(&seed) % (size - 8u), 8u, buf, false, a->name);
    } else if (!opt_bench && r <= 2) {
      read_checked(shared_first + spos, REQ, buf, false, a->name);
      spos = (spos + REQ) % SHARED_SECT;
    } else {
      read_checked(first + pos, REQ, buf, opt_bench, a->name);
      pos = (pos + REQ) % size;
    }
  }
  free(buf);
  return NULL;
}

/* --- the shared region's writer ------------------------------------------- */

static void *shared_writer(void *arg)
{
  uint64_t  seed = 0xABCDEFull, v = 0;
  uint8_t  *buf = malloc(64u * SECTOR);

  (void)arg;
  while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
    uint32_t          n = 1u + (uint32_t)(rnd(&seed) % 64u);
    uint64_t          i = rnd(&seed) % (SHARED_SECT - n + 1u);
    const os_error_t *e;

    v++;
    for (uint32_t k = 0; k < n; k++) {
      fill_sector(buf + (size_t)k * SECTOR, shared_first + i + k, v);
      __atomic_store_n(&started[i + k], v, __ATOMIC_RELEASE);
    }
    e = blockcache_write(&cache, shared_first + i, n, buf);
    if (e != NULL)
      fail("shared writer: write of %u at %llu: %s", n, (unsigned long long)(shared_first + i),
           e->errmess);
    for (uint32_t k = 0; k < n; k++)
      __atomic_store_n(&committed[i + k], v, __ATOMIC_RELEASE);
    __atomic_add_fetch(&writes_done, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&progress, 1, __ATOMIC_RELAXED);
    if (rnd(&seed) % 4u == 0)
      usleep(50);
  }
  free(buf);
  return NULL;
}

/* --- writers of their own regions ------------------------------------------ */

static uint64_t *writer_model[THREADS_MOST];

static void *writer(void *arg)
{
  worker_arg_t *a = arg;
  uint64_t      seed = 0x9876543ull * (a->id + 7u), seq = 0;
  uint64_t      first = writer_first + (uint64_t)a->id * WRITER_SECT;
  uint64_t     *model = writer_model[a->id];
  uint8_t      *buf = malloc(256u * SECTOR);

  while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
    uint32_t          n = 1u + (uint32_t)(rnd(&seed) % 256u);
    uint64_t          i = rnd(&seed) % (WRITER_SECT - n + 1u);
    const os_error_t *e;

    if (rnd(&seed) % 3u != 0) {
      uint64_t v = ((uint64_t)(a->id + 1u) << 40) | ++seq;
      for (uint32_t k = 0; k < n; k++)
        fill_sector(buf + (size_t)k * SECTOR, first + i + k, v);
      e = blockcache_write(&cache, first + i, n, buf);
      if (e != NULL)
        fail("%s: write: %s", a->name, e->errmess);
      for (uint32_t k = 0; k < n; k++)
        model[i + k] = v;
      __atomic_add_fetch(&writes_done, 1, __ATOMIC_RELAXED);
    } else {
      e = blockcache_read(&cache, first + i, n, buf);
      if (e != NULL)
        fail("%s: read: %s", a->name, e->errmess);
      else
        for (uint32_t k = 0; k < n; k++) {
          uint64_t got = sector_version(buf + (size_t)k * SECTOR, first + i + k, false);
          if (got != model[i + k])
            fail("%s: sector %llu read back version %llx, wrote %llx", a->name,
                 (unsigned long long)(first + i + k), (unsigned long long)got,
                 (unsigned long long)model[i + k]);
        }
    }
    __atomic_add_fetch(&progress, 1, __ATOMIC_RELAXED);
  }
  free(buf);
  return NULL;
}

/* --- syncs, and memory taken away ----------------------------------------- */

static void *syncer(void *arg)
{
  uint64_t seed = 0x5555ull;
  uint8_t  buf[16 * SECTOR];

  (void)arg;
  while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
    const os_error_t *e = NULL;
    switch (rnd(&seed) % 4u) {
    case 0: e = blockcache_sync(&cache); break;
    case 1: e = blockcache_flush(&cache); break;
    case 2: e = blockcache_flush(NULL); break;
    default:
      read_checked(tail_first + 3u, (uint32_t)(dev_sectors - tail_first - 3u), buf, false,
                   "syncer");
      break;
    }
    if (e != NULL)
      fail("syncer: %s", e->errmess);
    usleep(2000u + (useconds_t)(rnd(&seed) % 10000u));
  }
  return NULL;
}

static uint64_t shrunk;

static void *pressure(void *arg)
{
  uint64_t            seed = 0x7777ull;
  reclaim_shrinker_t *s = __atomic_load_n(&bchost_shrinker, __ATOMIC_ACQUIRE);
  unsigned            k = 0;

  (void)arg;
  while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
    shrunk += s->scan(1u + rnd(&seed) % 512u, rnd(&seed) % 2u == 0);
    /* Half of each second the machine is short of memory: the cache
     * cannot grow and reuses its oldest buffers. */
    if (++k % 250u == 0)
      __atomic_store_n(&bchost_hog, (k / 250u) % 2u ? bchost_total_pages : 0,
                       __ATOMIC_RELAXED);
    usleep(2000);
  }
  __atomic_store_n(&bchost_hog, 0, __ATOMIC_RELAXED);
  return NULL;
}

/* --- the run -------------------------------------------------------------- */

static void usage(void)
{
  fprintf(stderr, "bctest [-t s] [-r R] [-w W] [-plain] [-delay us] [-bench]\n");
  exit(2);
}

int main(int argc, char **argv)
{
  worker_arg_t rd[THREADS_MOST], wr[THREADS_MOST];
  pthread_t    sw, sy, pr;
  uint64_t     t0, t1, last = 0;
  unsigned     still = 0;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) opt_seconds = (unsigned)atoi(argv[++i]);
    else if (strcmp(argv[i], "-r") == 0 && i + 1 < argc) opt_readers = (unsigned)atoi(argv[++i]);
    else if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) opt_writers = (unsigned)atoi(argv[++i]);
    else if (strcmp(argv[i], "-delay") == 0 && i + 1 < argc) opt_delay = (unsigned)atoi(argv[++i]);
    else if (strcmp(argv[i], "-plain") == 0) opt_plain = true;
    else if (strcmp(argv[i], "-bench") == 0) opt_bench = true;
    else usage();
  }
  if (opt_readers < 1 || opt_readers > THREADS_MOST || opt_writers > THREADS_MOST)
    usage();
  if (opt_bench) {
    opt_writers = 0;
    opt_delay = 0;
  }
  bchost_quiet = 1;

  shared_first = (uint64_t)opt_readers * READER_SECT;
  writer_first = shared_first + SHARED_SECT;
  tail_first = writer_first + (uint64_t)opt_writers * WRITER_SECT;
  dev_sectors = tail_first + 8u + TAIL_SECT;
  dev.sectors = dev_sectors;
  dev.data = malloc(dev_sectors * SECTOR);
  for (unsigned k = 0; k < 1024u; k++)
    pthread_rwlock_init(&dev.stripe[k], NULL);
  for (uint64_t s = 0; s < dev_sectors; s++)
    fill_sector(dev.data + s * SECTOR, s, 0);
  committed = calloc(SHARED_SECT, sizeof *committed);
  started = calloc(SHARED_SECT, sizeof *started);
  for (unsigned w = 0; w < opt_writers; w++)
    writer_model[w] = calloc(WRITER_SECT, sizeof(uint64_t));

  driver.version = opt_plain ? 1u : 4u;
  driver.name = opt_plain ? "plain" : "vec";
  driver.sectors = dev_sectors;
  driver.sector_size = SECTOR;
  driver.read = dev_read;
  driver.write = dev_write;
  if (!opt_plain) {
    driver.queue_depth = 4;
    driver.max_sectors = 2048;           /* 1 MB */
    driver.readv = dev_readv;
    driver.writev = dev_writev;
  }
  blockcache_init(&cache, &driver, true);
  if (!cache.cached) {
    printf("FAIL: the cache did not take the device\n");
    return 1;
  }
  printf("bctest: %s driver, %u readers, %u writers, %u s, device %llu sectors%s\n",
         opt_plain ? "a plain" : "a version 4", opt_readers, opt_writers, opt_seconds,
         (unsigned long long)dev_sectors, opt_bench ? ", bench" : "");
  fflush(stdout);

  if (opt_bench) {
    /* Warm: every reader's megabyte in the cache. */
    uint8_t *buf = malloc(REQ * SECTOR);
    for (unsigned r = 0; r < opt_readers; r++)
      for (uint64_t p = 0; p < MB_SECTORS; p += REQ)
        read_checked((uint64_t)r * READER_SECT + p, REQ, buf, false, "warm");
    free(buf);
    __atomic_store_n(&reads_done, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&bytes_read, 0, __ATOMIC_RELAXED);
  }

  t0 = now_ns();
  for (unsigned r = 0; r < opt_readers; r++) {
    rd[r].id = r;
    snprintf(rd[r].name, sizeof rd[r].name, "reader %u", r);
    pthread_create(&rd[r].pt, NULL, reader, &rd[r]);
  }
  if (!opt_bench) {
    for (unsigned w = 0; w < opt_writers; w++) {
      wr[w].id = w;
      snprintf(wr[w].name, sizeof wr[w].name, "writer %u", w);
      pthread_create(&wr[w].pt, NULL, writer, &wr[w]);
    }
    pthread_create(&sw, NULL, shared_writer, NULL);
    pthread_create(&sy, NULL, syncer, NULL);
    pthread_create(&pr, NULL, pressure, NULL);
  }

  for (unsigned s = 1; s <= opt_seconds; s++) {
    uint64_t p;
    sleep(1);
    p = __atomic_load_n(&progress, __ATOMIC_RELAXED);
    still = p == last ? still + 1u : 0u;
    last = p;
    if (still >= 20u) {
      printf("FAIL: no progress for 20 s; the threads' waits:\n");
      bchost_report_threads(stdout);
      fflush(stdout);
      _exit(1);
    }
    if (s % 10u == 0 && !opt_bench) {
      printf("  %3u s: %llu reads, %llu writes, %llu device reads, %llu writes, %llu failures\n",
             s, (unsigned long long)__atomic_load_n(&reads_done, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&writes_done, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&dev.reads, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&dev.writes, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&failures, __ATOMIC_RELAXED));
      fflush(stdout);
    }
  }
  __atomic_store_n(&stop, 1, __ATOMIC_RELAXED);
  t1 = now_ns();
  for (unsigned r = 0; r < opt_readers; r++)
    pthread_join(rd[r].pt, NULL);
  {
    double secs = (double)(t1 - t0) / 1e9;
    printf("bctest: %u readers: %.0f reads/s, %.1f MB/s\n", opt_readers,
           (double)reads_done / secs, (double)bytes_read / secs / 1048576.0);
  }
  if (!opt_bench) {
    for (unsigned w = 0; w < opt_writers; w++)
      pthread_join(wr[w].pt, NULL);
    pthread_join(sw, NULL);
    pthread_join(sy, NULL);
    pthread_join(pr, NULL);
  }

  /* Everything on the device: as the model says. */
  {
    const os_error_t *e = blockcache_sync(&cache);
    uint64_t          wrong = 0;
    if (e != NULL)
      fail("final sync: %s", e->errmess);
    for (uint64_t s = 0; s < dev_sectors; s++) {
      uint64_t want = 0, got = sector_version(dev.data + s * SECTOR, s, false);
      if (s >= shared_first && s < shared_first + SHARED_SECT)
        want = committed[s - shared_first];
      else if (s >= writer_first && s < tail_first)
        want = writer_model[(s - writer_first) / WRITER_SECT][(s - writer_first) % WRITER_SECT];
      if (got != want && wrong++ < 10)
        fail("device after sync: sector %llu holds version %llx, wanted %llx",
             (unsigned long long)s, (unsigned long long)got, (unsigned long long)want);
    }
    printf("bctest: device checked after sync, %llu sectors wrong\n", (unsigned long long)wrong);
  }
  blockcache_describe();
  blockcache_forget(&cache);
  printf("bctest: %llu device reads, %llu device writes, at most %llu commands at once, "
         "%llu pages shrunk, %llu log lines\n",
         (unsigned long long)dev.reads, (unsigned long long)dev.writes,
         (unsigned long long)dev.most_in, (unsigned long long)shrunk,
         (unsigned long long)bchost_klogs);
  printf("bctest: %llu failures\n", (unsigned long long)failures);
  return failures != 0;
}
