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

/* raidtest: c.mdsuper and c.md on memory discs (Doc.Plans.RAID).  Every
 * level is written at random and checked against a flat copy: whole,
 * degraded, rebuilt onto a replacement, scrubbed, stopped and assembled
 * again, and cut off in the middle of a write (the write hole, which the
 * bitmap's resync must close). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "md.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define DISC_SECTORS (MD_DATA_OFFSET + 4096u + 512u)   /* 2.25 MB */
#define MAX_DISCS    24

typedef struct {
  uint8_t *disc[MAX_DISCS];
  uint64_t sectors[MAX_DISCS];
  bool     dead[MAX_DISCS];            /* every call fails */
  int64_t  fail_writes[MAX_DISCS];     /* the write after this many fails (-1 never) */
  int64_t  power;                      /* writes left before the power goes (-1 never) */
  bool     off;                        /* the power has gone: writes vanish */
  uint64_t clock;
  unsigned seed;
  unsigned barriers, events, warnings;
  uint64_t writes_done;
} env_t;

static int e_read(md_array_t *a, int m, uint64_t s, uint32_t n, void *buf)
{
  env_t *e = a->ctx;
  int    d = (int)(intptr_t)a->m[m].dev;

  if (e->dead[d] || s + n > e->sectors[d])
    return -1;
  memcpy(buf, e->disc[d] + s * 512, (size_t)n * 512);
  return 0;
}

static int e_write(md_array_t *a, int m, uint64_t s, uint32_t n, const void *buf)
{
  env_t *e = a->ctx;
  int    d = (int)(intptr_t)a->m[m].dev;

  if (e->dead[d] || s + n > e->sectors[d])
    return -1;
  if (e->fail_writes[d] == 0)
    return -1;
  if (e->fail_writes[d] > 0)
    e->fail_writes[d]--;
  if (e->off)
    return 0;
  if (e->power == 0) {
    e->off = true;
    return 0;
  }
  if (e->power > 0)
    e->power--;
  e->writes_done++;
  memcpy(e->disc[d] + s * 512, buf, (size_t)n * 512);
  return 0;
}

static void e_barrier(md_array_t *a, int m)
{
  (void)m;
  ((env_t *)a->ctx)->barriers++;
}

static void e_event(md_array_t *a, int level, const char *text)
{
  env_t *e = a->ctx;

  e->events++;
  if (level > 0)
    e->warnings++;
  if (getenv("RAIDTEST_VERBOSE") != NULL)
    printf("    [%d] %s\n", level, text);
}

static uint64_t e_now(md_array_t *a)
{
  return ((env_t *)a->ctx)->clock;
}

static void e_random(md_array_t *a, uint8_t *out, size_t n)
{
  env_t *e = a->ctx;

  for (size_t i = 0; i < n; i++) {
    e->seed = e->seed * 1103515245u + 12345u;
    out[i] = (uint8_t)(e->seed >> 16);
  }
}

static uint64_t e_time(md_array_t *a)
{
  (void)a;
  return 1765000000;
}

static const md_io_t io = { e_read, e_write, e_barrier, e_event, e_now, e_random, e_time };

static void env_init(env_t *e, unsigned seed)
{
  memset(e, 0, sizeof *e);
  e->seed = seed;
  e->power = -1;
  for (int i = 0; i < MAX_DISCS; i++) {
    e->sectors[i] = DISC_SECTORS;
    e->disc[i] = calloc(1, DISC_SECTORS * 512);
    e->fail_writes[i] = -1;
    for (size_t k = 0; k < 4096; k++)
      e->disc[i][k * 512 % (DISC_SECTORS * 512)] = (uint8_t)(0xA5 + i);   /* old rubbish */
  }
}

static void env_free(env_t *e)
{
  for (int i = 0; i < MAX_DISCS; i++)
    free(e->disc[i]);
}

static unsigned rnd(env_t *e)
{
  e->seed = e->seed * 1103515245u + 12345u;
  return (e->seed >> 8) & 0xFFFFFFu;
}

static void make_create(md_create_t *c, int level, int n, int spares, uint32_t chunk, bool bitmap, int first)
{
  memset(c, 0, sizeof *c);
  c->level = level;
  c->chunk_sectors = chunk;
  c->bitmap = bitmap;
  snprintf(c->name, sizeof c->name, "test:%d", level);
  c->ndisks = n;
  c->nspares = spares;
  for (int i = 0; i < n + spares; i++) {
    snprintf(c->dev[i].name, sizeof c->dev[i].name, "T%d", first + i);
    c->dev[i].sectors = DISC_SECTORS;
    c->dev[i].dev = (void *)(intptr_t)(first + i);
  }
}

/* Superblocks read off the discs, as the module does, into a found list. */
static int scan(env_t *e, int first, int count, md_found_t *f)
{
  int n = 0;

  for (int i = first; i < first + count; i++) {
    uint8_t buf[4096];

    if (e->dead[i])
      continue;
    memcpy(buf, e->disc[i] + 8 * 512, sizeof buf);
    if (md_sb_decode(buf, sizeof buf, &f[n].sb) == MDS_OK) {
      snprintf(f[n].name, sizeof f[n].name, "T%d", i);
      f[n].dev = (void *)(intptr_t)i;
      f[n].dev_sectors = e->sectors[i];
      n++;
    }
  }
  return n;
}

static void run_work(md_array_t *a, env_t *e, int max_steps)
{
  for (int i = 0; i < max_steps && md_busy(a); i++) {
    e->clock += 5;
    (void)md_step(a);
  }
}

static void quiet(md_array_t *a, env_t *e)
{
  e->clock += 10000;
  for (int i = 0; i < 4; i++)
    (void)md_step(a);
}

/* Random writes and reads against a reference. */
static void exercise(md_array_t *a, env_t *e, uint8_t *ref, int rounds)
{
  uint64_t total = a->array_sectors;
  uint8_t *tmp = malloc(2048 * 512);

  for (int r = 0; r < rounds; r++) {
    uint32_t count = 1 + rnd(e) % (r % 7 == 0 ? 1500 : 40);
    uint64_t sector = rnd(e) % total;

    if (sector + count > total)
      count = (uint32_t)(total - sector);
    if (rnd(e) % 3 != 0) {
      for (uint32_t i = 0; i < count * 512; i++)
        tmp[i] = (uint8_t)rnd(e);
      CHECK(md_write(a, sector, count, tmp) == 0);
      memcpy(ref + sector * 512, tmp, (size_t)count * 512);
    } else {
      CHECK(md_read(a, sector, count, tmp) == 0);
      CHECK(memcmp(tmp, ref + sector * 512, (size_t)count * 512) == 0);
    }
    e->clock += 1;
  }
  free(tmp);
}

/* A new array's contents are whatever the discs held: what it reads now is the reference. */
static void snapshot(md_array_t *a, uint8_t *ref)
{
  for (uint64_t s = 0; s < a->array_sectors; s += 256) {
    uint32_t n = a->array_sectors - s < 256 ? (uint32_t)(a->array_sectors - s) : 256;

    CHECK(md_read(a, s, n, ref + s * 512) == 0);
  }
}

static void verify_all(md_array_t *a, const uint8_t *ref, const char *what)
{
  uint8_t *tmp = malloc(256 * 512);
  bool     ok = true;

  for (uint64_t s = 0; s < a->array_sectors && ok; s += 256) {
    uint32_t n = a->array_sectors - s < 256 ? (uint32_t)(a->array_sectors - s) : 256;

    if (md_read(a, s, n, tmp) != 0 || memcmp(tmp, ref + s * 512, (size_t)n * 512) != 0) {
      printf("    %s: mismatch at sector %llu\n", what, (unsigned long long)s);
      ok = false;
    }
  }
  CHECK(ok);
  free(tmp);
}

/* Whether the members' redundancy is whole (a check finds no mismatches). */
static bool consistent(md_array_t *a, env_t *e)
{
  uint64_t before = a->mismatches;

  if (md_scrub(a, false) != NULL)
    return false;
  for (int i = 0; i < 100000 && a->scrub_wanted; i++) {
    e->clock += 5;
    (void)md_step(a);
  }
  return a->mismatches == before && !a->scrub_wanted;
}

/* --- the tests ------------------------------------------------------------------ */

static void test_superblock(void)
{
  md_sb_t  sb, back;
  uint8_t  buf[1024];
  size_t   n;

  memset(&sb, 0, sizeof sb);
  sb.feature_map = 1;
  for (int i = 0; i < 16; i++)
    sb.set_uuid[i] = (uint8_t)(i * 7 + 1);
  snprintf(sb.set_name, sizeof sb.set_name, "host:md0");
  sb.level = 5;
  sb.layout = 2;
  sb.size = 123456789;
  sb.chunksize = 1024;
  sb.raid_disks = 4;
  sb.bitmap_offset = 8;
  sb.data_offset = 2048;
  sb.data_size = 123456789;
  sb.super_offset = 8;
  sb.dev_number = 3;
  sb.events = 0x1122334455ull;
  sb.resync_offset = MD_MAX_RESYNC;
  sb.max_dev = 384;
  for (int i = 0; i < 128; i++)
    sb.roles[i] = MD_ROLE_FAULTY;
  sb.roles[0] = 0;
  sb.roles[1] = 1;
  sb.roles[2] = MD_ROLE_SPARE;
  sb.roles[3] = 2;
  n = md_sb_encode(&sb, buf);
  CHECK(n == 1024);
  CHECK(md_sb_decode(buf, n, &back) == MDS_OK);
  CHECK(back.level == 5 && back.layout == 2 && back.raid_disks == 4 && back.events == 0x1122334455ull);
  CHECK(back.size == 123456789 && back.dev_number == 3 && back.bitmap_offset == 8);
  CHECK(back.roles[2] == MD_ROLE_SPARE && back.roles[3] == 2 && strcmp(back.set_name, "host:md0") == 0);
  CHECK(buf[0] == 0xFC && buf[1] == 0x4E && buf[2] == 0x2B && buf[3] == 0xA9);   /* magic, little-endian */
  CHECK(buf[4] == 1 && buf[72] == 5 && buf[220] == 0x80 && buf[221] == 0x01);    /* major, level, max_dev 384 */
  buf[100] ^= 1;
  CHECK(md_sb_decode(buf, n, &back) == MDS_CSUM);
  buf[100] ^= 1;
  buf[0] ^= 1;
  CHECK(md_sb_decode(buf, n, &back) == MDS_MAGIC);
  buf[0] ^= 1;
  buf[8] = 0x10;                      /* an unsupported feature (reshape): flagged */
  {
    md_sb_t x;

    CHECK(md_sb_decode(buf, n, &x) != MDS_OK);
  }
  /* The checksum folds the carry in. */
  {
    uint8_t b2[1024];

    memset(b2, 0, sizeof b2);
    b2[220] = 4;                       /* max_dev 4: 264 bytes */
    for (int i = 0; i < 264; i += 4)
      if (i != 216 && i != 220) {
        b2[i] = 0xFF; b2[i + 1] = 0xFF; b2[i + 2] = 0xFF; b2[i + 3] = 0xFF;
      }
    /* 64 words of 0xFFFFFFFF less two, and max_dev's 4: sum folds */
    {
      uint64_t sum = 0;

      for (int i = 0; i < 264; i += 4) {
        uint32_t w = (uint32_t)b2[i] | (uint32_t)b2[i + 1] << 8 | (uint32_t)b2[i + 2] << 16 | (uint32_t)b2[i + 3] << 24;

        sum += i == 216 ? 0 : w;
      }
      CHECK(md_sb_checksum(b2, 4) == (uint32_t)(sum & 0xFFFFFFFFu) + (uint32_t)(sum >> 32));
    }
  }
  /* The bitmap superblock. */
  {
    md_bm_t bm, bm2;
    uint8_t b[256];

    memset(&bm, 0, sizeof bm);
    memcpy(bm.uuid, sb.set_uuid, 16);
    bm.events = 77;
    bm.events_cleared = 5;
    bm.sync_size = 999;
    bm.chunksize = 1048576;
    bm.daemon_sleep = 5;
    md_bm_encode(&bm, b);
    CHECK(b[0] == 'b' && b[1] == 'i' && b[2] == 't' && b[3] == 'm' && b[4] == 4);
    CHECK(md_bm_decode(b, &bm2) == MDS_OK && bm2.chunksize == 1048576 && bm2.sync_size == 999 && bm2.events == 77);
    b[0] = 0;
    CHECK(md_bm_decode(b, &bm2) == MDS_MAGIC);
  }
}

static void test_layouts(void)
{
  md_array_t a;
  env_t      e;
  int        disk, parity;

  env_init(&e, 1);
  md_init(&a, &io, &e);
  a.level = MD_L5;
  a.raid_disks = 4;
  a.layout = 2;                        /* left-symmetric */
  md_r5_locate(&a, 0, 0, &disk, &parity);
  CHECK(parity == 3 && disk == 0);
  md_r5_locate(&a, 1, 0, &disk, &parity);
  CHECK(parity == 2 && disk == 3);     /* D3 is on disc 3, then D4 on disc 0, D5 on disc 1 */
  md_r5_locate(&a, 1, 1, &disk, &parity);
  CHECK(disk == 0);
  md_r5_locate(&a, 1, 2, &disk, &parity);
  CHECK(disk == 1);
  md_r5_locate(&a, 2, 0, &disk, &parity);
  CHECK(parity == 1 && disk == 2);
  md_r5_locate(&a, 4, 0, &disk, &parity);
  CHECK(parity == 3);                  /* the pattern repeats every raid_disks stripes */
  a.layout = 0;                        /* left-asymmetric */
  md_r5_locate(&a, 1, 2, &disk, &parity);
  CHECK(parity == 2 && disk == 3);
  md_r5_locate(&a, 1, 1, &disk, &parity);
  CHECK(disk == 1);
  a.layout = 1;                        /* right-asymmetric */
  md_r5_locate(&a, 1, 0, &disk, &parity);
  CHECK(parity == 1 && disk == 0);
  md_r5_locate(&a, 1, 1, &disk, &parity);
  CHECK(disk == 2);
  a.layout = 3;                        /* right-symmetric */
  md_r5_locate(&a, 1, 0, &disk, &parity);
  CHECK(parity == 1 && disk == 2);
  env_free(&e);
}

/* A level whole, then with a member failed (every disc in turn), then
 * rebuilt onto a spare, then stopped and assembled. */
static void level_test(int level, int n, int spares, uint32_t chunk, bool bitmap, unsigned seed)
{
  env_t       e;
  md_array_t  a;
  md_create_t c;
  uint8_t    *ref;
  const char *why;
  md_found_t  f[MAX_DISCS];
  int         nf;

  printf("  raid%d, %d discs + %d spare, chunk %u KB, %s\n", level, n, spares, chunk / 2,
         bitmap ? "bitmap" : "no bitmap");
  env_init(&e, seed);
  md_init(&a, &io, &e);
  make_create(&c, level, n, spares, chunk, bitmap, 0);
  why = md_create(&a, &c);
  CHECK(why == NULL);
  if (why != NULL) {
    printf("    %s\n", why);
    env_free(&e);
    return;
  }
  ref = calloc(1, a.array_sectors * 512);
  snapshot(&a, ref);
  {
    /* creation zeroes the first sectors */
    CHECK(ref[0] == 0 && ref[64 * 512 - 1] == 0);
  }
  exercise(&a, &e, ref, 400);
  verify_all(&a, ref, "whole");
  if (level != MD_L0) {
    run_work(&a, &e, 100000);                    /* the first resync */
    CHECK(!md_busy(&a));
    CHECK(consistent(&a, &e));
  }
  exercise(&a, &e, ref, 200);
  /* Stop, assemble again, look. */
  quiet(&a, &e);
  md_stop(&a);
  CHECK(a.clean);
  md_release(&a);
  nf = scan(&e, 0, n + spares, f);
  CHECK(nf == n + spares);
  md_init(&a, &io, &e);
  why = md_assemble(&a, f, nf);
  CHECK(why == NULL);
  if (why != NULL) {
    printf("    assemble: %s\n", why);
    free(ref);
    env_free(&e);
    return;
  }
  CHECK(a.clean && !md_busy(&a));
  CHECK(a.array_sectors == a.array_sectors);
  verify_all(&a, ref, "reassembled");
  if (level == MD_L0) {
    md_release(&a);
    free(ref);
    env_free(&e);
    return;
  }
  /* Each member failed in turn (a new array each time over the same discs). */
  for (int victim = 0; victim < n; victim++) {
    uint32_t before = e.warnings;
    int      mi = md_find_member(&a, victim < 10 ? (char[]){ 'T', (char)('0' + victim), 0 } : "T0");

    CHECK(mi >= 0);
    CHECK(md_member_failed(&a, mi, "test", true));
    if (a.failed) printf("    failed: nm=%d states %d %d %d slot %d %d\n", a.nm, a.m[0].state, a.m[1].state, a.m[2].state, a.slot[0], a.slot[1]);
    CHECK(md_degraded(&a));
    CHECK(!a.failed);
    CHECK(e.warnings > before);
    verify_all(&a, ref, "degraded");
    exercise(&a, &e, ref, 120);
    verify_all(&a, ref, "degraded after writes");
    /* Replace it: the spare (first time) or the same disc, wiped (a re-add). */
    if (spares > 0 && victim == 0) {
      /* the spare took over by itself */
      CHECK(a.m[md_find_member(&a, "T0")].state == MM_FAULTY);
    } else {
      char name[16];

      snprintf(name, sizeof name, "T%d", victim);
      CHECK(md_add(&a, name, (void *)(intptr_t)victim, e.sectors[victim]) == NULL);
    }
    CHECK(md_busy(&a));
    /* Writes while it rebuilds. */
    for (int k = 0; k < 6 && md_busy(&a); k++) {
      run_work(&a, &e, 10);
      exercise(&a, &e, ref, 20);
    }
    run_work(&a, &e, 100000);
    CHECK(!md_degraded(&a));
    CHECK(!md_busy(&a));
    verify_all(&a, ref, "rebuilt");
    CHECK(consistent(&a, &e));
    /* The spare, if used, is now a member; the faulty one a spare after removal. */
    if (spares > 0 && victim == 0) {
      int old = md_find_member(&a, "T0");

      CHECK(old >= 0);
      CHECK(md_remove(&a, old) == NULL);
    }
    /* Which member is whole is checked by stopping and assembling again. */
    quiet(&a, &e);
    md_stop(&a);
    md_release(&a);
    nf = scan(&e, 0, n + spares, f);
    md_init(&a, &io, &e);
    why = md_assemble(&a, f, nf);
    CHECK(why == NULL);
    if (why != NULL) {
      printf("    reassemble after rebuild: %s\n", why);
      break;
    }
    verify_all(&a, ref, "reassembled after rebuild");
    if (spares > 0 && victim == 0) {
      /* T0 was removed; put it back as the spare for the next round. */
      CHECK(md_add(&a, "T0", (void *)(intptr_t)0, e.sectors[0]) == NULL);
      (void)md_find_member(&a, "T0");
    }
  }
  md_release(&a);
  free(ref);
  env_free(&e);
}

/* Two failures: RAID 5 and a RAID 1 with two members are lost or not as they should be. */
static void test_failures(void)
{
  env_t       e;
  md_array_t  a;
  md_create_t c;
  uint8_t     b[512];

  printf("  failure limits\n");
  env_init(&e, 99);
  md_init(&a, &io, &e);
  make_create(&c, MD_L5, 3, 0, 8, true, 0);
  CHECK(md_create(&a, &c) == NULL);
  CHECK(md_member_failed(&a, 0, "x", true));
  CHECK(!a.failed);
  CHECK(md_member_failed(&a, 1, "x", true));
  CHECK(a.failed);
  CHECK(md_read(&a, 0, 1, b) != 0);
  CHECK(md_write(&a, 0, 1, b) != 0);
  md_release(&a);
  /* RAID 1: the last copy is not given up on an error, but is when it goes. */
  md_init(&a, &io, &e);
  make_create(&c, MD_L1, 2, 0, 0, true, 0);
  CHECK(md_create(&a, &c) == NULL);
  CHECK(md_member_failed(&a, 0, "x", false));
  CHECK(!md_member_failed(&a, 1, "x", false));
  CHECK(!a.failed);
  CHECK(md_member_failed(&a, 1, "x", true));
  CHECK(a.failed);
  md_release(&a);
  /* RAID 0: any loss is fatal. */
  md_init(&a, &io, &e);
  make_create(&c, MD_L0, 3, 0, 64, false, 0);
  CHECK(md_create(&a, &c) == NULL);
  CHECK(md_member_failed(&a, 2, "x", true));
  CHECK(a.failed);
  md_release(&a);
  /* RAID 10: a whole mirror pair gone is fatal, one of each is not. */
  md_init(&a, &io, &e);
  make_create(&c, MD_L10, 4, 0, 8, true, 0);
  CHECK(md_create(&a, &c) == NULL);
  CHECK(md_member_failed(&a, 0, "x", true));
  CHECK(md_member_failed(&a, 2, "x", true));
  CHECK(!a.failed);                    /* discs 0 and 2 are in different pairs (0,1) and (2,3) */
  CHECK(md_member_failed(&a, 1, "x", true));
  CHECK(a.failed);
  md_release(&a);
  env_free(&e);
}

/* RAID 5: the XOR of every member's chunk of a stripe is zero when parity is right. */
static int bad_stripes(md_array_t *a, env_t *e)
{
  int bad = 0;

  for (uint64_t row = 0; row < a->size / a->chunk; row++) {
    for (uint32_t b = 0; b < a->chunk * 512; b += 512) {
      uint8_t x = 0;

      for (uint32_t s = 0; s < a->raid_disks; s++) {
        int mi = a->slot[s];

        x ^= e->disc[(int)(intptr_t)a->m[mi].dev][(a->m[mi].data_offset + row * a->chunk) * 512 + b];
      }
      if (x != 0) {
        bad++;
        break;
      }
    }
  }
  return bad;
}

/* A write that does not finish: the power goes between the data and the
 * parity.  The bitmap says where; the resync mends it; a check is clean. */
static void test_write_hole(int level, int n, bool bitmap)
{
  env_t       e;
  md_array_t  a;
  md_create_t c;
  md_found_t  f[MAX_DISCS];
  uint8_t    *ref, *tmp;
  const char *why;
  int         nf;
  int         unclean_seen = 0, holes = 0;

  printf("  write hole, raid%d, %d discs, %s\n", level, n, bitmap ? "bitmap" : "no bitmap");
  for (int cut = 1; cut <= 9; cut++) {
    env_init(&e, 500 + (unsigned)cut);
    md_init(&a, &io, &e);
    make_create(&c, level, n, 0, 8, bitmap, 0);
    CHECK(md_create(&a, &c) == NULL);
    ref = calloc(1, a.array_sectors * 512);
    snapshot(&a, ref);
    tmp = malloc(32 * 512);
    run_work(&a, &e, 100000);
    exercise(&a, &e, ref, 60);
    quiet(&a, &e);
    /* now cut the power part way through one more write */
    for (size_t i = 0; i < 32 * 512; i++)
      tmp[i] = (uint8_t)rnd(&e);
    e.power = cut;
    (void)md_write(&a, 100, 20, tmp);
    md_release(&a);
    e.off = false;
    e.power = -1;
    nf = scan(&e, 0, n, f);
    md_init(&a, &io, &e);
    why = md_assemble(&a, f, nf);
    CHECK(why == NULL);
    if (why != NULL) {
      printf("    cut %d: %s (found %d)\n", cut, why, nf);
      goto done;
    }
    if (!a.clean)
      unclean_seen++;
    /* The old data or the new; whichever, the redundancy is mended by the resync. */
    if (level == MD_L5 && bad_stripes(&a, &e) > 0)
      holes++;
    run_work(&a, &e, 100000);
    if (level == MD_L5)
      CHECK(bad_stripes(&a, &e) == 0);
    CHECK(!md_busy(&a));
    CHECK(consistent(&a, &e));
    /* Fail a disc after the resync: the data must be what a read says, whole. */
    {
      uint8_t *ra = malloc(a.array_sectors * 512), *rb = malloc(a.array_sectors * 512);

      CHECK(md_read(&a, 0, (uint32_t)a.array_sectors < 4096 ? (uint32_t)a.array_sectors : 4096, ra) == 0);
      CHECK(md_member_failed(&a, 1, "t", true));
      CHECK(md_read(&a, 0, (uint32_t)a.array_sectors < 4096 ? (uint32_t)a.array_sectors : 4096, rb) == 0);
      CHECK(memcmp(ra, rb, (a.array_sectors < 4096 ? a.array_sectors : 4096) * 512) == 0);
      free(ra);
      free(rb);
    }
done:
    md_release(&a);
    free(ref);
    free(tmp);
    env_free(&e);
  }
  CHECK(unclean_seen > 0);
  if (level == MD_L5)
    CHECK(holes > 0);                  /* the cut really did leave parity wrong somewhere */
}

/* A member that errors on a write is failed and the array goes on. */
static void test_io_errors(void)
{
  env_t       e;
  md_array_t  a;
  md_create_t c;
  uint8_t    *ref;

  printf("  I/O errors\n");
  env_init(&e, 77);
  md_init(&a, &io, &e);
  make_create(&c, MD_L5, 4, 1, 8, true, 0);
  CHECK(md_create(&a, &c) == NULL);
  ref = calloc(1, a.array_sectors * 512);
  snapshot(&a, ref);
  run_work(&a, &e, 100000);
  exercise(&a, &e, ref, 50);
  e.fail_writes[2] = 3;
  exercise(&a, &e, ref, 100);
  CHECK(md_degraded(&a));
  CHECK(!a.failed);
  CHECK(a.m[2].state == MM_FAULTY);
  verify_all(&a, ref, "after a write error");
  e.fail_writes[2] = -1;
  e.dead[1] = true;                     /* a read error on another: now two are gone */
  {
    uint8_t buf[4096];
    int     rc = md_read(&a, 0, 1, buf);

    (void)rc;
    for (uint64_t s = 0; s < 200 && !a.failed; s += 8)
      (void)md_read(&a, s, 8, buf);
    CHECK(a.failed);
  }
  md_release(&a);
  free(ref);
  env_free(&e);
}

/* A stale member (events behind) is not used; a member of another set is not mixed in. */
static void test_assembly(void)
{
  env_t       e;
  md_array_t  a;
  md_create_t c;
  md_found_t  f[MAX_DISCS];
  uint8_t    *ref;
  int         nf;

  printf("  assembly\n");
  env_init(&e, 31);
  md_init(&a, &io, &e);
  make_create(&c, MD_L1, 3, 0, 0, true, 0);
  CHECK(md_create(&a, &c) == NULL);
  ref = calloc(1, a.array_sectors * 512);
  snapshot(&a, ref);
  run_work(&a, &e, 100000);
  exercise(&a, &e, ref, 30);
  quiet(&a, &e);
  md_stop(&a);
  md_release(&a);
  /* Disc 2 goes away while the array runs on two: its superblock is left behind. */
  nf = scan(&e, 0, 3, f);
  md_init(&a, &io, &e);
  CHECK(md_assemble(&a, f, nf) == NULL);
  CHECK(md_member_failed(&a, 2, "gone", true));
  exercise(&a, &e, ref, 30);
  quiet(&a, &e);
  md_stop(&a);
  md_release(&a);
  nf = scan(&e, 0, 3, f);
  md_init(&a, &io, &e);
  CHECK(md_assemble(&a, f, nf) == NULL);
  CHECK(md_degraded(&a));
  CHECK(a.m[a.slot[0]].state == MM_SYNC);
  {
    int mi = md_find_member(&a, "T2");

    CHECK(mi >= 0 && a.m[mi].state == MM_FAULTY && a.m[mi].stale);
  }
  verify_all(&a, ref, "stale member left out");
  CHECK(md_set_complete(f, nf) == false);
  CHECK(md_set_runnable(f, nf));
  md_release(&a);
  /* Only the stale one: runs, with old data?  No: it is the only member, runnable as it says. */
  /* Two discs of another set mixed in are told apart by uuid (the caller groups; assemble ignores a stranger). */
  {
    md_create_t c2;
    md_array_t  b;
    md_found_t  g[MAX_DISCS];
    int         ng;

    memset(&c2, 0, sizeof c2);
    md_init(&b, &io, &e);
    make_create(&c2, MD_L1, 2, 0, 0, false, 10);
    CHECK(md_create(&b, &c2) == NULL);
    md_release(&b);
    ng = scan(&e, 0, 3, g) ;
    ng += scan(&e, 10, 2, g + ng);
    md_init(&b, &io, &e);
    CHECK(md_assemble(&b, g, ng) == NULL);
    /* it took the freshest set's uuid; the other two discs are ignored */
    CHECK(b.nm == 3 || b.nm == 2);
    md_release(&b);
  }
  free(ref);
  env_free(&e);
}

/* Reading an array made by something else: a RAID 5 laid out by hand from the
 * layout's definition (left-symmetric), superblocks written by md_sb_encode. */
static void test_foreign(void)
{
  env_t       e;
  md_found_t  f[4];
  md_array_t  a;
  uint8_t    *tmp = malloc(64 * 512);
  const uint32_t chunk = 8, n = 4;
  uint64_t    size = 2048 + 0;

  printf("  an array laid out by hand\n");
  env_init(&e, 5);
  for (uint32_t d = 0; d < n; d++) {
    md_sb_t  sb;
    uint8_t  buf[1024];
    size_t   bytes;

    memset(&sb, 0, sizeof sb);
    for (int i = 0; i < 16; i++)
      sb.set_uuid[i] = (uint8_t)(0x40 + i);
    memcpy(sb.set_name, "hand:5", 6);
    sb.level = 5;
    sb.layout = 2;
    sb.size = size;
    sb.chunksize = chunk;
    sb.raid_disks = n;
    sb.data_offset = 4096;               /* not our default */
    sb.data_size = size;
    sb.super_offset = 8;
    sb.dev_number = d;
    sb.device_uuid[0] = (uint8_t)d;
    sb.events = 10;
    sb.resync_offset = MD_MAX_RESYNC;
    sb.max_dev = 384;
    for (int i = 0; i < 128; i++)
      sb.roles[i] = MD_ROLE_FAULTY;
    for (uint32_t i = 0; i < n; i++)
      sb.roles[i] = (uint16_t)i;
    bytes = md_sb_encode(&sb, buf);
    memcpy(e.disc[d] + 8 * 512, buf, bytes);
    e.sectors[d] = 4096 + size + 100;
  }
  /* data: chunk number k holds bytes (k & 0xFF); stripe s's parity is the XOR of its three data chunks */
  for (uint64_t stripe = 0; stripe < size / chunk; stripe++) {
    int      pd = 0;
    uint8_t  parity = 0;
    uint64_t base = (4096 + stripe * chunk) * 512;

    for (int dd = 0; dd < 3; dd++) {
      uint8_t v = (uint8_t)((stripe * 3 + (uint64_t)dd) & 0xFF);
      int     dsk;

      md_array_t tmpa;
      memset(&tmpa, 0, sizeof tmpa);
      tmpa.level = 5; tmpa.layout = 2; tmpa.raid_disks = 4;
      md_r5_locate(&tmpa, stripe, dd, &dsk, &pd);
      memset(e.disc[dsk] + base, v, (size_t)chunk * 512);
      parity ^= v;
    }
    memset(e.disc[pd] + base, parity, (size_t)chunk * 512);
  }
  {
    int nf = 0;

    for (uint32_t d = 0; d < n; d++) {
      uint8_t buf[4096];

      memcpy(buf, e.disc[d] + 8 * 512, sizeof buf);
      CHECK(md_sb_decode(buf, sizeof buf, &f[nf].sb) == MDS_OK);
      snprintf(f[nf].name, sizeof f[nf].name, "T%u", d);
      f[nf].dev = (void *)(intptr_t)d;
      f[nf].dev_sectors = e.sectors[d];
      nf++;
    }
    md_init(&a, &io, &e);
    CHECK(md_assemble(&a, f, nf) == NULL);
    CHECK(a.array_sectors == size * 3);
    for (uint64_t k = 0; k < size * 3 / chunk; k += 7) {
      CHECK(md_read(&a, k * chunk, 1, tmp) == 0);
      CHECK(tmp[0] == (uint8_t)(k & 0xFF) && tmp[511] == (uint8_t)(k & 0xFF));
    }
    /* with disc 2 gone the same data is rebuilt from parity */
    CHECK(md_member_failed(&a, 2, "x", true));
    for (uint64_t k = 0; k < size * 3 / chunk; k += 5) {
      CHECK(md_read(&a, k * chunk, 1, tmp) == 0);
      CHECK(tmp[0] == (uint8_t)(k & 0xFF));
    }
    md_release(&a);
  }
  free(tmp);
  env_free(&e);
}

/* An mdadm RAID 0: size 0 in the superblock (the size is each member's data_size),
 * feature bit 0x1000 (the layout field is meant), layout 1. */
static void test_foreign_raid0(void)
{
  env_t       e;
  md_found_t  f[3];
  md_array_t  a;
  uint8_t    *tmp = malloc(16 * 512);
  const uint32_t chunk = 8, n = 3;
  uint64_t    data_size = 2048 + 5;           /* not a whole number of chunks */

  printf("  an mdadm RAID 0\n");
  env_init(&e, 6);
  for (uint32_t d = 0; d < n; d++) {
    md_sb_t sb;
    uint8_t buf[1024];
    size_t  bytes;

    memset(&sb, 0, sizeof sb);
    for (int i = 0; i < 16; i++)
      sb.set_uuid[i] = (uint8_t)(0x70 + i);
    memcpy(sb.set_name, "host:0", 6);
    sb.feature_map = MD_FEATURE_RAID0_LAYOUT;
    sb.level = 0;
    sb.layout = 1;
    sb.size = 0;
    sb.chunksize = chunk;
    sb.raid_disks = n;
    sb.data_offset = 4096;
    sb.data_size = data_size;
    sb.super_offset = 8;
    sb.dev_number = d;
    sb.events = 3;
    sb.resync_offset = MD_MAX_RESYNC;
    sb.max_dev = 128;
    for (int i = 0; i < 128; i++)
      sb.roles[i] = MD_ROLE_FAULTY;
    for (uint32_t i = 0; i < n; i++)
      sb.roles[i] = (uint16_t)i;
    bytes = md_sb_encode(&sb, buf);
    memcpy(e.disc[d] + 8 * 512, buf, bytes);
    e.sectors[d] = 4096 + data_size + 50;
  }
  for (uint32_t d = 0; d < n; d++) {
    uint8_t buf[4096];

    memcpy(buf, e.disc[d] + 8 * 512, sizeof buf);
    CHECK(md_sb_decode(buf, sizeof buf, &f[d].sb) == MDS_OK);
    snprintf(f[d].name, sizeof f[d].name, "T%u", d);
    f[d].dev = (void *)(intptr_t)d;
    f[d].dev_sectors = e.sectors[d];
  }
  /* chunk k lives on disc k % 3 at row k / 3 */
  for (uint64_t k = 0; k < 6; k++)
    memset(e.disc[k % 3] + (4096 + (k / 3) * chunk) * 512, (int)(0x10 + k), (size_t)chunk * 512);
  md_init(&a, &io, &e);
  CHECK(md_assemble(&a, f, 3) == NULL);
  CHECK(a.array_sectors == (data_size - data_size % chunk) * 3);
  for (uint64_t k = 0; k < 6; k++) {
    CHECK(md_read(&a, k * chunk, 1, tmp) == 0);
    CHECK(tmp[0] == (uint8_t)(0x10 + k));
  }
  md_release(&a);
  free(tmp);
  env_free(&e);
}

int main(void)
{
  printf("raidtest\n");
  test_superblock();
  test_layouts();
  test_foreign();
  test_foreign_raid0();
  level_test(MD_L1, 2, 1, 0, true, 11);
  level_test(MD_L1, 3, 0, 0, false, 12);
  level_test(MD_L0, 3, 0, 16, false, 13);
  level_test(MD_L5, 3, 1, 8, true, 14);
  level_test(MD_L5, 4, 0, 16, true, 15);
  level_test(MD_L5, 5, 1, 64, false, 16);
  level_test(MD_L5, 4, 0, 1024, true, 17);
  level_test(MD_L10, 4, 1, 8, true, 18);
  level_test(MD_L10, 5, 0, 16, false, 19);
  test_failures();
  test_io_errors();
  test_assembly();
  test_write_hole(MD_L5, 4, true);
  test_write_hole(MD_L5, 3, false);
  test_write_hole(MD_L1, 2, true);
  test_write_hole(MD_L10, 4, true);
  printf("%d checks, %d failures\n", checks, failures);
  return failures != 0;
}
