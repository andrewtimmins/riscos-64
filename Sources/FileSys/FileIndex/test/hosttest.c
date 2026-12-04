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

/* hosttest.c: the index's format and the search (c.search), on the
 * host (Doc.Plans.FileSearch 7).  A block is built here the way the
 * Indexer builds one, checked, damaged, and searched. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fileindex.h"

static int failures, checks;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

typedef struct {
  unsigned    dir;
  const char *name;
  uint32_t    load, length;
  uint8_t     object;
  const char *words;
} item_t;

static const char *dirs[] = {
  "ADFS::HardDisc.$.Home.andy",
  "ADFS::HardDisc.$.Home.andy.Documents",
  "ADFS::HardDisc.$.Home.andy.Photos",
};

static const item_t items[] = {
  { 0, "Documents", 0, 0, 2, NULL },
  { 0, "Photos", 0, 0, 2, NULL },
  { 1, "Letter", 0xFFFFFF00u, 1200, 1, "dear bank manager overdraft thanks" },
  { 1, "Budget2026", 0xFFFDFE00u, 300, 1, "rent gas electric" },
  { 1, "Notes", 0xFFFFFF00u, 40, 1, "holiday photos of the bank holiday" },
  { 2, "Beach", 0xFFFC8500u, 2000000, 1, NULL },
  { 2, "BankHolidayParty", 0xFFFC8500u, 3000000, 1, NULL },
};

static uint8_t *build(size_t *size_out)
{
  size_t       size = sizeof(fi_header_t), dsize = 0;
  uint8_t     *b, *p;
  fi_header_t *h;

  for (unsigned i = 0; i < 3; i++)
    dsize += 2 + strlen(dirs[i]);
  dsize = (dsize + 3) & ~(size_t)3;
  size += dsize;
  for (unsigned i = 0; i < sizeof items / sizeof items[0]; i++) {
    fi_record_t r;

    r.name_length = (uint8_t)strlen(items[i].name);
    r.words_length = items[i].words != NULL ? (uint32_t)strlen(items[i].words) : 0;
    size += fi_record_size(&r);
  }
  b = aligned_alloc(16, (size + 15) & ~(size_t)15);
  memset(b, 0, size);
  h = (fi_header_t *)b;
  h->magic = FI_MAGIC;
  h->version = FI_VERSION;
  h->dirs = 3;
  h->records = sizeof items / sizeof items[0];
  h->dirs_offset = sizeof *h;
  h->records_offset = (uint32_t)(sizeof *h + dsize);
  h->size = (uint32_t)size;
  p = b + h->dirs_offset;
  for (unsigned i = 0; i < 3; i++) {
    size_t n = strlen(dirs[i]);

    p[0] = (uint8_t)n;
    p[1] = (uint8_t)(n >> 8);
    memcpy(p + 2, dirs[i], n);
    p += 2 + n;
  }
  p = b + h->records_offset;
  for (unsigned i = 0; i < sizeof items / sizeof items[0]; i++) {
    fi_record_t *r = (fi_record_t *)p;

    r->dir = items[i].dir;
    r->load = items[i].load;
    r->length = items[i].length;
    r->object = items[i].object;
    r->name_length = (uint8_t)strlen(items[i].name);
    r->words_length = items[i].words != NULL ? (uint32_t)strlen(items[i].words) : 0;
    memcpy(p + sizeof *r, items[i].name, r->name_length);
    if (r->words_length != 0)
      memcpy(p + sizeof *r + r->name_length, items[i].words, r->words_length);
    p += fi_record_size(r);
  }
  *size_out = size;
  return b;
}

static uint8_t    *block;
static fi_index_t  ix;
static uint8_t     out[8192];

static unsigned search(const char *query, unsigned flags, char names[][128], unsigned max)
{
  char       words[256], in[256], typename[32];
  fi_query_t q;
  uint32_t   found = 0, written = 0;
  size_t     at = 0;

  fi_parse(query, words, sizeof words, in, sizeof in, typename, sizeof typename, &q.type);
  q.words = words;
  q.flags = flags;
  q.in = in[0] != 0 ? in : NULL;
  q.first = 0;
  q.max = max;
  fi_search(&ix, &q, out, sizeof out, &found, &written);
  for (uint32_t i = 0; i < written && names != NULL; i++) {
    const fi_result_t *r = (const fi_result_t *)(out + at);

    snprintf(names[i], 128, "%s", (const char *)(r + 1));
    at += r->size;
  }
  return found;
}

int main(void)
{
  size_t   size;
  uint32_t dir_offset[3];
  char     names[16][128];

  block = build(&size);
  check(fi_check(block, size, dir_offset), "a sound block is accepted");
  ix.block = block;
  ix.header = (const fi_header_t *)block;
  ix.dir_offset = dir_offset;

  check(search("letter", 0, names, 16) == 1 &&
        strcmp(names[0], "ADFS::HardDisc.$.Home.andy.Documents.Letter") == 0,
        "a name, any case, whole name back");
  check(search("bank", 0, names, 16) == 3, "bank: one name and two contents");
  check(strcmp(names[0], "ADFS::HardDisc.$.Home.andy.Photos.BankHolidayParty") == 0,
        "names come before content");
  check(search("bank", FI_NAMES_ONLY, names, 16) == 1, "names only");
  check(search("bank holiday", 0, names, 16) == 2, "every word must match");
  check(search("over", 0, names, 16) == 1, "a content word by its start");
  check(search("over", FI_WHOLE_WORDS, names, 16) == 0, "whole words only");
  check(search("t:c85", 0, names, 16) == 2, "t: a file type in hex");
  check(search("t:fff bank", 0, names, 16) == 2, "t: with words");
  check(search("in:ADFS::HardDisc.$.Home.andy.Photos", 0, names, 16) == 2, "in: a directory");
  check(search("in:adfs::harddisc.$.home.andy.Photo", 0, names, 16) == 0,
        "in: is a whole directory, not a prefix of one");
  check(search("photos", 0, names, 16) == 2, "a directory by name, and content");
  check(search("t:1000", 0, names, 16) == 2, "directories as &1000");
  check(search("   ", 0, names, 16) == 0, "nothing asked, nothing found");
  check(search("bank", 0, names, 1) == 3, "the count is all, though one is written");
  {
    char words[64], in[64], tn[32];
    int32_t type;

    fi_parse("t:JPEG in:$.x hello", words, sizeof words, in, sizeof in, tn, sizeof tn, &type);
    check(type == -2 && strcmp(tn, "JPEG") == 0 && strcmp(in, "$.x") == 0 &&
          strcmp(words, "hello") == 0, "a type by name is left for the caller");
  }
  /* Damage: every truncation and a bad directory number are refused. */
  {
    int refused = 1;

    for (size_t n = 0; n < size; n += 4) {
      uint8_t *copy = aligned_alloc(16, (size + 15) & ~(size_t)15);
      memcpy(copy, block, size);
      ((fi_header_t *)copy)->size = (uint32_t)n;
      if (fi_check(copy, n, dir_offset))
        refused = 0;
      free(copy);
    }
    check(refused, "a short block is refused");
    {
      uint8_t *copy = aligned_alloc(16, (size + 15) & ~(size_t)15);
      fi_record_t *r;

      memcpy(copy, block, size);
      r = (fi_record_t *)(copy + ((fi_header_t *)copy)->records_offset);
      r->dir = 99;
      check(!fi_check(copy, size, dir_offset), "a record's bad directory is refused");
      r->dir = 0;
      r->words_length = 0x7FFFFFFF;
      check(!fi_check(copy, size, dir_offset), "a record running off the end is refused");
      free(copy);
    }
  }
  printf("FileIndex host test: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
