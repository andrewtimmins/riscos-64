/* FatFS host test: names in UTF-8 (tutf8fs, 18/12/2026).  c.dir, c.exdir
 * and c.name, on a FAT or exFAT image made by mkfs, with the image read
 * and written as the module does; GNUmakefile's names-check compares
 * what this lists with what mtools and Linux's exFAT put there, and what
 * this writes with what they read back, then runs fsck on the image.
 *
 *   names <image> list             each root entry's VFS name, one a line
 *   names <image> add <name>       a file of that (host, UTF-8) name
 *   names <image> rename <a> <b>   rename root entry a to b
 *   names <image> delete <name>    delete root entry
 *
 * Names are the host's ("a.txt"); RISC OS's "/" is turned into "." for
 * the listing, so that it compares with the host's. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "fat.h"
#include "exfat.h"
#include "swis.h"

static int             fd;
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
    return done == (ssize_t)n ? NULL : &io;
  }
  if (swi == OS_Clock) {
    long *out = va_arg(ap, long *);
    *out = 0;
    va_end(ap);
    return NULL;
  }
  va_end(ap);
  fprintf(stderr, "names: unexpected SWI &%X\n", swi);
  exit(2);
}

static fat_volume_t v;
#define ROOT (v.exfat || v.type == FAT32 ? v.root_cluster : 0u)

static void fail(const char *what, _kernel_oserror *e)
{
  fprintf(stderr, "names: %s: %s\n", what, e->errmess);
  exit(1);
}

static void riscos(const char *host, char *out)
{
  strcpy(out, host);
  for (char *p = out; *p != 0; p++)
    if (*p == '.')
      *p = '/';
}

static bool find(const char *host, fat_entry_t *entry)
{
  char             name[VFS_NAME_MAX + 1];
  bool             found = false, straight = false;
  _kernel_oserror *e;

  riscos(host, name);
  e = v.exfat ? exfat_dir_find(&v, ROOT, name, entry, &straight, &found)
              : fat_dir_find(&v, ROOT, true, name, entry, &found);
  if (e != NULL)
    fail("find", e);
  return found;
}

int main(int argc, char **argv)
{
  _kernel_oserror *e;
  fat_entry_t      entry;

  if (argc < 3 || (fd = open(argv[1], O_RDWR)) < 0)
    return 2;
  if (fat_mount((void *)1, &v) != NULL && (e = exfat_mount((void *)1, &v)) != NULL)
    fail("mount", e);

  if (strcmp(argv[2], "list") == 0) {
    uint64_t index = 0;
    bool     end = false, straight = false;

    for (;;) {
      e = v.exfat ? exfat_dir_next(&v, ROOT, &index, &entry, &straight, &end)
                  : fat_dir_next(&v, ROOT, true, &index, &entry, &end);
      if (e != NULL)
        fail("list", e);
      if (end)
        break;
      if (entry.attributes & FAT_ATTR_LABEL)
        continue;
      for (char *p = entry.name; *p != 0; p++)
        if (*p == '/')
          *p = '.';
      printf("%s\n", entry.name);
    }
    return 0;
  }
  if (strcmp(argv[2], "add") == 0 && argc == 4) {
    uint64_t ino;

    if (find(argv[3], &entry)) {
      fprintf(stderr, "names: %s is there already\n", argv[3]);
      return 1;
    }
    e = v.exfat ? exfat_dir_add(&v, ROOT, 0, argv[3], 0x20, 0, 0, false, 0, 0, &ino)
                : fat_dir_add(&v, ROOT, true, argv[3], 0x20, 0, 0, 0x5A8C, 0, &ino);
    if (e != NULL)
      fail("add", e);
    return 0;
  }
  if (strcmp(argv[2], "rename") == 0 && argc == 5) {
    if (!find(argv[3], &entry)) {
      fprintf(stderr, "names: %s not found\n", argv[3]);
      return 1;
    }
    e = v.exfat ? exfat_dir_rename_at(&v, entry.ino, argv[4])
                : fat_dir_rename_at(&v, entry.ino, argv[4]);
    if (e != NULL)
      fail("rename", e);
    return 0;
  }
  if (strcmp(argv[2], "delete") == 0 && argc == 4) {
    if (!find(argv[3], &entry)) {
      fprintf(stderr, "names: %s not found\n", argv[3]);
      return 1;
    }
    e = v.exfat ? exfat_dir_delete(&v, entry.ino) : fat_dir_delete(&v, entry.ino);
    if (e != NULL)
      fail("delete", e);
    return 0;
  }
  return 2;
}
