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

/* c.crashwalk on the host: a made-up stack of frame records and a map of
 * a program, ld-musl and two libraries, and the lines the crash report
 * would give from them, against the lines worked out by hand. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "crashwalk.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static void check_line(const char *got, const char *want)
{
  char what[256];

  snprintf(what, sizeof what, "got \"%s\", wanted \"%s\"", got, want);
  check(strcmp(got, want) == 0, what);
}

/* --- The fake stack: words from STACK_BASE, all else unreadable ------- */

#define STACK_BASE  0x10FFF0000ull
#define STACK_WORDS 256u

static uint64_t stack[STACK_WORDS];
static unsigned reads;

static bool read_word(void *ctx, uint64_t a, uint64_t *w)
{
  (void)ctx;
  reads++;
  if ((a & 7) != 0 || a < STACK_BASE || a + 8 > STACK_BASE + STACK_WORDS * 8)
    return false;
  *w = stack[(a - STACK_BASE) / 8];
  return true;
}

static void record(uint64_t fp, uint64_t prev, uint64_t ret)
{
  stack[(fp - STACK_BASE) / 8] = prev;
  stack[(fp - STACK_BASE) / 8 + 1] = ret;
}

/* --- The fake map ------------------------------------------------------ */

static const char program[] = "Apps.Linux program", libc_node[] = "libc", ssl_node[] = "ssl",
                  webkit_node[] = "webkit";

static const crashwalk_run_t runs[] = {
  /* The program in application space, linked at &8000 (fixed-address:
   * offsets are its addresses, as addr2line takes them). */
  { 0x8000, 0x40000, 0x8000, program, "/Apps/Linux/!Web/MiniBrowser" },
  /* ld-musl: code, then data, at file offsets 0 and &A0000. */
  { 0x100000000ull, 0x100090000ull, 0, libc_node, "/lib/ld-musl-aarch64.so.1" },
  { 0x1000A0000ull, 0x1000A4000ull, 0xA0000, libc_node, "/lib/ld-musl-aarch64.so.1" },
  /* Memory of its own between them: anonymous. */
  { 0x100100000ull, 0x100200000ull, 0, NULL, NULL },
  /* libcrypto: its first run with no name known (as the run a mapping
   * split off), then the code. */
  { 0x108300000ull, 0x108310000ull, 0, ssl_node, NULL },
  { 0x108310000ull, 0x108600000ull, 0x10000, ssl_node, "/usr/lib/libcrypto.so.3" },
  /* A library with a very long name, cut to fit. */
  { 0x10A000000ull, 0x10B000000ull, 0, webkit_node,
    "/usr/lib/libwebkit2gtk-4.1-with-a-name-far-too-long-to-keep.so.0" },
  /* A RISC OS name. */
  { 0x10C000000ull, 0x10C001000ull, 0, "ro", "ADFS::Disc.$.Apps.!Thing.Code" },
};

static const void *next_run(void *ctx, const void *prev, crashwalk_run_t *run)
{
  const crashwalk_run_t *r = prev == NULL ? runs : (const crashwalk_run_t *)prev + 1;

  (void)ctx;
  if (r >= runs + sizeof runs / sizeof runs[0])
    return NULL;
  *run = *r;
  return r;
}

static void line_for(char *buf, size_t size, unsigned i, const crashwalk_frame_t *f)
{
  crashwalk_object_t obj;

  crashwalk_line(buf, size, i, f, crashwalk_locate(next_run, NULL, f->address, &obj) ? &obj : NULL);
}

int main(void)
{
  crashwalk_frame_t f[CRASHWALK_FRAMES];
  char              line[128];
  unsigned          n;

  /* 1. An abort: the PC in ld-musl's raise, a non-leaf function whose
   * record already holds LR, then libcrypto, the program, and the
   * program's outermost record, whose saved X29 is 0. */
  memset(stack, 0, sizeof stack);
  record(STACK_BASE + 0x100, STACK_BASE + 0x140, 0x10005F120ull);   /* raise -> abort */
  record(STACK_BASE + 0x140, STACK_BASE + 0x180, 0x108518750ull);   /* abort -> libcrypto */
  record(STACK_BASE + 0x180, STACK_BASE + 0x1C0, 0x9A34);           /* -> the program */
  record(STACK_BASE + 0x1C0, 0, 0x8124);                            /* _start_c */
  n = crashwalk_walk(0x10005F0F0ull, 0x10005F120ull, STACK_BASE + 0x100, read_word, NULL, f,
                     CRASHWALK_FRAMES);
  check(n == 5, "an abort's backtrace has the PC and four return addresses");
  {
    static const char *const want[] = {
      "#0 &000000010005F0F0 ld-musl-aarch64.so.1+&5F0F0",
      "#1 &000000010005F120 ld-musl-aarch64.so.1+&5F120",
      "#2 &0000000108518750 libcrypto.so.3+&218750",
      "#3 &0000000000009A34 MiniBrowser+&9A34",
      "#4 &0000000000008124 MiniBrowser+&8124",
    };
    for (unsigned i = 0; i < n && i < 5; i++) {
      line_for(line, sizeof line, i, &f[i]);
      check_line(line, want[i]);
    }
  }

  /* 2. A leaf function's fault: LR is not the first record's, so it is
   * given, marked; the PC is in memory of the task's own (a JIT's code),
   * and a return address is in nothing mapped. */
  memset(stack, 0, sizeof stack);
  record(STACK_BASE + 0x200, STACK_BASE + 0x220, 0x77);
  record(STACK_BASE + 0x220, 0, 0x10A123456ull);
  n = crashwalk_walk(0x100123458ull, 0x1000A0010ull, STACK_BASE + 0x200, read_word, NULL, f,
                     CRASHWALK_FRAMES);
  check(n == 4, "a leaf's backtrace has the PC, LR and two return addresses");
  check(n > 1 && f[1].how == CRASHWALK_LR, "LR is given when the first record does not hold it");
  {
    static const char *const want[] = {
      "#0 &0000000100123458 run &0000000100100000+&23458",
      "#1 &00000001000A0010 ld-musl-aarch64.so.1+&A0010 (LR)",
      "#2 &0000000000000077 not mapped",
      "#3 &000000010A123456 libwebkit2gtk-4.1-with-a-name-far-too-l+&123456",
    };
    for (unsigned i = 0; i < n && i < 4; i++) {
      line_for(line, sizeof line, i, &f[i]);
      check_line(line, want[i]);
    }
  }

  /* 3. The walk stops at once on a bad X29: misaligned, unreadable, and
   * 0 (a program built without frame pointers) give the PC and LR only. */
  n = crashwalk_walk(0x8000, 0x8004, STACK_BASE + 0x104, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 2, "a misaligned X29 ends the walk");
  n = crashwalk_walk(0x8000, 0x8004, 0xDEAD0000ull, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 2, "an unreadable X29 ends the walk");
  n = crashwalk_walk(0x8000, 0x8004, 0, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 2, "an X29 of 0 ends the walk");
  n = crashwalk_walk(0x8000, 0, 0, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 1, "an LR of 0 is left out");
  n = crashwalk_walk(UINT64_MAX - 7, 0, UINT64_MAX - 7, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 1, "an X29 at the top of the address space ends the walk without reading");

  /* 4. A loop (a record pointing at itself, or downwards) is followed
   * once, not for ever; a long chain is cut at the limit; a record with a
   * return address of 0 ends it. */
  memset(stack, 0, sizeof stack);
  record(STACK_BASE + 0x300, STACK_BASE + 0x300, 0x8100);
  reads = 0;
  n = crashwalk_walk(0x8000, 0x8100, STACK_BASE + 0x300, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 2, "a record pointing at itself is followed once");
  check(reads < 10, "a loop is not read again and again");
  memset(stack, 0, sizeof stack);
  for (unsigned i = 0; i < 60; i++)
    record(STACK_BASE + 16 * i, STACK_BASE + 16 * (i + 1), 0x9000 + 4 * i);
  n = crashwalk_walk(0x8000, 0x9000, STACK_BASE, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == CRASHWALK_FRAMES, "a long chain is cut at CRASHWALK_FRAMES");
  check(f[1].how == CRASHWALK_RETURN && f[1].address == 0x9000,
        "LR equal to the first record's return address is not given twice");
  check(f[n - 1].address == 0x9000 + 4 * (CRASHWALK_FRAMES - 2), "the chain is followed in order");
  memset(stack, 0, sizeof stack);
  record(STACK_BASE + 0x40, STACK_BASE + 0x80, 0x8800);
  record(STACK_BASE + 0x80, STACK_BASE + 0xC0, 0);
  n = crashwalk_walk(0x8000, 0x8800, STACK_BASE + 0x40, read_word, NULL, f, CRASHWALK_FRAMES);
  check(n == 2, "a return address of 0 ends the chain");
  n = crashwalk_walk(0x8000, 0x8800, STACK_BASE + 0x40, read_word, NULL, f, 1);
  check(n == 1, "most is kept to");

  /* 5. Names: a RISC OS name's leaf, a plain name, an empty one. */
  {
    crashwalk_object_t obj;
    check(crashwalk_locate(next_run, NULL, 0x10C000010ull, &obj) && strcmp(obj.name, "Code") == 0,
          "a RISC OS name's leaf is after its last dot");
    check(!crashwalk_locate(next_run, NULL, 0x200000000ull, &obj), "an unmapped address is in nothing");
    crashwalk_leaf("libz.so.1", line, sizeof line);
    check_line(line, "libz.so.1");
    crashwalk_leaf("", line, sizeof line);
    check_line(line, "");
  }

  printf("crashwalk: %u checks, %u failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
