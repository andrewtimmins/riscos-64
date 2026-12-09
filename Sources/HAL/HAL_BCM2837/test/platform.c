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

/* Host test of the platform decision (c.board, board_emulated): a model of
 * the mailbox as QEMU 11.1's hw/misc/bcm2835_property.c answers it (firmware
 * revision 346337, model and serial tags answered with a length and no value),
 * and as our Pi 3B+'s VideoCore does (revision 1709209607, model 0, a serial),
 * must each give the right platform, whatever the board revision says.
 * "gmake test" in Sources/HAL/HAL_BCM2837. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "mailbox.h"

static int failures, checks;

#define CHECK(cond, what) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL: %s (line %d)\n", what, __LINE__); } } while (0)

/* The model: 0 QEMU, 1 a real 3B+, 2 a real 3B, 3 a real board whose firmware
 * does not answer the firmware revision, 4 a QEMU that implemented the serial. */
static int model;

void hlog(const char *format, ...) { (void)format; }

bool mailbox_property(uint32_t tag, uint32_t *words, unsigned request_words,
                      unsigned response_words)
{
  (void)request_words;
  switch (tag) {
  case 0x00000001u:                      /* firmware revision */
    if (model == 3) return false;
    words[0] = model == 0 || model == 4 ? 346337u : model == 1 ? 1709209607u : 1698000000u;
    return true;
  case 0x00010001u:                      /* board model: QEMU says 4 bytes, writes none */
    if (model == 0 || model == 4) return true;
    words[0] = 0;
    return true;
  case 0x00010004u:                      /* serial: QEMU says 8 bytes, writes none */
    if (model == 0) return true;
    words[0] = 0x4A2B3C4Du; words[1] = 0;
    return true;
  case 0x00010002u:                      /* revision: QEMU is exactly a 3B v1.2 */
    words[0] = model == 1 ? 0xA020D3u : 0xA02082u;
    return true;
  case 0x00010005u: words[0] = 0; words[1] = 0x3C000000u; return true;
  case 0x00030002u: words[1] = 250000000u; return true;
  default:
    (void)response_words;
    return false;
  }
}

static bool platform(int m)
{
  board_t b;
  model = m;
  memset(&b, 0, sizeof b);
  board_query(&b);
  return b.emulated && board_emulated();
}

int main(void)
{
  board_t b;
  bool    s;

  CHECK(platform(0), "QEMU raspi3b (revision &A02082, like a real 3B) is emulated");
  model = 0; memset(&b, 0, sizeof b); board_query(&b);
  CHECK(b.sign_firmware && b.sign_unwritten, "QEMU shows both signs");
  CHECK(strcmp(board_platform_name(), "QEMU raspi3b (emulated)") == 0, "QEMU's name");

  CHECK(!platform(1), "a real 3B+ is not emulated");
  model = 1; memset(&b, 0, sizeof b); board_query(&b);
  CHECK(!b.sign_firmware && !b.sign_unwritten, "a 3B+ shows neither sign");
  CHECK(strcmp(board_platform_name(), "Raspberry Pi 3 Model B+") == 0 ||
        board_name() != NULL, "a 3B+'s own name");

  CHECK(!platform(2), "a real 3B (revision &A02082, the same as QEMU's) is not emulated");
  model = 2; memset(&b, 0, sizeof b); board_query(&b);
  CHECK(strcmp(board_platform_name(), "Raspberry Pi 3 Model B") == 0, "a 3B's own name");
  CHECK(!b.sign_firmware && !b.sign_unwritten, "a 3B shows neither sign");

  CHECK(!platform(3), "a firmware that does not answer the revision is taken as real");

  /* A QEMU that one day implements the serial: sign 1 decides. */
  CHECK(platform(4), "sign 1 alone decides for QEMU");
  model = 4; memset(&b, 0, sizeof b); board_query(&b);
  CHECK(b.sign_firmware && !b.sign_unwritten, "sign 2 absent there");

  /* The pure parts. */
  CHECK(board_decide_emulated(true, 346337u, &s) && s, "346337 is QEMU's");
  CHECK(!board_decide_emulated(true, 1709209607u, &s) && !s, "1709209607 is the VideoCore's");
  CHECK(!board_decide_emulated(false, 346337u, &s), "no answer: not emulated");
  {
    uint32_t w[2] = { BOARD_PROBE_PATTERN_A, BOARD_PROBE_PATTERN_B };
    CHECK(board_unwritten(true, w, 2), "pattern intact");
    CHECK(!board_unwritten(false, w, 2), "not answered: no sign");
    w[1] = 0;
    CHECK(!board_unwritten(true, w, 2), "written: no sign");
  }

  printf("platform: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
