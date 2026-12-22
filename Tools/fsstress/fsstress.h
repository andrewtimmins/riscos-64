/* fsstress.h: many threads at once on one disc, through a format driver's
 * operations as the kernel calls them (KernelLib h.vfs, vfs_driver_t), on
 * the host (17/12/2026, tfslocks).
 *
 * A harness for one filing system includes its module's C (so that its
 * static driver table can be reached), answers its SWIs from an image
 * file with pread and pwrite (which threads may make at once), mounts the
 * image and calls fsstress_main.  Tools.adfs teststress, ExtFS's and
 * UFS's test/stress are the three; each checks the image afterwards with
 * a checker that is not the module (checkg, e2fsck -fn, fsck_ffs or the
 * tree's own).
 *
 *   stress SECONDS THREADS   each thread makes, writes, grows, cuts,
 *                            renames (within its directory and to and
 *                            from one all the threads share), removes,
 *                            lists and reads back files of its own, and
 *                            checks every byte and every length against
 *                            what it wrote; every so often it syncs or
 *                            closes one.  At the end every file is read
 *                            back once more.  Exit status 0 if all agreed.
 *   bench SECONDS THREADS MB [WRITERS]
 *                            THREADS files of MB each, then one reader a
 *                            file, each looking its file up, asking its
 *                            length and reading it 64 KB at a time,
 *                            round and round; WRITERS more threads
 *                            writing files of their own meanwhile.
 *                            Prints MB/s in all and each read's latency.
 *
 * The host's page cache makes the image fast, so what the bench measures
 * is mostly the driver's own locking and CPU, which is the point. */

#ifndef fsstress_h
#define fsstress_h

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
  const vfs_driver_t *drv;
  void               *disc;
  uint64_t            root;
  void              (*settle)(void);   /* lengths written, caches let go: before the final check */
  uint64_t            max_file;        /* the longest a file is made */
} fsstress_fs_t;

static fsstress_fs_t fss;

#define FSS_FILES     12
#define FSS_NAME      40

typedef struct {
  char     name[FSS_NAME];
  int      where;                       /* 0: own directory, 1: the shared one */
  bool     exists;
  uint8_t *data;
  uint64_t length;
} fss_file_t;

typedef struct {
  int        id;
  uint64_t   rng;
  uint64_t   own_dir;
  fss_file_t f[FSS_FILES];
  unsigned   renames;
  unsigned long ops, failures;
} fss_thread_t;

static uint64_t         fss_shared_dir;
static atomic_bool      fss_stop;
static atomic_ulong     fss_failures;
static pthread_mutex_t  fss_say = PTHREAD_MUTEX_INITIALIZER;

static uint64_t fss_rand(uint64_t *s)
{
  *s ^= *s << 13;
  *s ^= *s >> 7;
  *s ^= *s << 17;
  return *s;
}

static double fss_now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void fss_fail(fss_thread_t *t, const char *what, const char *name, _kernel_oserror *e)
{
  pthread_mutex_lock(&fss_say);
  printf("fsstress: FAILED: thread %d: %s %s%s%s\n", t != NULL ? t->id : -1, what,
         name != NULL ? name : "", e != NULL ? ": " : "", e != NULL ? e->errmess : "");
  pthread_mutex_unlock(&fss_say);
  if (t != NULL)
    t->failures++;
  atomic_fetch_add(&fss_failures, 1);
}

static uint64_t fss_dir_of(const fss_thread_t *t, const fss_file_t *f)
{
  return f->where == 0 ? t->own_dir : fss_shared_dir;
}

static uint64_t fss_lookup(uint64_t dir, const char *name, _kernel_oserror **e)
{
  uint64_t ino = 0;

  *e = fss.drv->lookup(fss.disc, dir, name, &ino);
  return ino;
}

static _kernel_oserror *fss_write(uint64_t ino, uint64_t at, const uint8_t *p, uint64_t n)
{
  /* in pieces, as FileSwitch and POSIX writes come, so that files grow
   * many times */
  while (n != 0) {
    uint64_t piece = n > 16384 ? 16384 : n;
    _kernel_oserror *e = fss.drv->write(fss.disc, ino, NULL, at, p, piece);

    if (e != NULL)
      return e;
    at += piece;
    p += piece;
    n -= piece;
  }
  return NULL;
}

static void fss_close(uint64_t ino)
{
  if ((fss.drv->flags & VFS_DRIVER_FLUSH) != 0 && fss.drv->flush != NULL)
    (void)fss.drv->flush(fss.disc, ino, VFS_FLUSH_CLOSE);
}

/* One file read back whole, and its length, against what was written. */
static void fss_check(fss_thread_t *t, fss_file_t *f)
{
  _kernel_oserror *e;
  uint64_t         ino = fss_lookup(fss_dir_of(t, f), f->name, &e), done = 0;
  vfs_attr_t       attr;
  uint8_t         *got;

  if (e != NULL || ino == 0) {
    fss_fail(t, "lookup of", f->name, e);
    return;
  }
  if ((e = fss.drv->get_attr(fss.disc, ino, &attr)) != NULL || attr.size != f->length) {
    char what[120];

    snprintf(what, sizeof what, "length (%llu, wanted %llu) of",
             (unsigned long long)attr.size, (unsigned long long)f->length);
    fss_fail(t, what, f->name, e);
    return;
  }
  got = malloc(f->length + 1);
  if ((e = fss.drv->read(fss.disc, ino, NULL, 0, got, f->length + 1, &done)) != NULL ||
      done != f->length || memcmp(got, f->data, f->length) != 0) {
    uint64_t k = 0;

    while (k < done && k < f->length && got[k] == f->data[k])
      k++;
    char what[160];
    snprintf(what, sizeof what, "read back (%llu of %llu bytes, first difference at %llu) of",
             (unsigned long long)done, (unsigned long long)f->length, (unsigned long long)k);
    fss_fail(t, what, f->name, e);
  }
  free(got);
}

static void fss_fill(fss_thread_t *t, uint8_t *p, uint64_t n)
{
  uint64_t v = fss_rand(&t->rng);

  for (uint64_t i = 0; i < n; i++) {
    if ((i & 7) == 0)
      v = fss_rand(&t->rng);
    p[i] = (uint8_t)(v >> ((i & 7) * 8));
  }
}

static void fss_grow(fss_file_t *f, uint64_t to)
{
  if (to > f->length) {
    f->data = realloc(f->data, to);
    memset(f->data + f->length, 0, to - f->length);
  }
  f->length = to;
}

static void fss_op(fss_thread_t *t)
{
  fss_file_t      *f = &t->f[fss_rand(&t->rng) % FSS_FILES];
  uint64_t         dir = fss_dir_of(t, f), ino;
  unsigned         op = (unsigned)(fss_rand(&t->rng) % 100);
  _kernel_oserror *e;

  t->ops++;
  if (!f->exists) {
    vfs_attr_t attr;
    uint64_t   n = fss_rand(&t->rng) % (fss.max_file / 2);

    memset(&attr, 0, sizeof attr);
    attr.kind = VFS_FILE;
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE | VFS_ACCESS_PUBLIC_READ;
    attr.load = 0xFFFFFD00u;
    attr.mode = 0644;
    attr.have = 0;
    ino = 0;
    if ((e = fss.drv->create(fss.disc, dir, f->name, &attr, &ino)) != NULL || ino == 0) {
      fss_fail(t, "create", f->name, e);
      return;
    }
    f->exists = true;
    f->length = 0;
    fss_grow(f, n);
    fss_fill(t, f->data, n);
    if ((e = fss_write(ino, 0, f->data, n)) != NULL)
      fss_fail(t, "first write of", f->name, e);
    fss_close(ino);
    return;
  }
  ino = fss_lookup(dir, f->name, &e);
  if (e != NULL || ino == 0) {
    fss_fail(t, "lookup of", f->name, e);
    f->exists = false;
    return;
  }
  if (op < 30) {                         /* write: over, past the end, or after a gap */
    uint64_t at = f->length == 0 ? 0 : fss_rand(&t->rng) % (f->length + 8192);
    uint64_t n = 1 + fss_rand(&t->rng) % 65536;
    uint8_t *p;

    if (at + n > fss.max_file)
      return;
    p = malloc(n);
    fss_fill(t, p, n);
    if ((e = fss_write(ino, at, p, n)) != NULL)
      fss_fail(t, "write to", f->name, e);
    else {
      fss_grow(f, at + n > f->length ? at + n : f->length);
      memcpy(f->data + at, p, n);
    }
    free(p);
    if (fss_rand(&t->rng) % 4 == 0)
      fss_close(ino);
  } else if (op < 55) {                  /* read back */
    fss_check(t, f);
  } else if (op < 62) {                  /* cut short or made longer */
    uint64_t to = fss_rand(&t->rng) % (f->length + 20000);

    if (to > fss.max_file)
      return;
    if ((e = fss.drv->truncate(fss.disc, ino, to)) != NULL)
      fss_fail(t, "truncate of", f->name, e);
    else
      fss_grow(f, to);
  } else if (op < 72) {                  /* renamed, sometimes to the other directory */
    char     to[FSS_NAME];
    int      where = fss_rand(&t->rng) % 2 ? 1 - f->where : f->where;
    uint64_t to_dir = where == 0 ? t->own_dir : fss_shared_dir;

    snprintf(to, sizeof to, "t%d_%u_r%u", t->id, (unsigned)(f - t->f), ++t->renames);
    if ((e = fss.drv->rename(fss.disc, ino, dir, f->name, to_dir, to)) != NULL)
      fss_fail(t, "rename of", f->name, e);
    else {
      strcpy(f->name, to);
      f->where = where;
    }
  } else if (op < 78) {                  /* removed */
    if ((e = fss.drv->remove(fss.disc, dir, f->name, ino)) != NULL)
      fss_fail(t, "remove of", f->name, e);
    else {
      fss.drv->forget(fss.disc, ino);   /* nothing has it open */
      f->exists = false;
      free(f->data);
      f->data = NULL;
      f->length = 0;
    }
  } else if (op < 90) {                  /* listed: own names as they should be */
    uint64_t    index = 0;
    bool        end = false;
    vfs_entry_t entry;
    unsigned    mine = 0, want = 0;
    char        prefix[16];
    uint64_t    list = fss_rand(&t->rng) % 2 ? t->own_dir : fss_shared_dir;

    snprintf(prefix, sizeof prefix, "t%d_", t->id);
    for (int i = 0; i < FSS_FILES; i++)
      if (t->f[i].exists && fss_dir_of(t, &t->f[i]) == list)
        want++;
    for (;;) {
      if ((e = fss.drv->read_dir(fss.disc, list, &index, &entry, &end)) != NULL) {
        fss_fail(t, "listing", NULL, e);
        return;
      }
      if (end)
        break;
      if (strncmp(entry.name, prefix, strlen(prefix)) == 0) {
        bool known = false;

        mine++;
        for (int i = 0; i < FSS_FILES; i++)
          if (t->f[i].exists && fss_dir_of(t, &t->f[i]) == list &&
              strcmp(t->f[i].name, entry.name) == 0) {
            known = true;
            if (entry.attr.size != t->f[i].length)
              fss_fail(t, "listed length of", entry.name, NULL);
          }
        if (!known)
          fss_fail(t, "listed but not made:", entry.name, NULL);
      }
    }
    /* Only its own directory's count: in the shared one other threads'
     * names come and go meanwhile, which moves the entries along under a
     * listing by index (as it would under readdir). */
    if (list == t->own_dir && mine != want)
      fss_fail(t, "listing count", NULL, NULL);
  } else if (op < 95) {                  /* synced */
    if ((fss.drv->flags & VFS_DRIVER_FLUSH) != 0 &&
        (e = fss.drv->flush(fss.disc, ino, VFS_FLUSH_SYNC)) != NULL)
      fss_fail(t, "sync of", f->name, e);
  } else {                               /* a name that is not there */
    uint64_t none = fss_lookup(dir, "nothing_here", &e);

    if (e != NULL || none != 0)
      fss_fail(t, "lookup of a missing name", NULL, e);
  }
}

static void *fss_stress_thread(void *arg)
{
  fss_thread_t *t = arg;

  while (!atomic_load(&fss_stop) && t->failures < 20)
    fss_op(t);
  return NULL;
}

static uint64_t fss_mkdir(uint64_t parent, const char *name)
{
  vfs_attr_t       attr;
  uint64_t         ino = 0;
  _kernel_oserror *e;

  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_DIRECTORY;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE | VFS_ACCESS_PUBLIC_READ;
  attr.mode = 0755;
  if ((e = fss.drv->create(fss.disc, parent, name, &attr, &ino)) != NULL || ino == 0) {
    fss_fail(NULL, "mkdir", name, e);
    exit(1);
  }
  return ino;
}

static int fss_stress(double seconds, int threads)
{
  fss_thread_t *t = calloc((size_t)threads, sizeof *t);
  pthread_t    *id = calloc((size_t)threads, sizeof *id);
  unsigned long ops = 0;

  fss_shared_dir = fss_mkdir(fss.root, "Shared");
  for (int i = 0; i < threads; i++) {
    char name[16];

    snprintf(name, sizeof name, "T%d", i);
    t[i].id = i;
    t[i].rng = 0x9E3779B97F4A7C15ull * (uint64_t)(i + 1) ^ (uint64_t)time(NULL);
    t[i].own_dir = fss_mkdir(fss.root, name);
    for (int k = 0; k < FSS_FILES; k++) {
      snprintf(t[i].f[k].name, FSS_NAME, "t%d_%d", i, k);
      t[i].f[k].where = k % 3 == 0;
    }
  }
  for (int i = 0; i < threads; i++)
    pthread_create(&id[i], NULL, fss_stress_thread, &t[i]);
  {
    double end = fss_now() + seconds;

    while (fss_now() < end && atomic_load(&fss_failures) == 0) {
      struct timespec ts = { 0, 100000000 };
      nanosleep(&ts, NULL);
    }
  }
  atomic_store(&fss_stop, true);
  for (int i = 0; i < threads; i++) {
    pthread_join(id[i], NULL);
    ops += t[i].ops;
  }
  if (fss.settle != NULL)
    fss.settle();
  for (int i = 0; i < threads; i++)
    for (int k = 0; k < FSS_FILES; k++)
      if (t[i].f[k].exists)
        fss_check(&t[i], &t[i].f[k]);
  printf("fsstress: %d threads, %.0f s, %lu operations, %lu failed\n", threads, seconds, ops,
         atomic_load(&fss_failures));
  return atomic_load(&fss_failures) == 0 ? 0 : 1;
}

/* --- the bench ---------------------------------------------------------------- */

typedef struct {
  int           id;
  bool          writer;
  uint64_t      bytes;
  unsigned long reads;
  double        *lat;                    /* each read's seconds, up to cap */
  unsigned long cap;
  uint64_t      size;
} fss_bench_t;

static void *fss_bench_thread(void *arg)
{
  fss_bench_t     *b = arg;
  uint8_t         *buf = malloc(65536);
  char             name[24];
  _kernel_oserror *e;

  snprintf(name, sizeof name, b->writer ? "W%d" : "R%d", b->id);
  memset(buf, b->id, 65536);
  while (!atomic_load(&fss_stop)) {
    uint64_t   ino = fss_lookup(fss.root, name, &e);
    vfs_attr_t attr;

    if (e != NULL || ino == 0) {
      fss_fail(NULL, "bench lookup", name, e);
      break;
    }
    if (b->writer) {
      /* a file written 64 KB at a time, then cut back and written again */
      for (uint64_t at = 0; at < b->size && !atomic_load(&fss_stop); at += 65536)
        if ((e = fss.drv->write(fss.disc, ino, NULL, at, buf, 65536)) != NULL) {
          fss_fail(NULL, "bench write", name, e);
          break;
        } else
          b->bytes += 65536;
      (void)fss.drv->truncate(fss.disc, ino, 0);
      continue;
    }
    if ((e = fss.drv->get_attr(fss.disc, ino, &attr)) != NULL) {
      fss_fail(NULL, "bench get_attr", name, e);
      break;
    }
    for (uint64_t at = 0; at < attr.size && !atomic_load(&fss_stop); at += 65536) {
      uint64_t done = 0;
      double   t0 = fss_now();

      if ((e = fss.drv->read(fss.disc, ino, NULL, at, buf, 65536, &done)) != NULL || done == 0) {
        fss_fail(NULL, "bench read", name, e);
        break;
      }
      if (b->reads < b->cap)
        b->lat[b->reads] = fss_now() - t0;
      b->reads++;
      b->bytes += done;
    }
  }
  free(buf);
  return NULL;
}

static int fss_cmp(const void *a, const void *b)
{
  double x = *(const double *)a, y = *(const double *)b;

  return x < y ? -1 : x > y;
}

static int fss_bench(double seconds, int threads, uint64_t mb, int writers)
{
  int          all = threads + writers;
  fss_bench_t *b = calloc((size_t)all, sizeof *b);
  pthread_t   *id = calloc((size_t)all, sizeof *id);
  uint8_t     *buf = malloc(65536);
  double       t0, t1, *lat;
  uint64_t     bytes = 0, wbytes = 0;
  unsigned long n = 0;

  for (int i = 0; i < all; i++) {
    vfs_attr_t       attr;
    uint64_t         ino = 0;
    char             name[24];
    _kernel_oserror *e;

    b[i].id = i;
    b[i].writer = i >= threads;
    b[i].size = mb << 20;
    b[i].cap = 1u << 20;
    b[i].lat = malloc(b[i].cap * sizeof(double));
    snprintf(name, sizeof name, b[i].writer ? "W%d" : "R%d", i);
    memset(&attr, 0, sizeof attr);
    attr.kind = VFS_FILE;
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
    attr.load = 0xFFFFFD00u;
    attr.mode = 0644;
    if ((e = fss.drv->create(fss.disc, fss.root, name, &attr, &ino)) != NULL) {
      fss_fail(NULL, "bench create", name, e);
      return 1;
    }
    if (!b[i].writer) {
      memset(buf, i, 65536);
      for (uint64_t at = 0; at < b[i].size; at += 65536)
        if ((e = fss.drv->write(fss.disc, ino, NULL, at, buf, 65536)) != NULL) {
          fss_fail(NULL, "bench fill", name, e);
          return 1;
        }
      fss_close(ino);
    }
  }
  if (fss.settle != NULL)
    fss.settle();
  t0 = fss_now();
  for (int i = 0; i < all; i++)
    pthread_create(&id[i], NULL, fss_bench_thread, &b[i]);
  {
    struct timespec ts = { (time_t)seconds, (long)((seconds - (time_t)seconds) * 1e9) };
    nanosleep(&ts, NULL);
  }
  atomic_store(&fss_stop, true);
  for (int i = 0; i < all; i++)
    pthread_join(id[i], NULL);
  t1 = fss_now();
  for (int i = 0; i < all; i++) {
    if (b[i].writer)
      wbytes += b[i].bytes;
    else {
      bytes += b[i].bytes;
      n += b[i].reads < b[i].cap ? b[i].reads : b[i].cap;
    }
  }
  lat = malloc((n + 1) * sizeof(double));
  n = 0;
  for (int i = 0; i < threads; i++)
    for (unsigned long k = 0; k < b[i].reads && k < b[i].cap; k++)
      lat[n++] = b[i].lat[k];
  qsort(lat, n, sizeof(double), fss_cmp);
  printf("fsstress: bench: %d readers, %d writers, %.1f s: reads %.1f MB/s, writes %.1f MB/s; "
         "64 KB read latency p50 %.1f us, p99 %.1f us, max %.1f us\n",
         threads, writers, t1 - t0, (double)bytes / (t1 - t0) / 1048576.0,
         (double)wbytes / (t1 - t0) / 1048576.0, n ? lat[n / 2] * 1e6 : 0.0,
         n ? lat[n * 99 / 100] * 1e6 : 0.0, n ? lat[n - 1] * 1e6 : 0.0);
  return atomic_load(&fss_failures) == 0 ? 0 : 1;
}

static int fsstress_main(int argc, char **argv, int first)
{
  if (argc > first + 2 && strcmp(argv[first], "stress") == 0)
    return fss_stress(atof(argv[first + 1]), atoi(argv[first + 2]));
  if (argc > first + 3 && strcmp(argv[first], "bench") == 0)
    return fss_bench(atof(argv[first + 1]), atoi(argv[first + 2]),
                     (uint64_t)atoll(argv[first + 3]),
                     argc > first + 4 ? atoi(argv[first + 4]) : 0);
  fprintf(stderr, "stress SECONDS THREADS | bench SECONDS READERS MB [WRITERS]\n");
  return 2;
}

#endif
