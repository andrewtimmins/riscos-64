/* FatFS host test: a directory filled with n long-named files through
 * c.dir's fat_dir_add, on a FAT32 image made by mkfs.vfat, counting the
 * block reads each create costs as the directory grows; GNUmakefile then
 * checks the image with fsck.fat and the listing with mtools.
 *
 *   dirscale <image> <n>      prints "files reads-per-create ms-per-create"
 *                             every 500 files, then the totals
 *
 * The scaling fault it was written for (12/12/2026): a create in a
 * directory of 7,671 entries took 20 s on the Pi 5, every slot of every
 * scan walking the cluster chain from the directory's start, and the
 * n-th file of a family (SOAKFI~n) costing n scans. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include "fat.h"
#include "swis.h"

static int           fd;
static unsigned long reads, writes, ino_reads;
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
  if (swi == OS_Clock) {                  /* _OUT(0): no clock here */
    long *out = va_arg(ap, long *);
    *out = 0;
    va_end(ap);
    return NULL;
  }
  va_end(ap);
  fprintf(stderr, "dirscale: unexpected SWI &%X\n", swi);
  exit(2);
}

static double now_ms(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
  static fat_volume_t v;
  _kernel_oserror    *e;
  int                 n;

  if (argc != 3 || (fd = open(argv[1], O_RDWR)) < 0)
    return 2;
  n = atoi(argv[2]);
  if ((e = fat_mount((void *)1, &v)) != NULL) {
    fprintf(stderr, "mount: %s\n", e->errmess);
    return 1;
  }
  unsigned long r0 = reads;
  double        t0 = now_ms(), tall = t0;
  for (int i = 0; i < n; i++) {
    char     name[32];
    uint64_t ino;
    snprintf(name, sizeof name, "soakfile_%05d", i);
    if ((e = fat_dir_add(&v, v.root_cluster, true, name, 0x20, 0, 0, 0x5A8C, 0, &ino)) != NULL) {
      fprintf(stderr, "add %d: %s\n", i, e->errmess);
      return 1;
    }
    if ((i + 1) % 500 == 0) {
      double t = now_ms();
      printf("%d %.0f %.3f\n", i + 1, (double)(reads - r0) / 500, (t - t0) / 500);
      fflush(stdout);
      r0 = reads;
      t0 = t;
    }
  }
  printf("total %d files: %lu reads, %lu writes, %.0f ms\n", n, reads, writes, now_ms() - tall);
  /* What a listing costs (fat_dir_next to the end, as FileSwitch reads a
   * directory for *Count, OS_GBPB 10 and a wildcard), and then a look-up
   * of every name in it (fat_dir_find, which each object's path costs as
   * *Count and *Copy look at what they listed). */
  {
    uint64_t    index = 0;
    bool        end = false, found = false;
    fat_entry_t entry;
    int         listed = 0;

    r0 = reads;
    t0 = now_ms();
    while ((e = fat_dir_next(&v, v.root_cluster, true, &index, &entry, &end)) == NULL && !end)
      listed++;
    printf("listing: %d entries, %lu reads, %.1f ms\n", listed, reads - r0, now_ms() - t0);
    /* Twice: the first finds each name by walking the directory, the
     * second by the hint the first left (c.dir, hints). */
    for (int pass = 0; pass < 2; pass++) {
      r0 = reads;
      t0 = now_ms();
      for (int i = 0; i < n; i++) {
        char name[32];

        snprintf(name, sizeof name, "soakfile_%05d", i);
        if ((e = fat_dir_find(&v, v.root_cluster, true, name, &entry, &found)) != NULL || !found) {
          fprintf(stderr, "find %d: %s\n", i, e != NULL ? e->errmess : "not found");
          return 1;
        }
      }
      printf("finds%s: %d, %lu reads (%.1f each), %.1f ms\n", pass ? " again" : "", n, reads - r0,
             (double)(reads - r0) / n, now_ms() - t0);
    }
    /* Names that are not there: what a create asks first, and what a
     * program's loader, Run$Path and fontconfig mostly ask. */
    r0 = reads;
    t0 = now_ms();
    for (int i = 0; i < n; i++) {
      char name[32];
      bool there = true;

      snprintf(name, sizeof name, "missing_%05d", i);
      if ((e = fat_dir_find(&v, v.root_cluster, true, name, &entry, &there)) != NULL || there) {
        fprintf(stderr, "a name not there was found\n");
        return 1;
      }
    }
    printf("misses: %d, %lu reads (%.1f each), %.1f ms\n", n, reads - r0,
           (double)(reads - r0) / n, now_ms() - t0);
    /* And each entry read again by its ino (fat_entry_at, a get_attr),
     * which must give the same name. */
    for (int i = 0; i < n; i++) {
      char        name[32];
      fat_entry_t again;

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if (fat_dir_find(&v, v.root_cluster, true, name, &entry, &found) != NULL || !found)
        return 1;
      r0 = reads;                         /* the find's reads not counted */
      if ((e = fat_entry_at(&v, entry.ino, &again)) != NULL || strcmp(again.name, entry.name) != 0) {
        fprintf(stderr, "entry_at %d: %s\n", i, e != NULL ? e->errmess : again.name);
        return 1;
      }
      ino_reads += reads - r0;
    }
    printf("entries by ino: %d, %lu reads (%.1f each), names the same\n", n, ino_reads,
           (double)ino_reads / n);
    /* Two names of the most slots a name has (255 units: twenty pieces),
     * one after the other, each read back by its ino. */
    for (int k = 0; k < 2; k++) {
      char        name[256];
      uint64_t    ino;
      fat_entry_t again;

      memset(name, 'a' + k, 255);
      name[255] = 0;
      if ((e = fat_dir_add(&v, v.root_cluster, true, name, 0x20, 0, 0, 0x5A8C, 0, &ino)) != NULL ||
          (e = fat_entry_at(&v, ino, &again)) != NULL || strcmp(again.name, name) != 0) {
        fprintf(stderr, "long name %d by ino: %s\n", k, e != NULL ? e->errmess : again.name);
        return 1;
      }
    }
    printf("two 255-character names read back by ino\n");
  }
  /* The index kept right through removes, renames and creates into the
   * holes (h.dindex): a third removed, a third renamed where they are,
   * as many made again; then every name the directory lists is found at
   * its own slot, every name removed or renamed away is not there, and
   * the directory has not grown. */
  {
    int         gone = 0, made = 0, listed = 0, wrong = 0;
    uint64_t    index = 0, end_before = 0, end_after = 0;
    bool        end = false, found = false;
    fat_entry_t entry;

    while (fat_dir_next(&v, v.root_cluster, true, &index, &entry, &end) == NULL && !end)
      ;
    end_before = index;
    r0 = reads;
    t0 = now_ms();
    for (int i = 0; i < n; i++) {
      char name[32];

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if ((e = fat_dir_find(&v, v.root_cluster, true, name, &entry, &found)) != NULL || !found)
        return 1;
      if (i % 3 == 0) {
        if ((e = fat_dir_delete(&v, entry.ino)) != NULL) {
          fprintf(stderr, "delete %d: %s\n", i, e->errmess);
          return 1;
        }
        gone++;
      } else if (i % 3 == 1) {
        snprintf(name, sizeof name, "renamed_%05d", i);
        if ((e = fat_dir_rename_at(&v, entry.ino, name)) != NULL) {
          fprintf(stderr, "rename %d: %s\n", i, e->errmess);
          return 1;
        }
      }
    }
    for (int i = 0; i < gone; i++) {
      char     name[32];
      uint64_t ino;

      snprintf(name, sizeof name, "fresh_%05d", i);
      if ((e = fat_dir_add(&v, v.root_cluster, true, name, 0x20, 0, 0, 0x5A8C, 0, &ino)) != NULL) {
        fprintf(stderr, "add again %d: %s\n", i, e->errmess);
        return 1;
      }
      made++;
    }
    printf("removed %d, renamed %d, made %d again: %lu reads (%.1f each), %.1f ms\n", gone,
           n - gone - n / 3, made, reads - r0, (double)(reads - r0) / (n + made),
           now_ms() - t0);
    index = 0;
    end = false;
    while (fat_dir_next(&v, v.root_cluster, true, &index, &entry, &end) == NULL && !end) {
      fat_entry_t again;

      listed++;
      if (fat_dir_find(&v, v.root_cluster, true, entry.name, &again, &found) != NULL || !found ||
          again.ino != entry.ino)
        wrong++;
    }
    end_after = index;
    for (int i = 0; i < n; i++) {
      char name[32];

      snprintf(name, sizeof name, "soakfile_%05d", i);
      if (i % 3 != 2 && (fat_dir_find(&v, v.root_cluster, true, name, &entry, &found) != NULL ||
                         found))
        wrong++;
    }
    if (wrong != 0 || listed != n + 2 || end_after > end_before) {
      fprintf(stderr, "after the changes: %d wrong, %d listed, end %llu was %llu\n", wrong,
              listed, (unsigned long long)end_after, (unsigned long long)end_before);
      return 1;
    }
    printf("after them: %d listed, each found at its slot, the old names not there, "
           "no growth\n", listed);
  }
  return 0;
}
