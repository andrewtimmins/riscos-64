/* ADFS's own C (Sources.FileSys.ADFS) on the host with real threads, many
 * at once on one G disc image (Tools.adfs teststress, Tools.fsstress):
 * the SWIs are answered as host.c answers them, but with pread and pwrite
 * so that threads may make them at once, and futexes are Linux's
 * (hostadfs/mt).  checkg reads the image afterwards.
 *
 *   stress <image> stress SECONDS THREADS
 *   stress <image> bench SECONDS READERS MB [WRITERS]
 */

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../../../Sources/FileSys/ADFS/c/module"

static int image;

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror failed = { 1, "host: the image could not be read or written" };
  long    r[10] = { 0 };
  long   *out[10] = { 0 };
  va_list args;

  va_start(args, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      r[i] = va_arg(args, long);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i)))
      out[i] = va_arg(args, long *);
  va_end(args);

  switch (swi) {
  case OS_VFS:
    if (r[0] == VFS_BlockInfo) {
      block_info_t *info = (block_info_t *)r[2];

      memset(info, 0, sizeof *info);
      snprintf(info->name, sizeof info->name, "Image");
      snprintf(info->kind, sizeof info->kind, "image");
    }
    if (r[0] == VFS_BlockRead) {
      size_t  want = (size_t)r[3] * 512u;
      ssize_t got = pread(image, (void *)r[4], want, (off_t)r[2] * 512);

      if (got < 0)
        return &failed;
      memset((char *)r[4] + got, 0, want - (size_t)got);   /* sparse end */
    } else if (r[0] == VFS_BlockWrite) {
      size_t want = (size_t)r[3] * 512u;

      if (pwrite(image, (const void *)r[4], want, (off_t)r[2] * 512) != (ssize_t)want)
        return &failed;
    }
    break;
  case OS_Module:
    if (r[0] == 6)
      r[2] = (long)calloc(1, (size_t)r[3]);
    else if (r[0] == 7)
      free((void *)r[2]);
    break;
  case OS_Clock:
    if (r[0] == 0)
      r[0] = 1700000000L * 1000000000L;
    break;
  case OS_ReadMonotonicTime:
    {
      struct timespec t;

      clock_gettime(CLOCK_MONOTONIC, &t);
      r[0] = (long)(t.tv_sec * 100 + t.tv_nsec / 10000000);
    }
    break;
  case OS_Write0:
    fputs((const char *)r[0], stdout);
    break;
  case OS_NewLine:
    putchar('\n');
    break;
  default:
    break;
  }
  for (int i = 0; i < 10; i++)
    if (out[i] != NULL)
      *out[i] = r[i];
  return NULL;
}

#include "../../fsstress/fsstress.h"

static adfs_disc_t disc;

static void settle(void)
{
  lengths_written(&disc);
}

int main(int argc, char *argv[])
{
  _kernel_oserror *e;
  int              rc;

  if (argc < 3 || (image = open(argv[1], O_RDWR)) < 0) {
    fprintf(stderr, "stress <image> stress SECONDS THREADS | bench SECONDS READERS MB [WRITERS]\n");
    return 2;
  }
  if ((e = adfs_mount((void *)(intptr_t)image, &disc)) != NULL || disc.dir_format != ADFS_G_DIR) {
    printf("stress: FAILED: not a G disc%s%s\n", e ? ": " : "", e ? e->errmess : "");
    return 1;
  }
  fss.drv = &adfs_g_driver;
  fss.disc = &disc;
  fss.root = ROOT_INO;
  fss.settle = settle;
  fss.max_file = 1u << 20;
  rc = fsstress_main(argc, argv, 2);
  lengths_written(&disc);
  close(image);
  return rc;
}
