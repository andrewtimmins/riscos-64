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
  return 0;
}
