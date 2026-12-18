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
/* faulttest.c: the two halves of the Pi 5's hang of 18/12/2026, on the
 * host (AArch64 Linux, QEMU's user mode), with c.vdu and c.putscaled as
 * the module builds them.
 *
 *   1. A sprite whose header says more rows, or wider rows, than its own
 *      size holds is refused by OS_SpriteOp's plot and the kernel's mask
 *      plot, and nothing past its end is read: it sits at the end of a
 *      page with an unmapped page after it, and a read there is a SIGSEGV
 *      caught and failed.  An honest sprite in the same place plots.
 *   2. The lock held by a call that faulted (taken by one thread, which
 *      then leaves) and the module started again (vdu_init a second
 *      time, as the kernel's restart does, its data as the fault left
 *      it): the lock is let go and the start says so; another thread can
 *      take it.  A first start says nothing.
 *
 * The module reads its thread, its CPU and its interrupt mask with MRS of
 * EL1 registers; here those are undefined instructions, answered by the
 * SIGILL handler (CONTEXTIDR_EL1 the test's "thread", MPIDR_EL1 0, DAIF
 * 0: interrupts on), and any other system instruction is stepped over. */

#define _GNU_SOURCE

#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

void     fv_screen(uint32_t *pixels);
uint32_t fv_sprite_bytes(void);
void     fv_sprite(void *at);
void     fv_set_height(void *at, uint32_t height);
void     fv_set_width(void *at, uint32_t width);
void     fv_set_next(void *at, uint32_t next);
unsigned fv_plot(const void *at);
unsigned fv_plot_mask(const void *at);
unsigned fv_init(void);
void     fv_lock(void);
void     fv_unlock(void);
bool     fv_trylock(void);

static int      failures;
static uint64_t thread = 1;              /* CONTEXTIDR_EL1 as the module reads it */

#define CHECK(c, ...)                                                       \
  do {                                                                      \
    if (!(c)) {                                                             \
      failures++;                                                           \
      printf("FAIL %s:%d: ", __FILE__, __LINE__);                           \
      printf(__VA_ARGS__);                                                  \
      printf("\n");                                                         \
    }                                                                       \
  } while (0)

/* --- the EL1 registers ----------------------------------------------------- */

#define SYS_CONTEXTIDR_EL1 ((1u << 14) | (0u << 11) | (13u << 7) | (0u << 3) | 1u)
#define SYS_MPIDR_EL1      ((1u << 14) | (0u << 11) | (0u << 7) | (0u << 3) | 5u)
#define SYS_DAIF           ((1u << 14) | (3u << 11) | (4u << 7) | (2u << 3) | 1u)

static void on_sigill(int sig, siginfo_t *info, void *context)
{
  ucontext_t *uc = context;
  uint32_t    insn = *(const uint32_t *)(uintptr_t)uc->uc_mcontext.pc;

  (void)sig;
  (void)info;
  if ((insn & 0xFF000000u) != 0xD5000000u) {
    fprintf(stderr, "faulttest: undefined instruction &%08X at &%llX\n", insn,
            (unsigned long long)uc->uc_mcontext.pc);
    _exit(2);
  }
  if ((insn & 0xFFF00000u) == 0xD5300000u) {       /* MRS Xt, <sysreg> */
    unsigned rt = insn & 31u, sys = (insn >> 5) & 0x7FFFu;
    uint64_t v = 0;

    if (sys == SYS_CONTEXTIDR_EL1)
      v = thread;
    else if (sys != SYS_MPIDR_EL1 && sys != SYS_DAIF) {
      fprintf(stderr, "faulttest: MRS of system register &%X\n", sys);
      _exit(2);
    }
    if (rt != 31)
      uc->uc_mcontext.regs[rt] = v;
  }
  uc->uc_mcontext.pc += 4;                /* MSR and the rest: stepped over */
}

/* --- a read past the sprite ------------------------------------------------- */

static sigjmp_buf      past;
static volatile bool   catching;

static void on_sigsegv(int sig, siginfo_t *info, void *context)
{
  (void)context;
  if (!catching) {
    fprintf(stderr, "faulttest: SIGSEGV at &%llX outside a plot\n",
            (unsigned long long)(uintptr_t)info->si_addr);
    signal(sig, SIG_DFL);
    return;
  }
  siglongjmp(past, 1);
}

/* The plot of the sprite at s, or -1 if it read outside its memory. */
static long plotted(unsigned (*plot)(const void *), const void *s)
{
  long r;

  catching = true;
  if (sigsetjmp(past, 1) != 0) {
    catching = false;
    return -1;
  }
  r = (long)plot(s);
  catching = false;
  return r;
}

/* --- what the module calls that this test answers -------------------------- */

static char said[256];
static int  says;
bool        mode_change_ended;            /* what c.modes would say it cleared */

typedef struct {
  int  errnum;
  char errmess[252];
} oserror_t;

static oserror_t last_error = { 0, "" };

oserror_t *_kernel_last_oserror(void)
{
  return &last_error;
}

/* Only OS_ReadSysInfo 87 is looked at, modlog_say's (KernelLib h.modlog):
 * the line kept, and "not inside a command" said back. */
oserror_t *_swix(int swi, unsigned regs, ...)
{
  va_list ap;

  (void)regs;
  if ((swi & ~0x20000) == 0x58) {
    long        reason;
    const char *line;
    long       *to_screen;

    va_start(ap, regs);
    reason = va_arg(ap, long);
    line = va_arg(ap, const char *);
    to_screen = va_arg(ap, long *);
    va_end(ap);
    if (reason == 87) {
      snprintf(said, sizeof said, "%s", line);
      says++;
      *to_screen = 0;
    }
  }
  return NULL;
}

bool vdu_modes_after_fault(void)
{
  bool was = mode_change_ended;

  mode_change_ended = false;
  return was;
}

/* --- the tests --------------------------------------------------------------- */

static void test_sprites(void)
{
  long      page = sysconf(_SC_PAGESIZE);
  uint8_t  *map = mmap(NULL, (size_t)page * 2, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  uint32_t *pixels = calloc(64 * 64, 4);
  uint8_t  *s;
  long      r;

  if (map == MAP_FAILED || pixels == NULL || mprotect(map + page, (size_t)page, PROT_NONE) != 0) {
    printf("FAIL: no memory for the sprite tests\n");
    failures++;
    return;
  }
  fv_screen(pixels);
  /* The sprite's last byte is the page's last: anything past it faults. */
  s = map + page - fv_sprite_bytes();

  fv_sprite(s);
  r = plotted(fv_plot, s);
  CHECK(r == 0, "an honest sprite: plot gave %ld", r);
  CHECK(pixels[(64 - 1 - 8) * 64 + 8] == (0xFF000000u | (15u * 16u)),
        "an honest sprite: bottom left pixel &%08X", pixels[(64 - 1 - 8) * 64 + 8]);
  r = plotted(fv_plot_mask, s);
  CHECK(r == 0, "an honest sprite: mask plot gave %ld", r);

  /* Heights as a header not at a sprite gives them: one row more than it
   * holds, and the 58 GB of the fault. */
  static const uint32_t heights[] = { 16, 255, 0x00FFFFFFu, 0xFFFFFFFEu };
  for (unsigned i = 0; i < sizeof heights / sizeof heights[0]; i++) {
    fv_sprite(s);
    fv_set_height(s, heights[i]);
    r = plotted(fv_plot, s);
    CHECK(r == 0x700, "height %u: plot gave %ld (-1: read past the end)", heights[i] + 1u, r);
    r = plotted(fv_plot_mask, s);
    CHECK(r == 0x700, "height %u: mask plot gave %ld (-1: read past the end)",
          heights[i] + 1u, r);
  }
  /* Wider rows than it holds. */
  fv_sprite(s);
  fv_set_width(s, 7);
  r = plotted(fv_plot, s);
  CHECK(r == 0x700, "width 8 words: plot gave %ld", r);
  /* And a size that says less than the pixels and mask take. */
  fv_sprite(s);
  fv_set_next(s, fv_sprite_bytes() - 4u);
  r = plotted(fv_plot, s);
  CHECK(r == 0x700, "next 4 bytes short: plot gave %ld", r);
  r = plotted(fv_plot_mask, s);
  CHECK(r == 0x700, "next 4 bytes short: mask plot gave %ld", r);

  munmap(map, (size_t)page * 2);
  free(pixels);
}

static void test_restart(void)
{
  unsigned e;

  /* A first start: nothing held, nothing said. */
  thread = 0x10;                          /* the kernel's thread that starts modules */
  e = fv_init();
  CHECK(e == 0, "first start gave &%X", e);
  CHECK(says == 0, "first start said \"%s\"", said);

  /* A plot's thread takes the lock and faults: it leaves without letting
   * go (modguard ends its call with ModuleStopped). */
  thread = 0x94;
  fv_lock();
  thread = 0x90;
  CHECK(!fv_trylock(), "the lock was free with a holder");

  /* The kernel starts the module again in place. */
  thread = 0x10;
  e = fv_init();
  CHECK(e == 0, "start after the fault gave &%X", e);
  CHECK(says == 1 && strstr(said, "started again after a fault") != NULL &&
            strstr(said, "thread &94") != NULL,
        "start after the fault said %d lines, last \"%s\"", says, said);

  /* Anyone may have it now, and let it go. */
  thread = 0x90;
  alarm(5);                               /* vdu_lock spinning for good fails the test */
  fv_lock();
  fv_unlock();
  CHECK(fv_trylock(), "the lock could not be taken after the restart");
  fv_unlock();
  alarm(0);

  /* A start after a fault in a mode change, the lock free: the mode
   * change is ended and said. */
  says = 0;
  mode_change_ended = true;
  thread = 0x10;
  (void)fv_init();
  CHECK(says == 1 && strstr(said, "mode change") != NULL, "mode change: said %d, \"%s\"",
        says, said);
  CHECK(!mode_change_ended, "the mode change was not ended");

  /* And a start with nothing left over says nothing. */
  says = 0;
  (void)fv_init();
  CHECK(says == 0, "a clean start said \"%s\"", said);
}

int main(void)
{
  struct sigaction sa;

  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = on_sigill;
  sa.sa_flags = SA_SIGINFO;
  sigaction(SIGILL, &sa, NULL);
  sa.sa_sigaction = on_sigsegv;
  sa.sa_flags = SA_SIGINFO | SA_NODEFER;
  sigaction(SIGSEGV, &sa, NULL);
  setvbuf(stdout, NULL, _IONBF, 0);

  test_sprites();
  test_restart();
  printf("faulttest: %s (%d failures)\n", failures == 0 ? "passed" : "FAILED", failures);
  return failures == 0 ? 0 : 1;
}
