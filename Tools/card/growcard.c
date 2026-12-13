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
/* growcard: the first start's "fill the card" (Kernel h.growdisc), on the
 * host, on an image file, with the very code the kernel and the FatFS and
 * ADFS modules run:
 *
 *   growcard IMAGE [--force] [--keep-mark]
 *
 * The image's size is the card's: make the file bigger first (truncate -s
 * 16G IMAGE; it stays sparse).  Without --force nothing is done unless the
 * marker is in sector 0, as on the machine.  The last partition is grown
 * to the end of the device (MBR, or GPT with its backup moved), then the
 * filing system in it (FAT32: FatFS c.fatgrow; F+ and G: ADFS c.gcheck
 * ggrow_run), and the marker taken out unless --keep-mark.
 *
 * Built by Tools.card testgrow:
 *   cc -O2 -Wall -o growcard growcard.c <Kernel c.growdisc c.parttable> <FatFS c.fatgrow> <ADFS c.gcheck> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "fatgrow.h"
#include "gcheck.h"
#include "growdisc.h"

typedef struct {
  FILE    *f;
  uint64_t base;            /* the partition's byte offset */
  uint64_t sectors;
} img_t;

static int rd(void *a, uint64_t sector, uint32_t count, void *to)
{
  img_t *i = a;
  size_t n;

  if (fseeko(i->f, (off_t)(i->base + sector * 512u), SEEK_SET) != 0)
    return 1;
  n = fread(to, 512, count, i->f);
  if (n < count)
    memset((char *)to + n * 512u, 0, (count - n) * 512u);   /* a sparse tail */
  return 0;
}

static int wr(void *a, uint64_t sector, uint32_t count, const void *from)
{
  img_t *i = a;

  if (fseeko(i->f, (off_t)(i->base + sector * 512u), SEEK_SET) != 0)
    return 1;
  return fwrite(from, 512, count, i->f) != count;
}

static int fl(void *a)
{
  return fflush(((img_t *)a)->f) != 0;
}

/* parttable's, on the whole image. */
static bool pt_rd(void *a, uint64_t s, uint32_t c, void *to) { return rd(a, s, c, to) == 0; }
static bool pt_wr(void *a, uint64_t s, uint32_t c, const void *from) { return wr(a, s, c, from) == 0; }
static bool pt_rand(void *a, void *to, size_t n)
{
  (void)a;
  for (size_t i = 0; i < n; i++)
    ((unsigned char *)to)[i] = (unsigned char)rand();
  return true;
}

/* gcheck's, in bytes of the partition. */
static int g_rd(void *h, uint64_t at, void *b, size_t n)
{
  img_t *i = h;
  size_t got;

  if (fseeko(i->f, (off_t)(i->base + at), SEEK_SET) != 0)
    return 1;
  got = fread(b, 1, n, i->f);
  if (got < n)
    memset((char *)b + got, 0, n - got);
  return 0;
}
static int g_wr(void *h, uint64_t at, const void *b, size_t n)
{
  img_t *i = h;

  return fseeko(i->f, (off_t)(i->base + at), SEEK_SET) != 0 || fwrite(b, 1, n, i->f) != n;
}
static void *g_alloc(void *h, size_t n) { (void)h; return malloc(n); }
static void g_rel(void *h, void *p) { (void)h; free(p); }
static void g_say(void *h, const char *l) { (void)h; printf("growcard: ADFS: %s\n", l); }
static int g_fl(void *h) { return fl(h); }

int main(int argc, char **argv)
{
  img_t       whole, part;
  pt_io_t     io;
  growdisc_t  r;
  uint8_t    *scratch;
  struct stat st;
  const char *why;
  bool        force = false, keep = false;
  FILE       *f;

  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--force") == 0)
      force = true;
    else if (strcmp(argv[i], "--keep-mark") == 0)
      keep = true;
    else {
      fprintf(stderr, "growcard IMAGE [--force] [--keep-mark]\n");
      return 2;
    }
  }
  if (argc < 2 || (f = fopen(argv[1], "r+b")) == NULL || fstat(fileno(f), &st) != 0) {
    fprintf(stderr, "growcard IMAGE [--force] [--keep-mark]\n");
    return 2;
  }
  whole.f = part.f = f;
  whole.base = 0;
  whole.sectors = (uint64_t)st.st_size / 512u;
  io.arg = &whole;
  io.sectors = whole.sectors;
  io.sector_size = 512;
  io.read = pt_rd;
  io.write = pt_wr;
  io.random = pt_rand;
  io.sync = NULL;                         /* an image file: fclose writes it */
  scratch = malloc(PARTTABLE_SCRATCH);

  why = growdisc_table(&io, !force, scratch, &r);
  if (why != NULL) {
    printf("growcard: the table: %s\n", why);
    return 1;
  }
  if (!r.marked && !force) {
    printf("growcard: no marker: nothing to do\n");
    return 0;
  }
  if (r.changed) {
    printf("growcard: partition %u grown from %llu to %llu sectors (%llu MiB)\n", (unsigned)r.partition,
           (unsigned long long)r.old_sectors, (unsigned long long)r.new_sectors,
           (unsigned long long)(r.new_sectors / 2048u));
  } else {
    vfs_partition_table_t t;
    int                   last;

    printf("growcard: the table needs no change\n");
    if (!parttable_read(&io, &t, scratch) || (last = growdisc_last(&t)) < 0)
      return 0;
    r.partition = (uint32_t)last + 1u;
    r.start = t.part[last].start;
    r.new_sectors = t.part[last].sectors;
  }
  fflush(f);

  part.base = r.start * 512u;
  part.sectors = r.new_sectors;
  {
    fatgrow_io_t fio = { &part, part.sectors, 512, rd, wr, fl };
    fatgrow_t    g;
    int          res = fatgrow_run(&fio, &g);

    if (res == FATGROW_GROWN) {
      printf("growcard: FAT32 grown from %llu to %llu sectors (%u to %u clusters)%s\n",
             (unsigned long long)g.old_sectors, (unsigned long long)g.new_sectors,
             (unsigned)g.old_clusters, (unsigned)g.new_clusters,
             g.fat_limited ? ", the table's room is full" : "");
    } else if (res == FATGROW_NOTHING) {
      printf("growcard: FAT32 not grown: %s\n", g.why[0] ? g.why : "it fills its partition");
    } else if (res == FATGROW_ERROR) {
      printf("growcard: FAT32: I/O error\n");
      return 1;
    }
    if (res == FATGROW_UNSUPPORTED) {
      gcheck_io_t    gio = { &part, g_rd, g_wr, g_alloc, g_rel, g_say, NULL, g_fl };
      ggrow_result_t gr;
      int            gres = ggrow_run(&gio, part.sectors, &gr);

      if (gres == GGROW_UNSUPPORTED && gr.old_zones == 0) {
        printf("growcard: the last partition is neither FAT32 nor ADFS F+/G (%s; %s): the filing "
               "system is left as it is\n", g.why, gr.why);
        return 0;
      }
      if (gres == GGROW_GROWN)
        printf("growcard: ADFS grown from %llu to %llu sectors, zones %u to %u%s\n",
               (unsigned long long)gr.old_sectors, (unsigned long long)gr.new_sectors,
               (unsigned)gr.old_zones, (unsigned)gr.new_zones,
               gr.limited ? ", the format's limits stop it filling the partition" : "");
      else
        printf("growcard: ADFS not grown: %s\n", gr.why);
      if (gres == GGROW_ERROR)
        return 1;
    }
  }
  if (!keep && (why = growdisc_mark(&io, false)) != NULL) {
    printf("growcard: the marker could not be taken out: %s\n", why);
    return 1;
  }
  fflush(f);
  fclose(f);
  return 0;
}
