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

/* kbtest: the Board page's keyboard firmware plain C (c.kbfiles) here:
 * SHA-256 against FIPS 180-4's examples, every state and step waiting to
 * what the page does next, and, given a directory of the vendor's files
 * (a clone of pinebook-pro-keyboard-updater at KB_COMMIT), that each one's
 * size and SHA-256 are the pinned ones. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kbfiles.h"
#include "kbflash.h"

static int failed;

static void check(int ok, const char *what)
{
  if (!ok) {
    printf("kbtest: FAILED: %s\n", what);
    failed++;
  }
}

int main(int argc, char *argv[])
{
  char hex[65];
  static const struct { int state, pending; kb_next_t next; int op; } plan[] = {
    { KBFLASH_NONE,     KBFLASH_PENDING_NONE,  KB_NOTHING,        0 },
    { KBFLASH_NONE,     KBFLASH_PENDING_STEP2, KB_NOTHING,        0 },
    { KBFLASH_KEYBOARD, KBFLASH_PENDING_NONE,  KB_START,          KBFLASH_OP_STEP1 },
    { KBFLASH_KEYBOARD, KBFLASH_PENDING_STEP1, KB_STALE,          0 },
    { KBFLASH_KEYBOARD, KBFLASH_PENDING_STEP2, KB_STALE,          0 },
    { KBFLASH_KEYBOARD, KBFLASH_PENDING_KB,    KB_STALE,          0 },
    { KBFLASH_UPDATER,  KBFLASH_PENDING_NONE,  KB_STEP2,          KBFLASH_OP_STEP2 },
    { KBFLASH_UPDATER,  KBFLASH_PENDING_STEP1, KB_STEP2,          KBFLASH_OP_STEP2 },
    { KBFLASH_UPDATER,  KBFLASH_PENDING_STEP2, KB_STEP2,          KBFLASH_OP_STEP2 },
    { KBFLASH_UPDATER,  KBFLASH_PENDING_KB,    KB_REDO_KEYBOARD,  KBFLASH_OP_KEYBOARD },
    { KBFLASH_LOADER,   KBFLASH_PENDING_NONE,  KB_LOADER_UNKNOWN, KBFLASH_OP_STEP1 },
    { KBFLASH_LOADER,   KBFLASH_PENDING_STEP1, KB_REDO_STEP1,     KBFLASH_OP_STEP1 },
    { KBFLASH_LOADER,   KBFLASH_PENDING_STEP2, KB_LOADER_UNKNOWN, KBFLASH_OP_STEP1 },
    { KBFLASH_LOADER,   KBFLASH_PENDING_KB,    KB_REDO_KEYBOARD,  KBFLASH_OP_KEYBOARD },
  };
  static char million[1000000];

  sha256_hex((const uint8_t *)"abc", 3, hex);
  check(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "abc");
  sha256_hex((const uint8_t *)"", 0, hex);
  check(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "empty");
  sha256_hex((const uint8_t *)"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, hex);
  check(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "56 bytes");
  memset(million, 'a', sizeof million);
  sha256_hex((const uint8_t *)million, sizeof million, hex);
  check(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0, "a million");
  for (size_t i = 0; i < sizeof plan / sizeof plan[0]; i++) {
    char what[64];
    snprintf(what, sizeof what, "state %d pending %d", plan[i].state, plan[i].pending);
    check(kb_next(plan[i].state, plan[i].pending) == plan[i].next, what);
    check(kb_next_op(kb_next(plan[i].state, plan[i].pending)) == plan[i].op, what);
  }
  if (argc > 1)
    for (int k = 0; k < KB_FILES; k++) {
      char  name[512];
      FILE *f;
      long  n;
      unsigned char *d;
      snprintf(name, sizeof name, "%s/%s", argv[1], kb_files[k].leaf);
      if ((f = fopen(name, "rb")) == NULL) {
        check(0, name);
        continue;
      }
      fseek(f, 0, SEEK_END);
      n = ftell(f);
      rewind(f);
      d = malloc((size_t)n);
      check(d != NULL && fread(d, 1, (size_t)n, f) == (size_t)n, name);
      fclose(f);
      check((size_t)n == kb_files[k].size, name);
      sha256_hex(d, (size_t)n, hex);
      check(strcmp(hex, kb_files[k].sha256) == 0, name);
      free(d);
    }
  printf("kbtest: %s\n", failed == 0 ? "all good" : "FAILED");
  return failed != 0;
}
