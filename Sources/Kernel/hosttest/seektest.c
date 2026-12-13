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

/* seektest: h.sourceseek, a sized source's seek, against Linux's dma-buf
 * rules (dma_buf_llseek): SEEK_END 0 gives the size, SEEK_SET 0 gives 0,
 * every other whence or offset EINVAL, a source with no size EINVAL. */

#include <stdio.h>

#include "sourceseek.h"

static unsigned failed;

static void check(int ok, const char *what)
{
  if (!ok) {
    printf("seektest: FAILED: %s\n", what);
    failed++;
  }
}

int main(void)
{
  uint64_t at = 99;

  check(source_seek(65536, 0, SOURCE_SEEK_END, &at) && at == 65536, "SEEK_END 0 is the size");
  check(source_seek(65536, 0, SOURCE_SEEK_SET, &at) && at == 0, "SEEK_SET 0 is 0");
  check(!source_seek(65536, 4, SOURCE_SEEK_SET, &at), "SEEK_SET 4 refused");
  check(!source_seek(65536, -4, SOURCE_SEEK_END, &at), "SEEK_END -4 refused");
  check(!source_seek(65536, 0, SOURCE_SEEK_CUR, &at), "SEEK_CUR refused");
  check(!source_seek(65536, 0, 3, &at), "whence 3 refused");
  check(!source_seek(-1, 0, SOURCE_SEEK_END, &at), "no size: refused");
  check(source_seek(0, 0, SOURCE_SEEK_END, &at) && at == 0, "an empty buffer: 0");
  check(source_seek(0x100000000LL, 0, SOURCE_SEEK_END, &at) && at == 0x100000000ull,
        "a buffer over 4 GB");
  printf("seektest: %u failed\n", failed);
  return failed != 0;
}
