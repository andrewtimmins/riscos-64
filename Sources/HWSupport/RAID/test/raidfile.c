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

/* raidfile: the RAID engine on disc image files, for the interchange with
 * Linux's md (test.interop script; Doc.Plans.RAID 3):
 *
 *   raidfile create <level> <chunk KB> <bitmap 0|1> <name> <datafile> <image>...
 *       makes an array of the images (the last COUNT images are spares if
 *       given as spare=<image>), writes the data file into it from sector 0
 *       (the rest zero), lets the first resync finish, stops it clean
 *   raidfile read [-skip N] <image>... > data
 *       assembles whatever the images' superblocks say, with image N (0
 *       first) left out if asked, and writes the whole array to stdout
 *   raidfile examine <image>
 *       the superblock, as mdadm --examine's main lines
 *
 * Members are the image files, 512-byte sectors. */

#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "md.h"

typedef struct {
  FILE *f[MD_MAX_MEMBERS];
  uint64_t sectors[MD_MAX_MEMBERS];
  int   n;
} files_t;

static files_t fs;

static int f_read(md_array_t *a, int m, uint64_t s, uint32_t n, void *buf)
{
  FILE *f = fs.f[(int)(intptr_t)a->m[m].dev];

  if (fseeko(f, (off_t)(s * 512), SEEK_SET) != 0)
    return -1;
  return fread(buf, 512, n, f) == n ? 0 : -1;
}

static int f_write(md_array_t *a, int m, uint64_t s, uint32_t n, const void *buf)
{
  FILE *f = fs.f[(int)(intptr_t)a->m[m].dev];

  if (fseeko(f, (off_t)(s * 512), SEEK_SET) != 0)
    return -1;
  return fwrite(buf, 512, n, f) == n ? 0 : -1;
}

static void f_barrier(md_array_t *a, int m)
{
  fflush(fs.f[(int)(intptr_t)a->m[m].dev]);
}

static void f_event(md_array_t *a, int level, const char *text)
{
  (void)a;
  fprintf(stderr, "[%d] %s\n", level, text);
}

static uint64_t f_now(md_array_t *a)
{
  (void)a;
  static uint64_t t;
  return t += 1;
}

static void f_random(md_array_t *a, uint8_t *out, size_t n)
{
  static unsigned seed;

  (void)a;
  if (seed == 0)
    seed = (unsigned)time(NULL) ^ 0x5bd1e995u;
  for (size_t i = 0; i < n; i++) {
    seed = seed * 1103515245u + 12345u;
    out[i] = (uint8_t)(seed >> 16);
  }
}

static uint64_t f_time(md_array_t *a)
{
  (void)a;
  return (uint64_t)time(NULL);
}

static const md_io_t io = { f_read, f_write, f_barrier, f_event, f_now, f_random, f_time };

static int open_images(int count, char **names, const char *mode)
{
  for (int i = 0; i < count; i++) {
    FILE *f = fopen(names[i], mode);

    if (f == NULL) {
      perror(names[i]);
      return -1;
    }
    fseeko(f, 0, SEEK_END);
    fs.sectors[i] = (uint64_t)ftello(f) / 512;
    fs.f[i] = f;
    fs.n++;
  }
  return 0;
}

int main(int argc, char **argv)
{
  md_array_t a;

  if (argc >= 8 && strcmp(argv[1], "create") == 0) {
    md_create_t *c = calloc(1, sizeof *c);
    int          first = 7, n = argc - 7;
    FILE        *data = fopen(argv[6], "rb");
    const char  *why;
    uint8_t     *buf;
    int          spares = 0;

    if (data == NULL || c == NULL) {
      perror(argv[6]);
      return 1;
    }
    c->level = atoi(argv[2]);
    c->chunk_sectors = (uint32_t)atoi(argv[3]) * 2u;
    c->bitmap = atoi(argv[4]) != 0;
    snprintf(c->name, sizeof c->name, "%s", argv[5]);
    {
      char **imgs = calloc((size_t)n, sizeof *imgs);

      for (int i = 0; i < n; i++) {
        imgs[i] = argv[first + i];
        if (strncmp(imgs[i], "spare=", 6) == 0) {
          imgs[i] += 6;
          spares++;
        }
      }
      if (open_images(n, imgs, "r+b") != 0)
        return 1;
      c->ndisks = n - spares;
      c->nspares = spares;
      for (int i = 0; i < n; i++) {
        snprintf(c->dev[i].name, sizeof c->dev[i].name, "img%d", i);
        c->dev[i].sectors = fs.sectors[i];
        c->dev[i].dev = (void *)(intptr_t)i;
      }
    }
    md_init(&a, &io, NULL);
    if ((why = md_create(&a, c)) != NULL) {
      fprintf(stderr, "create: %s\n", why);
      return 1;
    }
    buf = malloc(256 * 512);
    for (uint64_t s = 0; s < a.array_sectors; s += 256) {
      uint32_t k = a.array_sectors - s < 256 ? (uint32_t)(a.array_sectors - s) : 256;
      size_t   got;

      memset(buf, 0, 256 * 512);
      got = fread(buf, 1, (size_t)k * 512, data);
      (void)got;
      if (md_write(&a, s, k, buf) != 0) {
        fprintf(stderr, "write failed at %llu\n", (unsigned long long)s);
        return 1;
      }
    }
    while (md_busy(&a))
      (void)md_step(&a);
    md_stop(&a);
    fprintf(stderr, "created: %llu sectors\n", (unsigned long long)a.array_sectors);
    for (int i = 0; i < fs.n; i++)
      fclose(fs.f[i]);
    return 0;
  }
  if (argc >= 3 && strcmp(argv[1], "read") == 0) {
    int          i0 = 2, skip = -1, n;
    md_found_t  *f = calloc(MD_MAX_MEMBERS, sizeof *f);
    int          nf = 0;
    const char  *why;
    uint8_t     *buf;

    if (strcmp(argv[2], "-skip") == 0) {
      skip = atoi(argv[3]);
      i0 = 4;
    }
    n = argc - i0;
    if (open_images(n, argv + i0, "rb") != 0)
      return 1;
    for (int i = 0; i < n; i++) {
      uint8_t sb[4096];

      if (i == skip)
        continue;
      fseeko(fs.f[i], 8 * 512, SEEK_SET);
      if (fread(sb, 1, sizeof sb, fs.f[i]) != sizeof sb) {
        continue;
      }
      if (md_sb_decode(sb, sizeof sb, &f[nf].sb) != MDS_OK) {
        fprintf(stderr, "%s: no usable superblock\n", argv[i0 + i]);
        continue;
      }
      snprintf(f[nf].name, sizeof f[nf].name, "img%d", i);
      f[nf].dev = (void *)(intptr_t)i;
      f[nf].dev_sectors = fs.sectors[i];
      nf++;
    }
    md_init(&a, &io, NULL);
    if ((why = md_assemble(&a, f, nf)) != NULL) {
      fprintf(stderr, "assemble: %s\n", why);
      return 1;
    }
    fprintf(stderr, "assembled: level %d, %u discs, chunk %u KB, %llu sectors, %s%s\n", a.level, (unsigned)a.raid_disks,
            (unsigned)a.chunk / 2u, (unsigned long long)a.array_sectors, md_state_text(&a),
            md_degraded(&a) ? " (degraded)" : "");
    buf = malloc(256 * 512);
    for (uint64_t s = 0; s < a.array_sectors; s += 256) {
      uint32_t k = a.array_sectors - s < 256 ? (uint32_t)(a.array_sectors - s) : 256;

      if (md_read(&a, s, k, buf) != 0) {
        fprintf(stderr, "read failed at %llu\n", (unsigned long long)s);
        return 1;
      }
      fwrite(buf, 512, k, stdout);
    }
    return 0;
  }
  if (argc == 3 && strcmp(argv[1], "examine") == 0) {
    md_sb_t sb;
    uint8_t buf[4096];
    FILE   *fp = fopen(argv[2], "rb");

    if (fp == NULL || fseeko(fp, 8 * 512, SEEK_SET) != 0 || fread(buf, 1, sizeof buf, fp) != sizeof buf)
      return 1;
    if (md_sb_decode(buf, sizeof buf, &sb) != MDS_OK)
      return 1;
    printf("name %s level %u layout %u chunk %uK disks %u size %llu data_offset %llu events %llu dev %u bitmap %d\n",
           sb.set_name, (unsigned)sb.level, (unsigned)sb.layout, (unsigned)sb.chunksize / 2u, (unsigned)sb.raid_disks,
           (unsigned long long)sb.size, (unsigned long long)sb.data_offset, (unsigned long long)sb.events,
           (unsigned)sb.dev_number, (sb.feature_map & 1) != 0);
    return 0;
  }
  fprintf(stderr, "usage: raidfile create|read|examine ...\n");
  return 2;
}
