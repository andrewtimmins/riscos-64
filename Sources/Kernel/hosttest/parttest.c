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


/* parttest: a partition table and a format are on the drive when the
 * kernel says they are done (13/12/2026: the GPT the Discs page had
 * written to the Pi 5's NVMe drive was gone after its power was cut, and
 * a new ext partition kept the "Microsoft basic data" type).
 *
 *   c.parttable  written through a model of a drive whose writes sit in a
 *                volatile cache until a flush; the power cut the moment
 *                parttable_write returns; the table read back from what
 *                the medium holds
 *   h.parttypes  the type each format wants, MBR and GPT
 *   c.formatdone the steps after a format, in order: the type, the
 *                medium, the mount */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formatdone.h"
#include "parttable.h"
#include "parttypes.h"

static int failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("parttest: FAILED: %s\n", what);
  }
}

/* --- a drive with a volatile write cache --------------------------------- */

#define SECTORS 262144u                  /* 128 MB of 512-byte sectors */
#define SS      512u

typedef struct {
  uint8_t *medium;                       /* what survives the power going */
  uint8_t *cache;                        /* what a read sees */
  uint8_t *dirty;                        /* a sector written and not flushed */
  unsigned flushes;
  bool     flush_fails;
} drive_t;

static bool d_read(void *arg, uint64_t sector, uint32_t count, void *to)
{
  drive_t *d = arg;

  if (sector + count > SECTORS)
    return false;
  memcpy(to, d->cache + sector * SS, (size_t)count * SS);
  return true;
}

static bool d_write(void *arg, uint64_t sector, uint32_t count, const void *from)
{
  drive_t *d = arg;

  if (sector + count > SECTORS)
    return false;
  memcpy(d->cache + sector * SS, from, (size_t)count * SS);
  memset(d->dirty + sector, 1, count);
  return true;
}

static bool d_random(void *arg, void *to, size_t length)
{
  (void)arg;
  for (size_t i = 0; i < length; i++)
    ((uint8_t *)to)[i] = (uint8_t)rand();
  return true;
}

static bool d_sync(void *arg)
{
  drive_t *d = arg;

  d->flushes++;
  if (d->flush_fails)
    return false;
  for (uint64_t s = 0; s < SECTORS; s++)
    if (d->dirty[s]) {
      memcpy(d->medium + s * SS, d->cache + s * SS, SS);
      d->dirty[s] = 0;
    }
  return true;
}

/* The power cut: the cache is what the medium holds again. */
static void power_cut(drive_t *d)
{
  memcpy(d->cache, d->medium, (size_t)SECTORS * SS);
  memset(d->dirty, 0, SECTORS);
}

static void drive_new(drive_t *d)
{
  d->medium = calloc(SECTORS, SS);
  d->cache = calloc(SECTORS, SS);
  d->dirty = calloc(SECTORS, 1);
  d->flushes = 0;
  d->flush_fails = false;
  if (d->medium == NULL || d->cache == NULL || d->dirty == NULL) {
    printf("parttest: no memory\n");
    exit(1);
  }
}

static void drive_free(drive_t *d)
{
  free(d->medium);
  free(d->cache);
  free(d->dirty);
}

static pt_io_t io_of(drive_t *d, bool with_sync)
{
  pt_io_t io;

  io.arg = d;
  io.sectors = SECTORS;
  io.sector_size = SS;
  io.read = d_read;
  io.write = d_write;
  io.random = d_random;
  io.sync = with_sync ? d_sync : NULL;
  return io;
}

/* One partition of 64 MB at 1 MB, of the type ext wants. */
static void ext_table(vfs_partition_table_t *t, uint32_t scheme)
{
  const parttype_t *pt;

  memset(t, 0, sizeof *t);
  t->scheme = scheme;
  t->count = 1;
  t->part[0].start = 2048;
  t->part[0].sectors = 131072;
  (void)parttype_for("ExtFS", 0, &pt);
  if (scheme == VFS_TABLE_GPT) {
    memcpy(t->part[0].type_guid, pt->gpt, 16);
    snprintf(t->part[0].name, sizeof t->part[0].name, "Disc1");
  } else {
    t->part[0].mbr_type = pt->mbr;
  }
}

static void test_table_survives(uint32_t scheme, const char *name)
{
  static vfs_partition_table_t t, back;
  static uint8_t               scratch[PARTTABLE_SCRATCH];
  drive_t                      d;
  pt_io_t                      io;
  const char                  *why;
  char                         what[160];
  static const uint8_t         linux_fs[16] = PARTTYPE_GPT_LINUX_FS;

  drive_new(&d);
  io = io_of(&d, true);
  ext_table(&t, scheme);
  why = parttable_write(&io, &t, scratch);
  snprintf(what, sizeof what, "%s: the table is written (%s)", name, why != NULL ? why : "done");
  check(why == NULL, what);
  snprintf(what, sizeof what, "%s: the drive's cache was flushed before it said done", name);
  check(d.flushes == 1, what);
  power_cut(&d);
  memset(&back, 0, sizeof back);
  snprintf(what, sizeof what, "%s: after the power was cut at once, the table is read back", name);
  check(parttable_read(&io, &back, scratch) && back.scheme == scheme && back.count == 1, what);
  snprintf(what, sizeof what, "%s: with its partition where it was", name);
  check(back.part[0].start == 2048 && back.part[0].sectors == 131072, what);
  snprintf(what, sizeof what, "%s: and the type ext wants", name);
  check(scheme == VFS_TABLE_GPT ? memcmp(back.part[0].type_guid, linux_fs, 16) == 0
                                : back.part[0].mbr_type == 0x83u, what);
  drive_free(&d);

  /* The model would have caught the fault: a writer that never flushes
   * leaves nothing on the medium. */
  drive_new(&d);
  io = io_of(&d, false);
  ext_table(&t, scheme);
  (void)parttable_write(&io, &t, scratch);
  power_cut(&d);
  memset(&back, 0, sizeof back);
  snprintf(what, sizeof what, "%s: (the model: unflushed, a power cut loses the table)", name);
  check(!parttable_read(&io, &back, scratch) || back.count == 0, what);
  drive_free(&d);

  /* A drive that will not confirm its flush: not "done". */
  drive_new(&d);
  io = io_of(&d, true);
  d.flush_fails = true;
  ext_table(&t, scheme);
  why = parttable_write(&io, &t, scratch);
  snprintf(what, sizeof what, "%s: a flush that fails is an error, never done", name);
  check(why != NULL, what);
  drive_free(&d);
}

/* --- attributes (*DriveAttributes, the Discs page's Edit partition) -------- */

static void test_attributes(void)
{
  static vfs_partition_table_t t, back;
  static uint8_t               scratch[PARTTABLE_SCRATCH];
  static const uint8_t         basic[16] = PARTTYPE_GPT_BASIC_DATA;
  drive_t                      d;
  pt_io_t                      io;
  uint64_t                     want;
  const char                  *why;
  char                         line[200];

  /* GPT: the three UEFI bits and Microsoft's three on basic data, set
   * by name, a type-specific bit by number, and one cleared again. */
  drive_new(&d);
  io = io_of(&d, true);
  ext_table(&t, VFS_TABLE_GPT);
  memcpy(t.part[0].type_guid, basic, 16);
  t.count = 2;
  t.part[1] = t.part[0];
  t.part[1].start = 133120;
  t.part[1].sectors = 2048;
  memcpy(t.part[1].type_guid, (const uint8_t[16])PARTTYPE_GPT_LINUX_FS, 16);
  check(parttable_attribute(&t.part[0], VFS_TABLE_GPT, "Bootable", 8) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+required", 9) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+NoBlockIO", 10) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+ReadOnly", 9) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+Hidden", 7) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+NoDriveLetter", 14) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "+Bit50", 6) == NULL &&
        parttable_attribute(&t.part[0], VFS_TABLE_GPT, "-NoBlockIO", 10) == NULL,
        "attributes: every name is taken on basic data");
  want = 1ull << 0 | 1ull << 2 | 1ull << 50 | 1ull << 60 | 1ull << 62 | 1ull << 63;
  snprintf(line, sizeof line, "attributes: they make &%016llX (got &%016llX)",
           (unsigned long long)want, (unsigned long long)t.part[0].attributes);
  check(t.part[0].attributes == want, line);
  check(parttable_attribute(&t.part[1], VFS_TABLE_GPT, "+Hidden", 7) != NULL,
        "attributes: Hidden is refused on a type that is not basic data");
  check(parttable_attribute(&t.part[1], VFS_TABLE_GPT, "+Bit62", 6) == NULL &&
        t.part[1].attributes == 1ull << 62,
        "attributes: its bit 62 is still set by number");
  check(parttable_attribute(&t.part[1], VFS_TABLE_GPT, "+Bit64", 6) != NULL &&
        parttable_attribute(&t.part[1], VFS_TABLE_GPT, "+Nonsense", 9) != NULL,
        "attributes: Bit64 and an unknown name are refused");
  check(parttable_attribute_name(&t.part[0], 62) != NULL &&
        parttable_attribute_name(&t.part[1], 62) == NULL,
        "attributes: bit 62 is named on basic data only");
  why = parttable_write(&io, &t, scratch);
  check(why == NULL, "attributes: the GPT table is written");
  power_cut(&d);
  memset(&back, 0, sizeof back);
  check(parttable_read(&io, &back, scratch) && back.scheme == VFS_TABLE_GPT && back.count == 2,
        "attributes: the GPT table is read back");
  snprintf(line, sizeof line, "attributes: GPT's 64 bits round trip (&%016llX, &%016llX)",
           (unsigned long long)back.part[0].attributes,
           (unsigned long long)back.part[1].attributes);
  check(back.part[0].attributes == want && back.part[1].attributes == 1ull << 62, line);
  check(memcmp(back.part[0].unique_guid, t.part[0].unique_guid, 16) == 0,
        "attributes: the partition's own GUID is kept");
  drive_free(&d);

  /* MBR: Bootable is the active flag, and nothing else is taken. */
  drive_new(&d);
  io = io_of(&d, true);
  ext_table(&t, VFS_TABLE_MBR);
  check(parttable_attribute(&t.part[0], VFS_TABLE_MBR, "+Hidden", 7) != NULL,
        "attributes: MBR refuses Hidden");
  check(parttable_attribute(&t.part[0], VFS_TABLE_MBR, "+Bootable", 9) == NULL &&
        (t.part[0].flags & VFS_PART_BOOTABLE) != 0,
        "attributes: MBR Bootable sets the active flag");
  check(parttable_write(&io, &t, scratch) == NULL, "attributes: the MBR table is written");
  check(d.medium[446] == 0x80, "attributes: entry 1's status byte is &80 on the disc");
  memset(&back, 0, sizeof back);
  check(parttable_read(&io, &back, scratch) && (back.part[0].flags & VFS_PART_BOOTABLE) != 0,
        "attributes: and it reads back bootable");
  check(parttable_attribute(&back.part[0], VFS_TABLE_MBR, "-Bootable", 9) == NULL &&
        parttable_write(&io, &back, scratch) == NULL && d.medium[446] == 0x00,
        "attributes: -Bootable clears it on the disc");
  drive_free(&d);
}

/* --- VFS_DeviceDescribe's record, versions 1 and 2 --------------------------- */

/* Version 1 as it was published (KernelLib h.vfs before 17/12/2026, and
 * the copies in Configure's c.discmgr and c.boardsetup). */
typedef struct {
  uint32_t version;
  int32_t  type;
  char     name[16];
  char     parent[48];
  char     kind[12];
  uint64_t sectors;
  uint32_t sector_size;
  uint32_t flags;
  block_description_t desc;
  uint32_t partition;
  uint32_t scheme;
  uint64_t start;
  uint32_t mbr_type;
  uint32_t reserved;
  uint8_t  type_guid[16], unique_guid[16];
  uint8_t  disk_guid[16];
  uint32_t disk_signature;
  uint32_t reserved2;
} node_v1_t;

static void test_node_versions(void)
{
  char line[160];

  snprintf(line, sizeof line, "node: version 1 is the first %zu bytes of version 2 (%zu)",
           sizeof (node_v1_t), (size_t)VFS_DEVICE_NODE_V1_SIZE);
  check(sizeof (node_v1_t) == VFS_DEVICE_NODE_V1_SIZE, line);
  check(offsetof(node_v1_t, disk_signature) == offsetof(vfs_device_node_t, disk_signature) &&
        offsetof(node_v1_t, desc) == offsetof(vfs_device_node_t, desc) &&
        offsetof(node_v1_t, start) == offsetof(vfs_device_node_t, start),
        "node: version 1's fields are where they were");
  check(sizeof (vfs_device_node_t) == VFS_DEVICE_NODE_V1_SIZE + 8 + 72,
        "node: version 2 adds the attributes and the 72-byte name");
}

/* --- h.parttypes ------------------------------------------------------------ */

static void test_types(void)
{
  const parttype_t *t;

  check(parttype_for("ExtFS", 0, &t) && t->mbr == 0x83u && t->has_gpt &&
            parttype_gpt_first(t->gpt) == 0x0FC63DAFu,
        "ext: MBR &83, GPT Linux filesystem 0FC63DAF-8483-4772-8E79-3D69D8477DE4");
  check(t->gpt[4] == 0x83 && t->gpt[5] == 0x84 && t->gpt[6] == 0x72 && t->gpt[7] == 0x47 &&
            t->gpt[8] == 0x8E && t->gpt[15] == 0xE4,
        "ext: the GUID's middle fields as the disc holds them");
  check(parttype_for("FatFS", 0, &t) && t->mbr == 0x0Cu && parttype_gpt_first(t->gpt) == 0xEBD0A0A2u,
        "FAT32: MBR &0C, GPT Microsoft basic data");
  check(parttype_for("FatFS", 1, &t) && t->mbr == 0x07u && parttype_gpt_first(t->gpt) == 0xEBD0A0A2u,
        "exFAT: MBR &07, GPT Microsoft basic data");
  check(parttype_for("fatfs", 0, &t) && t->mbr == 0x0Cu, "the filing system's name in any case");
  check(parttype_for("NTFS", 0, &t) && t->mbr == 0x07u && parttype_gpt_first(t->gpt) == 0xEBD0A0A2u,
        "NTFS: MBR &07, GPT Microsoft basic data");
  check(parttype_for("Btrfs", 0, &t) && t->mbr == 0x83u && parttype_gpt_first(t->gpt) == 0x0FC63DAFu,
        "Btrfs: Linux filesystem");
  check(parttype_for("UFS", 0, &t) && t->mbr == 0xA5u && parttype_gpt_first(t->gpt) == 0x516E7CB6u,
        "UFS: MBR &A5, GPT FreeBSD UFS 516E7CB6-6ECF-11D6-8FF8-00022D09712B");
  check(parttype_for("ADFS", 0, &t) && t->mbr == 0xDAu && t->has_gpt &&
          parttype_gpt_first(t->gpt) == 0x2A9E86E3u,
        "ADFS G: MBR &DA, GPT RiscOS-64's 2A9E86E3-ED42-49B5-864A-19D23FD87C8A");
  check(!parttype_for("RAM", 0, &t) && t == NULL, "a filing system with no table type: none");
  check(parttype_matches("FatFS", 0, 0x06, NULL), "FAT16's &06 is left as FAT's");
  check(!parttype_matches("FatFS", 1, 0x0C, NULL), "exFAT on &0C is not exFAT's");
  {
    static const uint8_t basic[16] = PARTTYPE_GPT_BASIC_DATA;
    check(!parttype_matches("ExtFS", 0, 0, basic), "ext on basic data is not ext's");
  }
}

/* --- c.formatdone ------------------------------------------------------------ */

typedef struct {
  char    log[8][16];
  unsigned n;
  uint8_t mbr;
  uint8_t gpt[16];
  bool    sync_ok, mounted;
} model_t;

static void m_note(model_t *m, const char *what)
{
  if (m->n < 8)
    snprintf(m->log[m->n++], sizeof m->log[0], "%s", what);
}

static bool m_set_mbr(void *arg, uint8_t type)
{
  model_t *m = arg;
  m->mbr = type;
  m_note(m, "mbr");
  return true;
}

static bool m_set_gpt(void *arg, const uint8_t gpt[16])
{
  model_t *m = arg;
  memcpy(m->gpt, gpt, 16);
  m_note(m, "gpt");
  return true;
}

static bool m_sync(void *arg)
{
  model_t *m = arg;
  m_note(m, "sync");
  return m->sync_ok;
}

static bool m_mounted(void *arg)
{
  model_t *m = arg;
  m_note(m, "mounted");
  return m->mounted;
}

static formatdone_t run(model_t *m, uint32_t partition, uint32_t type, const char *fs, int variant)
{
  formatdone_io_t io = { m, partition, type, m_set_mbr, m_set_gpt, m_sync, m_mounted, NULL };

  return formatdone_run(&io, fs, variant);
}

static void test_after_format(void)
{
  model_t m;

  /* The 13/12/2026 case: a GPT partition of basic data formatted as ext. */
  memset(&m, 0, sizeof m);
  m.sync_ok = m.mounted = true;
  check(run(&m, 1, 0xEBD0A0A2u, "ExtFS", 0) == FORMATDONE_OK, "ext on basic data: done");
  check(m.n == 3 && strcmp(m.log[0], "gpt") == 0 && strcmp(m.log[1], "sync") == 0 &&
            strcmp(m.log[2], "mounted") == 0,
        "the type changed, then made sure of on the medium, then the mount looked for");
  check(parttype_gpt_first(m.gpt) == 0x0FC63DAFu, "and the type is Linux filesystem");

  memset(&m, 0, sizeof m);
  m.sync_ok = m.mounted = true;
  check(run(&m, 1, 0x0Cu, "FatFS", 1) == FORMATDONE_OK && m.mbr == 0x07u &&
            strcmp(m.log[0], "mbr") == 0,
        "exFAT on an MBR partition of &0C: made &07");

  memset(&m, 0, sizeof m);
  m.sync_ok = m.mounted = true;
  check(run(&m, 1, 0x0FC63DAFu, "ExtFS", 0) == FORMATDONE_OK && m.n == 2 &&
            strcmp(m.log[0], "sync") == 0,
        "a type already right is left alone");

  memset(&m, 0, sizeof m);
  m.sync_ok = m.mounted = true;
  check(run(&m, 0, 0, "ExtFS", 0) == FORMATDONE_OK && m.n == 2, "a whole device: no table to change");

  memset(&m, 0, sizeof m);
  m.sync_ok = true;
  check(run(&m, 1, 0x83u, "ExtFS", 0) == FORMATDONE_NOT_MOUNTED,
        "a new disc that did not mount: the format failed, never done");

  memset(&m, 0, sizeof m);
  m.mounted = true;
  check(run(&m, 1, 0x83u, "ExtFS", 0) == FORMATDONE_NOT_SURE,
        "a flush the drive did not confirm: not done");
}

int main(void)
{
  test_table_survives(VFS_TABLE_GPT, "GPT");
  test_table_survives(VFS_TABLE_MBR, "MBR");
  test_attributes();
  test_node_versions();
  test_types();
  test_after_format();
  printf("parttest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
