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

/* host.c: ArchiveFS's entries driven on the host, as FileSwitch drives
 * them, on a host file in place of FileSwitch's handle (the SWIs they call
 * done here).
 *
 *   t_archive list <archive>                 every object: name, type, size, CRC
 *   t_archive extract <archive> <dir>        every file written out under dir
 *   t_archive put <archive> <name> <file>    a file saved in (RISC OS name)
 *   t_archive type <archive> <name> <type>   a file's type set (hex)
 *   t_archive mkdir <archive> <name>
 *   t_archive delete <archive> <name>
 *   t_archive rename <archive> <from> <to>
 *
 * Each opens the image (NewImage), does its one thing, and closes it
 * (ImageClosing), which writes a changed archive back. */

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "archivefs.h"
#include "entries.h"
#include "kernel.h"
#include "swis.h"

#include "zlib.h"

static char archive_name[1024];

static _kernel_oserror host_error = { 1, "host I/O" };

/* A small MimeMap, as InetRes's: enough for the tests. */
static const struct { const char *ext; int type; } mime[] = {
  { "txt", 0xFFF }, { "c", 0xFFF }, { "h", 0xFFF }, { "html", 0xFAF }, { "htm", 0xFAF },
  { "jpg", 0xC85 }, { "png", 0xB60 }, { "zip", 0xA91 }, { "tar", 0xC46 }, { "gz", 0xF89 },
  { "pdf", 0xADF }, { "iso", 0xDF6 }, { "bz2", 0x16E }, { "7z", 0xF72 }, { "rar", 0xF73 },
};

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  long    r[10] = { 0 };
  va_list ap;
  _kernel_oserror *e = NULL;

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      r[i] = va_arg(ap, long);
  switch (swi & ~0x20000) {
  case OS_GBPB:
    if (r[0] == 3) {
      ssize_t got = pread((int)r[1], (void *)r[2], (size_t)r[3], r[4]);
      if (got < 0)
        e = &host_error;
      else
        r[3] -= got;
    } else if (r[0] == 1) {
      if (pwrite((int)r[1], (void *)r[2], (size_t)r[3], r[4]) != r[3])
        e = &host_error;
    }
    break;
  case OS_Args:
    if (r[0] == 2) {
      struct stat st;
      fstat((int)r[1], &st);
      r[2] = st.st_size;
    } else if (r[0] == 3) {
      if (ftruncate((int)r[1], r[2]) != 0)
        e = &host_error;
    } else if (r[0] == 7) {
      /* The canonical name, in RISC OS's form. */
      char *to = (char *)r[2], *p;
      snprintf(to, (size_t)r[5], "Host::%s", archive_name);
      for (p = to + 6; *p != 0; p++)
        *p = *p == '/' ? '.' : *p == '.' ? '/' : *p;
    }
    break;
  case 0x50B00: {                                           /* MimeMap_Translate */
    const char *ext = (const char *)r[1];
    r[3] = 0xFFD;
    if (*ext == '.')
      ext++;
    for (size_t i = 0; i < sizeof mime / sizeof mime[0]; i++)
      if (strcasecmp(ext, mime[i].ext) == 0)
        r[3] = mime[i].type;
    break;
  }
  case OS_ReadMonotonicTime: {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    r[0] = t.tv_sec * 100 + t.tv_nsec / 10000000;
    break;
  }
  default:
    break;
  }
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i))) {
      long *out = va_arg(ap, long *);
      *out = r[i];
    }
  va_end(ap);
  return e;
}

static uint64_t image;

static void fail(const char *what, _kernel_oserror *e)
{
  fprintf(stderr, "t_archive: %s: %s (&%X)\n", what, e->errmess, e->errnum);
  exit(1);
}

static void call(unsigned kind, afs_regs_t *r, const char *what)
{
  _kernel_oserror *e = afs_entry(kind, r);
  if (e != NULL)
    fail(what, e);
}

static void open_image(const char *name, int handle)
{
  afs_regs_t r;

  snprintf(archive_name, sizeof archive_name, "%s", name);
  memset(&r, 0, sizeof r);
  r.r[0] = 21;
  r.r[1] = (uint64_t)handle;
  r.r[2] = 4096;
  call(AFS_E_FUNC, &r, "NewImage");
  image = r.r[1];
}

static void close_image(void)
{
  afs_regs_t r;

  memset(&r, 0, sizeof r);
  r.r[0] = 22;
  r.r[1] = image;
  call(AFS_E_FUNC, &r, "ImageClosing");
}

/* name's data, whole, through open, getbytes and close. */
static uint8_t *read_file(const char *name, uint64_t *len)
{
  afs_regs_t r;
  uint64_t   handle, size, done;
  uint8_t   *data;

  memset(&r, 0, sizeof r);
  r.r[0] = 0;
  r.r[1] = (uint64_t)name;
  r.r[3] = 1;
  r.r[6] = image;
  call(AFS_E_OPEN, &r, name);
  if (r.r[1] == 0) {
    fprintf(stderr, "t_archive: %s not found\n", name);
    exit(1);
  }
  handle = r.r[1];
  size = r.r[3];
  data = malloc(size + 4096);
  for (done = 0; done < size; done += 4096) {
    memset(&r, 0, sizeof r);
    r.r[1] = handle;
    r.r[2] = (uint64_t)(data + done);
    r.r[3] = 4096;
    r.r[4] = done;
    call(AFS_E_GET, &r, "getbytes");
  }
  memset(&r, 0, sizeof r);
  r.r[1] = handle;
  call(AFS_E_CLOSE, &r, "close");
  *len = size;
  return data;
}

static void walk(const char *dir, const char *outdir)
{
  uint8_t    buffer[8192];
  afs_regs_t r;
  uint64_t   start = 0;

  do {
    uint8_t *p = buffer;
    memset(&r, 0, sizeof r);
    r.r[0] = 15;
    r.r[1] = (uint64_t)dir;
    r.r[2] = (uint64_t)buffer;
    r.r[3] = 100;
    r.r[4] = start;
    r.r[5] = sizeof buffer;
    r.r[6] = image;
    call(AFS_E_FUNC, &r, "ReadDirEntriesInfo");
    for (uint64_t i = 0; i < r.r[3]; i++) {
      uint32_t w[5];
      char     whole[1024];
      memcpy(w, p, 20);
      const char *leaf = (const char *)p + 20;
      snprintf(whole, sizeof whole, "%s%s%s", dir, dir[0] != 0 ? "." : "", leaf);
      if (w[4] == 2) {
        if (outdir == NULL)
          printf("%-50s dir\n", whole);
        else {
          char path[2048], *q;
          snprintf(path, sizeof path, "%s/%s", outdir, whole);
          for (q = path + strlen(outdir) + 1; *q != 0; q++)
            *q = *q == '.' ? '/' : *q == '/' ? '.' : *q;
          mkdir(path, 0755);
        }
        walk(whole, outdir);
      } else {
        uint64_t len;
        uint8_t *data = read_file(whole, &len);
        if (outdir == NULL)
          printf("%-50s %03X %10lu %08lX attr %02X\n", whole,
                 (w[0] & 0xFFF00000u) == 0xFFF00000u ? (w[0] >> 8) & 0xFFFu : 0xFFFFu,
                 (unsigned long)len, (unsigned long)crc32(0, data, (uInt)len), w[3]);
        else {
          char  path[2048], *q;
          FILE *f;
          snprintf(path, sizeof path, "%s/%s", outdir, whole);
          for (q = path + strlen(outdir) + 1; *q != 0; q++)
            *q = *q == '.' ? '/' : *q == '/' ? '.' : *q;
          if ((f = fopen(path, "wb")) == NULL || fwrite(data, 1, len, f) != len) {
            perror(path);
            exit(1);
          }
          fclose(f);
        }
        free(data);
      }
      p += 20 + ((strlen(leaf) + 4) & ~3u);
    }
    start = r.r[4];
  } while (start != 0xFFFFFFFFu);
}

static void put(const char *name, const char *from)
{
  FILE      *f = fopen(from, "rb");
  uint8_t   *data;
  long       len;
  afs_regs_t r;
  uint64_t   handle;

  if (f == NULL) {
    perror(from);
    exit(1);
  }
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  rewind(f);
  data = calloc(1, (size_t)len + 4096);
  if (fread(data, 1, (size_t)len, f) != (size_t)len)
    exit(1);
  fclose(f);
  /* As FileSwitch saves: open for output, whole buffers, the extent, close. */
  memset(&r, 0, sizeof r);
  r.r[0] = 1;
  r.r[1] = (uint64_t)name;
  r.r[3] = 1;
  r.r[6] = image;
  call(AFS_E_OPEN, &r, name);
  if ((handle = r.r[1]) == 0) {
    fprintf(stderr, "t_archive: cannot make %s\n", name);
    exit(1);
  }
  for (long done = 0; done < len; done += 4096) {
    memset(&r, 0, sizeof r);
    r.r[1] = handle;
    r.r[2] = (uint64_t)(data + done);
    r.r[3] = 4096;
    r.r[4] = (uint64_t)done;
    call(AFS_E_PUT, &r, "putbytes");
  }
  memset(&r, 0, sizeof r);
  r.r[0] = 3;
  r.r[1] = handle;
  r.r[2] = (uint64_t)len;
  call(AFS_E_ARGS, &r, "SetEXT");
  memset(&r, 0, sizeof r);
  r.r[1] = handle;
  r.r[2] = 0xFFFFFF00u | 0;               /* typed &FFF, as FileSwitch stamps a save */
  r.r[2] = 0xFFFFFF00u;
  r.r[3] = 0x12345678u;
  call(AFS_E_CLOSE, &r, "close");
  free(data);
}

int main(int argc, char **argv)
{
  int        fd;
  afs_regs_t r;

  if (argc < 3) {
    fprintf(stderr, "usage: t_archive list|extract|put|type|mkdir|delete|rename <archive> ...\n");
    return 2;
  }
  afs_entries_init();
  if ((fd = open(argv[2], O_RDWR)) < 0) {
    perror(argv[2]);
    return 1;
  }
  open_image(argv[2], fd);
  memset(&r, 0, sizeof r);
  r.r[6] = image;
  if (strcmp(argv[1], "list") == 0)
    walk("", NULL);
  else if (strcmp(argv[1], "extract") == 0 && argc == 4) {
    mkdir(argv[3], 0755);
    walk("", argv[3]);
  } else if (strcmp(argv[1], "put") == 0 && argc == 5)
    put(argv[3], argv[4]);
  else if (strcmp(argv[1], "type") == 0 && argc == 5) {
    r.r[0] = 5;
    r.r[1] = (uint64_t)argv[3];
    call(AFS_E_FILE, &r, "ReadInfo");
    uint32_t load = (uint32_t)r.r[2];
    memset(&r, 0, sizeof r);
    r.r[0] = 2;
    r.r[1] = (uint64_t)argv[3];
    r.r[2] = (load & 0xFFF000FFu) | (uint32_t)(strtoul(argv[4], NULL, 16) << 8);
    r.r[6] = image;
    call(AFS_E_FILE, &r, "WriteInfo");
  } else if (strcmp(argv[1], "mkdir") == 0 && argc == 4) {
    r.r[0] = 8;
    r.r[1] = (uint64_t)argv[3];
    r.r[2] = 0xFFFFFD00u;
    call(AFS_E_FILE, &r, "CreateDir");
  } else if (strcmp(argv[1], "delete") == 0 && argc == 4) {
    r.r[0] = 6;
    r.r[1] = (uint64_t)argv[3];
    call(AFS_E_FILE, &r, "Delete");
    if (r.r[0] == 0)
      fprintf(stderr, "t_archive: %s not found\n", argv[3]);
  } else if (strcmp(argv[1], "rename") == 0 && argc == 5) {
    r.r[0] = 8;
    r.r[1] = (uint64_t)argv[3];
    r.r[2] = (uint64_t)argv[4];
    call(AFS_E_FUNC, &r, "Rename");
    if (r.r[1] != 0)
      fprintf(stderr, "t_archive: not renamed\n");
  } else {
    fprintf(stderr, "t_archive: bad command\n");
    return 2;
  }
  close_image();
  close(fd);
  return 0;
}
