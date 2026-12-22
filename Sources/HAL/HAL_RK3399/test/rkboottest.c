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

/* rkboottest: RKBoot's logic on the host (Doc.Plans.PinebookBoot 6):
 * what to boot (TryBoot, the power button), riscos.txt's rbootargs, the
 * DRAM size from TPL's words, the device tree it writes read back by the
 * HAL's own parser (c.fdt), SPL's /chosen read, and the FAT reader on a
 * real FAT32 image made by mkfs.vfat and mtools (work/fat.img, made by
 * the GNUmakefile: a fragmented Image, a long-named Image.try, CMOS,
 * riscos.txt with CR LF). */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "rkboot.h"

static int failures;

#define CHECK(c)                                                                \
  do {                                                                          \
    if (!(c)) {                                                                 \
      printf("rkboottest: FAILED line %d: %s\n", __LINE__, #c);                 \
      failures++;                                                               \
    }                                                                           \
  } while (0)

static bool str_is(const char *a, const char *b)
{
  return a != NULL && b != NULL && strcmp(a, b) == 0;
}

static void test_choose(void)
{
  choice_t c;

  /* Started from the FIT (SPL and BL31). */
  choose(0, false, true, &c);
  CHECK(!c.tryboot && !c.uboot_first && !c.unfinished);
  CHECK(str_is(c.order[0], "Image") && str_is(c.order[1], "ImageOld") && c.order[2] == NULL);
  choose(TRYBOOT_WORD, false, true, &c);
  CHECK(c.tryboot && !c.uboot_first);
  CHECK(str_is(c.order[0], "Image.try") && str_is(c.order[1], "Image") &&
        str_is(c.order[2], "ImageOld") && c.order[3] == NULL);
  choose(TRYBOOT_WORD, true, true, &c);     /* the button wins over TryBoot */
  CHECK(c.uboot_first && !c.tryboot && c.order[0] == NULL && c.why != NULL);
  choose(0, true, true, &c);
  CHECK(c.uboot_first && c.order[0] == NULL);
  /* The last RKBoot did not finish (its watchdog restarted the machine):
   * U-Boot proper, so a hang in RKBoot is never a loop. */
  choose(RKBOOT_WORD, false, true, &c);
  CHECK(c.unfinished && c.uboot_first && !c.tryboot && c.order[0] == NULL);
  CHECK(c.why != NULL && strstr(c.why, "did not finish") != NULL);
  choose(0x524B4224u, false, true, &c);    /* "RKB" and a step: stopped in the VOP reset */
  CHECK(c.unfinished && c.uboot_first && c.order[0] == NULL);
  choose(0x12345678u, false, true, &c);    /* any other word: an ordinary boot */
  CHECK(!c.uboot_first && !c.try_flag && !c.unfinished && str_is(c.order[0], "Image"));

  /* Started by today's U-Boot (booti, Image.try by *TryBoot): Image.rkb
   * first, and never U-Boot proper for the word, which is not there. */
  choose(0, false, false, &c);
  CHECK(!c.uboot_first && str_is(c.order[0], "Image.rkb") && str_is(c.order[1], "Image") &&
        str_is(c.order[2], "ImageOld") && c.order[3] == NULL);
  choose(RKBOOT_WORD, false, false, &c);
  CHECK(c.unfinished && !c.uboot_first && str_is(c.order[0], "Image.rkb"));
  choose(TRYBOOT_WORD, false, false, &c);
  CHECK(c.tryboot && str_is(c.order[0], "Image.rkb") && str_is(c.order[1], "Image.try") &&
        c.order[4] == NULL);
}

static void test_rbootargs(void)
{
  char        out[64];
  const char *t1 = "# a comment\r\nrbootargs=cpus=6 jackserial\r\nother=1\r\n";
  const char *t2 = "rbootargs=one\nrbootargs=two three\n";
  const char *t3 = "rbootargsx=no\nfoo=rbootargs=no\n";
  const char *t4 = "rbootargs=abcdefghijklmnopqrstuvwxyz";      /* no newline at the end */

  CHECK(rbootargs(t1, strlen(t1), out, sizeof out) == 17 && strcmp(out, "cpus=6 jackserial") == 0);
  CHECK(rbootargs(t2, strlen(t2), out, sizeof out) == 9 && strcmp(out, "two three") == 0);
  CHECK(rbootargs(t3, strlen(t3), out, sizeof out) == 0 && out[0] == 0);
  CHECK(rbootargs(t4, strlen(t4), out, 8) == 7 && strcmp(out, "abcdefg") == 0);
  CHECK(rbootargs("", 0, out, sizeof out) == 0 && out[0] == 0);
}

/* sys_reg2 for one channel's fields (sdram.h's SYS_REG_* shifts). */
static uint32_t enc(uint32_t ch, uint32_t rank, uint32_t col, uint32_t bk8, uint32_t cs0_row,
                    uint32_t cs1_row, uint32_t bw)
{
  return ((rank - 1u) << (11 + 16 * ch)) | ((col - 9u) << (9 + 16 * ch)) |
         ((bk8 ? 0u : 1u) << (8 + 16 * ch)) | ((cs0_row - 13u) << (6 + 16 * ch)) |
         ((cs1_row - 13u) << (4 + 16 * ch)) | ((bw == 2u ? 0u : bw == 1u ? 1u : 2u) << (2 + 16 * ch));
}

static void test_dram(void)
{
  /* The Pinebook Pro's 4 GB of LPDDR4 (type 7): two channels, each two
   * ranks of 15 rows, 10 columns, 8 banks, 32 bits: 1 GB a rank, 4 GB in
   * all (the same arithmetic as U-Boot's rockchip_sdram_size). */
  uint32_t reg2 = (1u << 12) | (7u << 13) | enc(0, 2, 10, 1, 15, 15, 2) | enc(1, 2, 10, 1, 15, 15, 2);
  CHECK(dram_mb(reg2, 0) == 4096u);
  /* One channel, one rank, 2 GB with row_3_4: 1.5 GB. */
  reg2 = (7u << 13) | enc(0, 1, 10, 1, 16, 16, 2) | (1u << 30);
  CHECK(dram_mb(reg2, 0) == 1536u);
  /* Version 2: cs1 columns from REG3, and the extended row bit. */
  {
    uint32_t r2 = (7u << 13) | enc(0, 2, 10, 1, 15, 15, 2);
    uint32_t r3 = (2u << 28) | (1u << 0);   /* cs1 10 columns */
    CHECK(dram_mb(r2, r3) == 2048u);
  }
}

static void test_fdt(void)
{
  static uint8_t tree[0x4000] __attribute__((aligned(8)));
  board_t        b;
  fdtw_t         d = { "Pine64 Pinebook Pro", "pine64,pinebook-pro",
                       "cpus=6 jackserial tryboot bootdev=mmc1", "RKBoot 0.01",
                       0, 0xF8000000u, 0, 0x200000u };
  uint32_t       n = fdtw_build(&d, tree, sizeof tree);

  CHECK(n > 0 && n < 1024u && (n & 3u) == 0);
  memset(&b, 0, sizeof b);
  CHECK(fdt_read((uint64_t)(uintptr_t)tree, &b));
  CHECK(strcmp(b.model, "Pine64 Pinebook Pro") == 0);
  CHECK(strcmp(b.compatible, "pine64,pinebook-pro") == 0);
  CHECK(strcmp(b.bootargs, "cpus=6 jackserial tryboot bootdev=mmc1") == 0);
  CHECK(strcmp(b.firmware, "RKBoot 0.01") == 0);
  CHECK(b.banks == 1 && b.bank[0].start == 0 && b.bank[0].end == 0xF8000000u);
  CHECK(b.reserved >= 1 && b.reserve[0].start == 0 && b.reserve[0].end == 0x200000u);
  CHECK(fdtw_build(&d, tree, 100) == 0);   /* too small: says so */
  /* SPL's /chosen as fdt_chosen reads it: our own tree has bootargs there. */
  CHECK(str_is(fdt_chosen(tree, "bootargs"), "cpus=6 jackserial tryboot bootdev=mmc1"));
  CHECK(fdt_chosen(tree, "u-boot,spl-boot-device") == NULL);
  CHECK(fdt_chosen(NULL, "bootargs") == NULL);
}

static FILE *disc;

static bool file_read(uint64_t sector, uint32_t count, void *at)
{
  return fseek(disc, (long)(sector * 512u), SEEK_SET) == 0 &&
         fread(at, 512, count, disc) == count;
}

static uint8_t *slurp(const char *name, size_t *len)
{
  FILE    *f = fopen(name, "rb");
  uint8_t *p;
  long     n;

  if (f == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  p = malloc((size_t)n + 1u);
  if (fread(p, 1, (size_t)n, f) != (size_t)n)
    n = 0;
  fclose(f);
  *len = (size_t)n;
  return p;
}

static void test_fat(const char *image, const char *dir)
{
  static uint8_t sector[512];
  static const char *names[] = { "Image", "Image.try", "CMOS", "riscos.txt" };
  fat_t          f;
  fat_file_t     ff;
  const char    *why;

  disc = fopen(image, "rb");
  if (disc == NULL) {
    printf("rkboottest: no %s (mkfs.vfat or mtools missing?): the FAT test is not run\n", image);
    failures++;
    return;
  }
  why = fat_mount(&f, file_read, sector);
  CHECK(why == NULL);
  if (why != NULL) {
    printf("rkboottest: fat_mount: %s\n", why);
    return;
  }
  CHECK(f.fat32 && strcmp(f.label, "PBPBOOT") == 0 && f.start == 2048u);
  for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
    char     path[256];
    size_t   want_len = 0;
    uint8_t *want, *got;
    int64_t  n;

    snprintf(path, sizeof path, "%s/%s", dir, names[i]);
    want = slurp(path, &want_len);
    CHECK(want != NULL);
    CHECK(fat_find(&f, names[i], &ff));
    if (want == NULL || ff.size != want_len) {
      printf("rkboottest: %s: size %u, wanted %zu\n", names[i], (unsigned)ff.size, want_len);
      failures++;
      continue;
    }
    got = calloc(1, want_len + 1024u);
    n = fat_read(&f, &ff, got, (uint32_t)want_len + 1024u);
    CHECK(n == (int64_t)want_len && memcmp(got, want, want_len) == 0);
    /* A max shorter than the file: that much, no more. */
    memset(got, 0xA5, want_len + 1024u);
    n = fat_read(&f, &ff, got, 1000u);
    CHECK(n == (int64_t)(want_len < 1000u ? want_len : 1000u) && memcmp(got, want, (size_t)n) == 0 &&
          (want_len <= 1000u || got[1000] == 0xA5));
    free(got);
    free(want);
  }
  CHECK(fat_find(&f, "image", &ff));             /* case is ignored */
  CHECK(fat_find(&f, "IMAGE.TRY", &ff));
  CHECK(!fat_find(&f, "ImageOld", &ff));         /* not there: false */
  CHECK(!fat_find(&f, "Gone", &ff));             /* deleted */
  fclose(disc);
}

int main(int argc, char **argv)
{
  test_choose();
  test_rbootargs();
  test_dram();
  test_fdt();
  if (argc == 3)
    test_fat(argv[1], argv[2]);
  if (failures != 0) {
    printf("rkboottest: %d FAILED\n", failures);
    return 1;
  }
  printf("rkboottest: choose, rbootargs, dram_mb, the device tree (by c.fdt), FAT32: all passed\n");
  return 0;
}
