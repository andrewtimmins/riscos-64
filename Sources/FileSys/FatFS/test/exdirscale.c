/* FatFS host test: an exFAT directory filled with n files through
 * c.exdir, on an image made by mkfs.exfat, counting the block reads a
 * create, a look-up, a look-up of a name not there and a read by ino
 * cost; then a third removed, a third renamed where they are and as many
 * made again, after which every listed name must be found at its own
 * slot and none of the old ones; GNUmakefile then runs fsck.exfat.
 *
 *   exdirscale <image> <n> [made|make]   made: the n files are already
 *                                        there; make: only make them
 *
 * The exFAT side of test.dirscale (22/12/2026, twimplock4). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include "fat.h"
#include "exfat.h"
#include "swis.h"

static int           fd;
static unsigned long reads, writes;
static _kernel_oserror io = { 1, "image I/O failed" };

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  va_list ap;
  long    r[10] = { 0 };

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      r[i] = va_arg(ap, long);
  if (swi == OS_VFS && (r[0] == 37 || r[0] == 38)) {
    off_t   at = (off_t)r[2] * 512;
    size_t  n = (size_t)r[3] * 512;
    void   *buf = (void *)r[4];
    ssize_t done = r[0] == 37 ? pread(fd, buf, n, at) : pwrite(fd, buf, n, at);

    va_end(ap);
    if (r[0] == 37)
      reads++;
    else
      writes++;
    return done == (ssize_t)n ? NULL : &io;
  }
  if (swi == OS_Clock) {
    long *out = va_arg(ap, long *);
    *out = 0;
    va_end(ap);
    return NULL;
  }
  va_end(ap);
  fprintf(stderr, "exdirscale: unexpected SWI &%X\n", swi);
  exit(2);
}

static double now_ms(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static fat_volume_t v;

static bool find(const char *name, fat_entry_t *entry)
{
  bool found = false, straight = false;

  if (exfat_dir_find(&v, v.root_cluster, name, entry, &straight, &found) != NULL)
    exit(1);
  return found;
}

int main(int argc, char **argv)
{
  _kernel_oserror *e;
  int              n;
  unsigned long    r0;
  double           t0;
  fat_entry_t      entry;

  if ((argc != 3 && argc != 4) || (fd = open(argv[1], O_RDWR)) < 0)
    return 2;
  n = atoi(argv[2]);
  if ((e = exfat_mount((void *)1, &v)) != NULL) {
    fprintf(stderr, "mount: %s\n", e->errmess);
    return 1;
  }
  r0 = reads;
  t0 = now_ms();
  for (int i = 0; i < n && (argc == 3 || strcmp(argv[3], "make") == 0); i++) {
    char     name[32];
    uint64_t ino;

    snprintf(name, sizeof name, "soakfile_%05d", i);
    if ((e = exfat_dir_add(&v, v.root_cluster, 0, name, 0x20, 0, 0, false, 0, 0, &ino)) != NULL) {
      fprintf(stderr, "add %d: %s\n", i, e->errmess);
      return 1;
    }
  }
  printf("creates: %d, %lu reads (%.1f each), %.1f ms\n", n, reads - r0,
         (double)(reads - r0) / n, now_ms() - t0);
  if (argc == 4 && strcmp(argv[3], "make") == 0)
    return 0;
  {
    uint64_t index = 0;
    bool     end = false, straight = false;
    int      listed = 0;

    r0 = reads;
    t0 = now_ms();
    while ((e = exfat_dir_next(&v, v.root_cluster, &index, &entry, &straight, &end)) == NULL &&
           !end)
      listed++;
    printf("listing: %d entries, %lu reads, %.1f ms\n", listed, reads - r0, now_ms() - t0);
  }
  r0 = reads;
  t0 = now_ms();
  for (int i = 0; i < n; i++) {
    char name[32];

    snprintf(name, sizeof name, "soakfile_%05d", i);
    if (!find(name, &entry)) {
      fprintf(stderr, "find %d: not found\n", i);
      return 1;
    }
  }
  printf("finds: %d, %lu reads (%.1f each), %.1f ms\n", n, reads - r0,
         (double)(reads - r0) / n, now_ms() - t0);
  r0 = reads;
  t0 = now_ms();
  for (int i = 0; i < n; i++) {
    char name[32];

    snprintf(name, sizeof name, "missing_%05d", i);
    if (find(name, &entry)) {
      fprintf(stderr, "a name not there was found\n");
      return 1;
    }
  }
  printf("misses: %d, %lu reads (%.1f each), %.1f ms\n", n, reads - r0,
         (double)(reads - r0) / n, now_ms() - t0);
  {
    unsigned long ino_reads = 0;

    for (int i = 0; i < n; i++) {
      char        name[32];
      fat_entry_t again;
      bool        straight = false;

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if (!find(name, &entry))
        return 1;
      r0 = reads;
      if ((e = exfat_entry_at(&v, entry.ino, &again, &straight)) != NULL ||
          strcmp(again.name, entry.name) != 0) {
        fprintf(stderr, "entry_at %d: %s\n", i, e != NULL ? e->errmess : again.name);
        return 1;
      }
      ino_reads += reads - r0;
    }
    printf("entries by ino: %d, %lu reads (%.1f each), names the same\n", n, ino_reads,
           (double)ino_reads / n);
  }
  {
    int      gone = 0, listed = 0, wrong = 0;
    uint64_t index = 0, end_before, end_after;
    bool     end = false, straight = false;

    while (exfat_dir_next(&v, v.root_cluster, &index, &entry, &straight, &end) == NULL && !end)
      ;
    end_before = index;
    r0 = reads;
    t0 = now_ms();
    for (int i = 0; i < n; i++) {
      char name[32];

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if (!find(name, &entry))
        return 1;
      if (i % 3 == 0) {
        if ((e = exfat_dir_delete(&v, entry.ino)) != NULL) {
          fprintf(stderr, "delete %d: %s\n", i, e->errmess);
          return 1;
        }
        gone++;
      } else if (i % 3 == 1) {
        snprintf(name, sizeof name, "renamed_%05d", i);
        if ((e = exfat_dir_rename_at(&v, entry.ino, name)) != NULL) {
          fprintf(stderr, "rename %d: %s\n", i, e->errmess);
          return 1;
        }
      }
    }
    for (int i = 0; i < gone; i++) {
      char     name[32];
      uint64_t ino;

      snprintf(name, sizeof name, "fresh_%05d", i);
      if ((e = exfat_dir_add(&v, v.root_cluster, 0, name, 0x20, 0, 0, false, 0, 0, &ino)) != NULL) {
        fprintf(stderr, "add again %d: %s\n", i, e->errmess);
        return 1;
      }
    }
    printf("removed %d, renamed %d, made %d again: %lu reads (%.1f each), %.1f ms\n", gone,
           n - gone - n / 3, gone, reads - r0, (double)(reads - r0) / (n + gone),
           now_ms() - t0);
    index = 0;
    end = false;
    while (exfat_dir_next(&v, v.root_cluster, &index, &entry, &straight, &end) == NULL && !end) {
      fat_entry_t again;

      listed++;
      if (!find(entry.name, &again) || again.ino != entry.ino)
        wrong++;
    }
    end_after = index;
    for (int i = 0; i < n; i++) {
      char name[32];

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if (i % 3 != 2 && find(name, &entry))
        wrong++;
    }
    if (wrong != 0 || listed != n || end_after > end_before) {
      fprintf(stderr, "after the changes: %d wrong, %d listed, end %llu was %llu\n", wrong,
              listed, (unsigned long long)end_after, (unsigned long long)end_before);
      return 1;
    }
    printf("after them: %d listed, each found at its slot, the old names not there, "
           "no growth\n", listed);
  }
  /* A directory that grows: its entry's length must grow with it, or
   * fsck.exfat (and every other system) sees only its first cluster. */
  {
    uint32_t cluster;
    uint64_t sub, ino;
    int      count = n < 500 ? n : 500;

    if ((e = exfat_alloc(&v, 0, &cluster)) != NULL || (e = fat_zero_cluster(&v, cluster)) != NULL ||
        (e = exfat_dir_add(&v, v.root_cluster, 0, "sub", 0x10, cluster, v.bytes_per_cluster, false,
                           0, 0, &sub)) != NULL) {
      fprintf(stderr, "a directory: %s\n", e->errmess);
      return 1;
    }
    for (int i = 0; i < count; i++) {
      char name[32];
      bool found = false, straight = false;

      snprintf(name, sizeof name, "subfile_%05d", i);
      if ((e = exfat_dir_add(&v, cluster, sub, name, 0x20, 0, 0, false, 0, 0, &ino)) != NULL ||
          (e = exfat_dir_find(&v, cluster, name, &entry, &straight, &found)) != NULL || !found) {
        fprintf(stderr, "in the directory, %d: %s\n", i, e != NULL ? e->errmess : "not found");
        return 1;
      }
    }
    printf("a directory of %d made\n", count);
  }
  return 0;
}
