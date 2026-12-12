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

/* boardtest: the Board page's Install to eMMC (c.bootcopy), on this
 * computer, between two image files in work/: a card laid out as
 * Tools.rk3399.mkcard's main_adfs lays it out (the MBR, idbloader at 64,
 * u-boot.itb at 16384, PBPBOOT, TRYBOOT and an ADFS partition, then
 * sectors that belong to nothing), and an "eMMC" full of something else
 * with a GPT's backup at its end.  It checks the plan, the copy, what is
 * left alone, the refusals, a stop part way, a target that does not keep
 * what it is given, a write that fails, and a source that changes while
 * it is copied. */

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bootargs.h"
#include "bootcopy.h"

#define SS        512u
#define CHUNK     2048u                 /* 1 MB, as the page uses */
#define P1        32768u                /* mkcard's FIRST */
#define P1_SIZE   8192u
#define P2        (P1 + P1_SIZE)
#define P2_SIZE   4096u
#define P3        (P2 + P2_SIZE)
#define P3_SIZE   20001u                /* not a whole number of chunks */
#define END       (P3 + P3_SIZE)
#define SRC_SIZE  (END + 3000u)
#define DST_SIZE  (END + 15000u)

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("boardtest: FAILED: %s\n", what);
  }
}

/* --- a device on a file ---------------------------------------------------------- */

typedef struct {
  int      fd;
  unsigned writes;                       /* calls so far */
  unsigned stop_after;                   /* set job->stop after this many writes, 0 never */
  unsigned fail_after;                   /* fail the write after this many, 0 never */
  uint64_t corrupt_at;                   /* a sector whose writes are spoilt, 0 none */
  bc_job_t *job;
  int      mutate_fd;                    /* the source, changed at this device's first read in the check */
  bool     mutated;
  int      map_fd;                       /* the source, its ADFS map changed at this device's first
                                          * write while copying */
  bool     map_changed;
} file_dev_t;

static const char *file_read(void *handle, uint64_t sector, uint32_t count, void *buf)
{
  file_dev_t *d = handle;

  if (d->mutate_fd >= 0 && !d->mutated && d->job != NULL && d->job->phase == BC_PHASE_CHECKING) {
    uint8_t junk[SS];

    memset(junk, 0x77, sizeof junk);
    if (pwrite(d->mutate_fd, junk, SS, (off_t)(P3 + 5u) * SS) != SS)
      return "the source could not be changed";
    d->mutated = true;
  }
  if (pread(d->fd, buf, (size_t)count * SS, (off_t)(sector * SS)) != (ssize_t)(count * SS))
    return "short read";
  return NULL;
}

static const char *file_write(void *handle, uint64_t sector, uint32_t count, const void *buf,
                              bool sync)
{
  file_dev_t *d = handle;

  (void)sync;
  d->writes++;
  if (d->map_fd >= 0 && !d->map_changed && d->job != NULL && d->job->phase == BC_PHASE_COPYING &&
      d->job->adfs_count > 0) {
    uint8_t b;
    off_t   at = (off_t)(d->job->adfs[0].map_sector * SS + 100u);
    if (pread(d->map_fd, &b, 1, at) != 1)
      return "the source's map could not be read";
    b ^= 0xFF;
    if (pwrite(d->map_fd, &b, 1, at) != 1)
      return "the source's map could not be changed";
    d->map_changed = true;
  }
  if (d->fail_after != 0 && d->writes > d->fail_after)
    return "the card said no";
  if (pwrite(d->fd, buf, (size_t)count * SS, (off_t)(sector * SS)) != (ssize_t)(count * SS))
    return "short write";
  if (d->corrupt_at != 0 && d->corrupt_at >= sector && d->corrupt_at < sector + count) {
    uint8_t b = 0xFF;
    if (pwrite(d->fd, &b, 1, (off_t)(d->corrupt_at * SS + 100u)) != 1)
      return "short write";
  }
  if (d->stop_after != 0 && d->writes >= d->stop_after && d->job != NULL)
    d->job->stop = true;
  return NULL;
}

static bc_device_t device(file_dev_t *d, int fd, uint64_t sectors)
{
  bc_device_t v;

  memset(d, 0, sizeof *d);
  d->fd = fd;
  d->mutate_fd = -1;
  d->map_fd = -1;
  v.read = file_read;
  v.write = file_write;
  v.handle = d;
  v.sectors = sectors;
  v.sector_size = SS;
  return v;
}

/* --- the images --------------------------------------------------------------------- */

static void put32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

static void mbr_entry(uint8_t *s0, unsigned i, bool boot, uint8_t type, uint32_t start,
                      uint32_t size)
{
  uint8_t *e = s0 + 446 + 16 * i;

  e[0] = boot ? 0x80 : 0x00;
  e[4] = type;
  put32(e + 8, start);
  put32(e + 12, size);
}

/* Every sector's bytes say which sector it is and which image. */
static void fill_sector(uint8_t *s, uint64_t n, uint8_t seed)
{
  for (unsigned i = 0; i < SS; i++)
    s[i] = (uint8_t)(seed + n * 7u + i * 13u + (n >> 8));
}

static const char *SRC = "work/boardsrc.img", *DST = "work/boarddst.img";

static int make_source(bool gpt, bool signature)
{
  int     fd = open(SRC, O_RDWR | O_CREAT | O_TRUNC, 0644);
  uint8_t s[SS];

  if (fd < 0)
    return -1;
  for (uint64_t n = 0; n < SRC_SIZE; n++) {
    /* Zeros between the table and idbloader, and from the end of
     * u-boot.itb to P1, as a real card has. */
    if ((n >= 1 && n < BC_LOADER_SECTOR) || (n >= 16384u + 2000u && n < P1))
      memset(s, 0, SS);
    else
      fill_sector(s, n, 0x11);
    if (n == 0) {
      memset(s, 0, SS);
      put32(s + 0x1B8, 0x52534F50u);
      if (gpt) {
        mbr_entry(s, 0, false, 0xEE, 1, (uint32_t)SRC_SIZE - 1u);
      } else {
        mbr_entry(s, 0, true, 0x0C, P1, P1_SIZE);
        mbr_entry(s, 1, false, 0x0E, P2, P2_SIZE);
        mbr_entry(s, 2, false, 0xDA, P3, P3_SIZE);
      }
      if (signature) {
        s[510] = 0x55;
        s[511] = 0xAA;
      }
    }
    if (pwrite(fd, s, SS, (off_t)(n * SS)) != SS)
      return -1;
  }
  return fd;
}

static int make_target(uint64_t sectors)
{
  int     fd = open(DST, O_RDWR | O_CREAT | O_TRUNC, 0644);
  uint8_t s[SS];

  if (fd < 0)
    return -1;
  for (uint64_t n = 0; n < sectors; n++) {
    memset(s, 0xA5, SS);
    if (n == 0) {                        /* an old table: Armbian's, say */
      mbr_entry(s, 0, false, 0x83, 32768, 100000);
      s[510] = 0x55;
      s[511] = 0xAA;
    }
    if (n == sectors - 1u)               /* an old GPT's backup header */
      memcpy(s, "EFI PART", 8);
    if (pwrite(fd, s, SS, (off_t)(n * SS)) != SS)
      return -1;
  }
  return fd;
}

static bool same(int a, int b, uint64_t from, uint64_t to)
{
  static uint8_t x[CHUNK * SS], y[CHUNK * SS];

  for (uint64_t at = from; at < to;) {
    uint32_t n = to - at < CHUNK ? (uint32_t)(to - at) : CHUNK;

    if (pread(a, x, (size_t)n * SS, (off_t)(at * SS)) != (ssize_t)(n * SS) ||
        pread(b, y, (size_t)n * SS, (off_t)(at * SS)) != (ssize_t)(n * SS) ||
        memcmp(x, y, (size_t)n * SS) != 0)
      return false;
    at += n;
  }
  return true;
}

static bool all(int fd, uint64_t from, uint64_t to, uint8_t value)
{
  uint8_t s[SS];

  for (uint64_t n = from; n < to; n++) {
    if (pread(fd, s, SS, (off_t)(n * SS)) != SS)
      return false;
    for (unsigned i = 0; i < SS; i++)
      if (s[i] != value)
        return false;
  }
  return true;
}

/* --- a job -------------------------------------------------------------------------- */

static uint8_t  buffer[CHUNK * SS], back[CHUNK * SS], scratch[SS];
static uint32_t crc[4096];
static uint8_t  used[1024];
static uint32_t run_signature;           /* bc_job_t new_signature for the next run */

static bc_result_t run(bc_device_t *src, bc_device_t *dst, bc_job_t *job, bc_plan_t *plan)
{
  char        detail[160];
  bc_result_t r = bc_plan(src, dst, BC_LOADER_SECTOR, scratch, plan, detail, sizeof detail);
  size_t      need;

  if (r != BC_OK)
    return r;
  need = bc_crc_entries(plan, CHUNK);
  check(need < sizeof crc / sizeof crc[0] - 1u, "the CRC list fits the test's");
  check(bc_used_bytes(plan, CHUNK) < sizeof used - 1u, "the used map fits the test's");
  crc[need] = 0xC0FFEE11u;               /* a guard after the words it may use */
  used[bc_used_bytes(plan, CHUNK)] = 0x5Au;
  memset(job, 0, sizeof *job);
  job->src = src;
  job->dst = dst;
  job->plan = *plan;
  job->buffer = buffer;
  job->back = back;
  job->chunk = CHUNK;
  job->crc = crc;
  job->used = used;
  job->new_signature = run_signature;
  ((file_dev_t *)src->handle)->job = job;
  ((file_dev_t *)dst->handle)->job = job;
  bc_run(job);
  check(crc[need] == 0xC0FFEE11u, "bc_run writes no more CRC words than bc_crc_entries says");
  check(used[bc_used_bytes(plan, CHUNK)] == 0x5Au, "nor more of the used map than bc_used_bytes");
  return job->result;
}

/* boardtest --adfs <card> <emmc>: a card whose partition 3 is a real ADFS
 * G disc (made by Tools.adfs mkg; test.gcopy makes it and checks the
 * result with checkg): copied with its free space left out, then again
 * with the source's map changed part way, which must fail. */
static int adfs_case(const char *card, const char *emmc)
{
  int         sfd = open(card, O_RDWR), dfd = open(emmc, O_RDWR);
  file_dev_t  sd, dd;
  bc_device_t src, dst;
  bc_plan_t   plan;
  bc_job_t    job;
  bc_result_t r;
  off_t       ssize, dsize;
  uint64_t    parts;

  if (sfd < 0 || dfd < 0) {
    printf("boardtest: could not open %s or %s\n", card, emmc);
    return 1;
  }
  ssize = lseek(sfd, 0, SEEK_END);
  dsize = lseek(dfd, 0, SEEK_END);
  src = device(&sd, sfd, (uint64_t)ssize / SS);
  dst = device(&dd, dfd, (uint64_t)dsize / SS);
  r = run(&src, &dst, &job, &plan);
  parts = plan.end - plan.boot_end;
  printf("boardtest: ADFS: %s; %llu of %llu sectors of the partitions left out; %llu sectors "
         "counted\n", job.note, (unsigned long long)job.skipped, (unsigned long long)parts,
         (unsigned long long)job.total);
  check(r == BC_OK, "an ADFS G card copies");
  check(job.adfs_count == 1 && strstr(job.note, "partition 3 ADFS") != NULL,
        "its map is read and its free space left out");
  check(job.skipped > parts / 2u, "most of a nearly empty disc is left out");
  check(job.done == job.total &&
        job.total == plan.boot_end + BC_GPT_BACKUP + 2u * (parts - job.skipped) +
                     2u * plan.boot_end, "the progress counts only what is copied and checked");
  check(same(sfd, dfd, 0, plan.part[2].start), "the table, U-Boot and the FAT partitions copied whole");
  check(same(sfd, dfd, job.adfs[0].map_sector, job.adfs[0].map_sector + job.adfs[0].map_sectors),
        "the map copied");

  /* The source's map changed while copying: refused, nothing booted. */
  {
    int keep = open(card, O_RDWR);
    off_t at;
    uint8_t b;
    dd.map_fd = keep;
    dd.map_changed = false;
    r = run(&src, &dst, &job, &plan);
    check(dd.map_changed, "the source's map was changed while copying");
    check(r == BC_SOURCE_CHANGED && job.phase == BC_PHASE_FAILED && job.cleared,
          "a map that changed during the copy fails it, before the boot loader is written");
    check(all(dfd, 0, plan.boot_end, 0), "and leaves no table or boot loader");
    /* Put the source's byte back. */
    at = (off_t)(job.adfs[0].map_sector * SS + 100u);
    if (pread(keep, &b, 1, at) == 1) {
      b ^= 0xFF;
      if (pwrite(keep, &b, 1, at) != 1)
        check(false, "the source's map put back");
    }
    dd.map_fd = -1;
    close(keep);
  }
  /* And once more, cleanly, for checkg to look at. */
  r = run(&src, &dst, &job, &plan);
  check(r == BC_OK, "copied again once the map stays put");
  close(sfd);
  close(dfd);
  printf("boardtest: ADFS: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

/* bootdisk= in a boot arguments file (c.bootargs). */
static void bootargs_cases(void)
{
  char out[512];

  bootargs_set("console=serial0 quiet\n", BOOTARGS_LINE, NULL, "bootdisk", "1234ABCD", out,
               sizeof out);
  check(strcmp(out, "console=serial0 quiet bootdisk=1234ABCD\n") == 0,
        "bootdisk= added to a one-line cmdline.txt, its newline kept");
  bootargs_set("a bootdisk=00000001 b", BOOTARGS_LINE, NULL, "bootdisk", "1234ABCD", out,
               sizeof out);
  check(strcmp(out, "a b bootdisk=1234ABCD") == 0, "an old bootdisk= replaced, not doubled");
  bootargs_set("a bootdisk=00000001 b\n", BOOTARGS_LINE, NULL, "bootdisk", NULL, out,
               sizeof out);
  check(strcmp(out, "a b\n") == 0, "bootdisk= taken out");
  bootargs_set("x=1\nrbootargs=emmcro\ny=2\n", BOOTARGS_KEY, "rbootargs", "bootdisk",
               "DEADBEEF", out, sizeof out);
  check(strcmp(out, "x=1\nrbootargs=emmcro bootdisk=DEADBEEF\ny=2\n") == 0,
        "bootdisk= added to riscos.txt's rbootargs= line, other lines kept");
  bootargs_set("x=1\n", BOOTARGS_KEY, "rbootargs", "bootdisk", "DEADBEEF", out, sizeof out);
  check(strcmp(out, "x=1\nrbootargs=bootdisk=DEADBEEF\n") == 0,
        "an rbootargs= line added where there is none");
  check(bootargs_set("abc", BOOTARGS_LINE, NULL, "bootdisk", "DEADBEEF", out, 8) == 0,
        "too small a buffer refused");
}

int main(int argc, char **argv)
{
  bootargs_cases();
  int         sfd, dfd;
  file_dev_t  sd, dd;
  bc_device_t src, dst;
  bc_plan_t   plan;
  bc_job_t    job;
  bc_result_t r;
  char        detail[160];

  if (argc == 4 && strcmp(argv[1], "--adfs") == 0)
    return adfs_case(argv[2], argv[3]);
  /* 1: the plan, and the copy. */
  sfd = make_source(false, true);
  dfd = make_target(DST_SIZE);
  if (sfd < 0 || dfd < 0) {
    printf("boardtest: could not make the images in work/\n");
    return 1;
  }
  src = device(&sd, sfd, SRC_SIZE);
  dst = device(&dd, dfd, DST_SIZE);
  r = run(&src, &dst, &job, &plan);
  check(r == BC_OK, "a card made as mkcard makes it copies");
  check(plan.count == 3 && plan.boot_end == P1 && plan.end == END && plan.loader,
        "the plan: three partitions, U-Boot before the first, the end of the third, a loader");
  check(plan.part[0].type == 0x0C && plan.part[0].bootable && plan.part[1].type == 0x0E &&
        plan.part[2].type == 0xDA && plan.part[2].sectors == P3_SIZE,
        "the partitions' types, sizes and the bootable flag as the table has them");
  check(job.phase == BC_PHASE_DONE && job.done == job.total && job.total > 2u * END,
        "the job ends done, every sector counted once for each step");
  check(same(sfd, dfd, 0, END), "the target holds the source's sectors 0 to the last partition's end");
  check(all(dfd, END, DST_SIZE - BC_GPT_BACKUP, 0xA5), "nothing after the last partition is written");
  check(all(dfd, DST_SIZE - BC_GPT_BACKUP, DST_SIZE, 0), "the old GPT's backup is cleared");
  check(job.skipped == 0 && job.adfs_count == 0 &&
        strstr(job.note, "partition 3 copied whole (no boot block") != NULL,
        "a type &DA partition that is not ADFS is copied whole, and the note says why");

  /* 2: refusals. */
  dst.sectors = END - 1u;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_TOO_SMALL,
        "a target a sector too small is refused");
  dst.sectors = END;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_OK,
        "a target exactly big enough is not");
  dst.sectors = DST_SIZE;
  dst.sector_size = 4096;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_SECTOR_SIZES,
        "devices with different sector sizes are refused");
  dst.sector_size = SS;
  src.sectors = END - 10u;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_BEYOND_SOURCE,
        "a table whose partitions run past the source's end is refused");
  src.sectors = SRC_SIZE;
  close(sfd);
  sfd = make_source(true, true);
  sd.fd = sfd;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_GPT,
        "a GPT (protective MBR) is refused");
  close(sfd);
  sfd = make_source(false, false);
  sd.fd = sfd;
  check(bc_plan(&src, &dst, BC_LOADER_SECTOR, scratch, &plan, detail, sizeof detail) == BC_NO_TABLE,
        "a sector 0 without the &55AA signature is refused");
  close(sfd);
  sfd = make_source(false, true);
  sd.fd = sfd;

  /* 2a: a board whose firmware is files (loader_at 0, a Raspberry Pi):
   * no loader sector needed, the first partition may start anywhere. */
  check(bc_plan(&src, &dst, 0, scratch, &plan, detail, sizeof detail) == BC_OK && plan.loader,
        "loader_at 0 (firmware in a partition) is planned, the loader counted as there");
  check(bc_plan(&src, &dst, P1, scratch, &plan, detail, sizeof detail) == BC_NO_ROOM_FOR_LOADER,
        "a loader place at or past the first partition is refused");

  /* 2b: the target given a new disk signature (bootdisk=). */
  run_signature = 0x1234ABCDu;
  check(run(&src, &dst, &job, &plan) == BC_OK, "a copy with a new disk signature works");
  {
    uint8_t a[SS], b[SS];
    check(pread(sfd, a, SS, 0) == SS && pread(dfd, b, SS, 0) == SS && b[440] == 0xCD &&
          b[441] == 0xAB && b[442] == 0x34 && b[443] == 0x12 && memcmp(a, b, 440) == 0 &&
          memcmp(a + 444, b + 444, SS - 444) == 0,
          "the target's sector 0 is the source's with the new signature at 440");
    check(same(sfd, dfd, 1, END), "and every other sector is the source's");
  }
  run_signature = 0;

  /* 3: a stop while copying: no table and no boot loader left. */
  close(dfd);
  dfd = make_target(DST_SIZE);
  dd.fd = dfd;
  dd.writes = 0;
  dd.stop_after = 30;                    /* the clearing is 16 writes, then 2 for the backup */
  r = run(&src, &dst, &job, &plan);
  check(r == BC_STOPPED && job.phase == BC_PHASE_STOPPED, "a stop asked for while copying stops it");
  check(job.done < job.total, "a stopped job has not done everything");
  check(all(dfd, 0, P1, 0), "a stopped copy leaves no table and no boot loader on the target");
  check(job.cleared, "and says so");
  dd.stop_after = 0;

  /* 4: a target that does not keep what it is given. */
  close(dfd);
  dfd = make_target(DST_SIZE);
  dd.fd = dfd;
  dd.writes = 0;
  dd.corrupt_at = P2 + 9u;
  r = run(&src, &dst, &job, &plan);
  check(r == BC_MISMATCH && job.phase == BC_PHASE_FAILED, "a sector that reads back wrong fails");
  check(job.at == P2 + 9u, "and the failure names that sector");
  check(all(dfd, 0, P1, 0), "a failed check never writes the table or the boot loader");
  dd.corrupt_at = 0;

  /* The same in the boot loader, which is written after the check. */
  close(dfd);
  dfd = make_target(DST_SIZE);
  dd.fd = dfd;
  dd.writes = 0;
  dd.corrupt_at = 16384u + 3u;
  r = run(&src, &dst, &job, &plan);
  check(r == BC_MISMATCH && job.at == 16384u + 3u, "a bad sector in u-boot.itb's area is found");
  check(job.last_phase == BC_PHASE_CHECKING_LOADER && job.cleared,
        "it was found in the boot loader's check, and the boot loader cleared again");
  check(all(dfd, 0, 16384u + 3u, 0) && all(dfd, 16384u + 4u, P1, 0),
        "so the target is left with no table and no boot loader (but the sector that spoils)");
  check(same(sfd, dfd, P1, END), "and its partitions as copied");
  dd.corrupt_at = 0;

  /* 5: a write that fails. */
  close(dfd);
  dfd = make_target(DST_SIZE);
  dd.fd = dfd;
  dd.writes = 0;
  dd.fail_after = 25;
  r = run(&src, &dst, &job, &plan);
  check(r == BC_WRITE_FAILED && strcmp(job.detail, "the card said no") == 0,
        "a failed write ends the job with the device's own words");
  dd.fail_after = 0;

  /* 6: the source changed after it was copied (the running system writes
   * its HardDisc): the target is checked against what was written. */
  close(dfd);
  dfd = make_target(DST_SIZE);
  dd.fd = dfd;
  dd.writes = 0;
  {
    int keep = open(SRC, O_RDWR);
    dd.mutate_fd = keep;                 /* on the target's first read back */
    dd.mutated = false;
    r = run(&src, &dst, &job, &plan);
    check(dd.mutated, "the source was changed during the check");
    check(r == BC_OK, "a source changed after its sectors were copied does not fail the check");
    dd.mutate_fd = -1;
    close(keep);
  }

  close(sfd);
  close(dfd);
  unlink(SRC);
  unlink(DST);
  printf("boardtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
