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

/* LinuxSubsystem's helper: where a static Linux program's system calls are
 * answered, at EL0, inside its own task (Doc.Plans.LinuxBinaries 7.3; the
 * ReadMe beside this).
 *
 * The kernel loads it into every Linux task as the program's interpreter,
 * above 4 GB (Kernel c.elf), and marks its range as native code: an SVC
 * #0 from here is a SWI, from anywhere else a Linux system call
 * (OS_Subsystem, Kernel h.subsystem).  LinuxSubsystem sends each call
 * here (helper_dispatch, s.start), and it is answered by CLib's own
 * translation of Linux's calls onto our SWIs, __riscos_syscall from
 * libc.a, linked in: the same code a native POSIX program uses, so a call
 * fixed for one is fixed for both.  Fork, exec, wait and signals then
 * behave exactly as they do for our own programs.
 *
 * What differs between a glibc program and a musl one is here, in front
 * of CLib's code, and nowhere else:
 *   - CLib keeps thread state in TLS (TPIDR_EL0), which is the Linux
 *     program's: the helper never lets CLib think TLS is ready
 *     (set_tid_address is answered here) and answers the calls that
 *     would read it (exit, set_tid_address, clone).
 *   - glibc's fork is clone with CLONE_CHILD_SETTID and the rest; CLib
 *     takes only SIGCHLD.  A vfork is a fork (CoW makes it correct but
 *     for the child's writes to its parent's memory).
 *   - A handler without SA_RESTORER returns through helper_restorer, as
 *     Linux's go through the vDSO.
 *   - uname says Linux, as Doc.Plans.LinuxSubSystem 3.12 sets out.
 *   - brk is Linux's, in application space above the program, which the
 *     kernel pages in as it is touched; CLib has none (musl does not use
 *     it), and glibc's malloc and TLS start want it.
 *   - Application space cannot be protected (OS_VM covers only the range
 *     above 4 GB): mprotect below 4 GB succeeds and changes nothing, so
 *     glibc's RELRO is not refused.
 * Every number here is Linux's AArch64 uapi (asm-generic unistd.h). */

#include <stddef.h>
#include <stdint.h>

#define HIDDEN __attribute__((visibility("hidden")))

/* CLib's (riscos64/syscalls/src/riscos/syscall.c). */
HIDDEN long __riscos_syscall(long n, long a, long b, long c, long d, long e, long f);

/* s.start */
HIDDEN void helper_dispatch(void);
HIDDEN void helper_restorer(void);

/* The linker script's. */
extern const char      __helper_base[] HIDDEN;
extern const char      __helper_end[] HIDDEN;
extern const uint64_t  __rela_start[] HIDDEN;
extern const uint64_t  __rela_end[] HIDDEN;

#define SYS_set_tid_address 96
#define SYS_exit            93
#define SYS_exit_group      94
#define SYS_set_robust_list 99
#define SYS_kill            129
#define SYS_rt_sigaction    134
#define SYS_uname           160
#define SYS_getpid          172
#define SYS_gettid          178
#define SYS_clone           220
#define SYS_mprotect        226
#define SYS_rseq            293
#define SYS_clone3          435
#define SYS_brk             214

#define ENOSYS 38
#define EINVAL 22

#define SA_RESTORER 0x04000000ul

#define CLONE_VM             0x00000100ul
#define CLONE_FS             0x00000200ul
#define CLONE_FILES          0x00000400ul
#define CLONE_SIGHAND        0x00000800ul
#define CLONE_VFORK          0x00004000ul
#define CLONE_THREAD         0x00010000ul
#define CLONE_SETTLS         0x00080000ul
#define CLONE_PARENT_SETTID  0x00100000ul
#define CLONE_CHILD_CLEARTID 0x00200000ul
#define CLONE_CHILD_SETTID   0x01000000ul

#define XLinuxSubsystem_Attach 0xA1F80ul         /* &81F80 with the X bit */
#define XOS_Thread             0x20082ul
#define XLinuxSubsystem_Unanswered 0xA1F82ul     /* &81F82 with the X bit */

#define R_AARCH64_RELATIVE 1027u

/* What the module reads of the helper (c.module, linux_syscall). */
#define HELPER_MAGIC 0x504C484Cu                 /* "LHLP" */
typedef struct {
  uint32_t magic, version;
  uint64_t dispatch, restorer, base, end;
} helper_table_t;

static helper_table_t table;

/* brk: the break, from the page above the program's highest segment up to
 * 8 MB (Linux's RLIMIT_STACK) below where its stack began. */
static uint64_t brk_start, brk_now, brk_limit;

/* The program's registers as LinuxSubsystem saved them. */
typedef struct {
  uint64_t x[31];
  uint64_t sp, pc, pstate;
} block_t;

/* Linux's struct k_sigaction for rt_sigaction, as OS_Signal 0 takes it. */
typedef struct {
  uint64_t handler, flags, restorer, mask;
} ksigaction_t;

/* Linux's struct utsname: six fields of 65. */
typedef struct {
  char sysname[65], nodename[65], release[65], version[65], machine[65], domainname[65];
} utsname_t;

/* --- before anything: relocated, by RELATIVE entries alone ----------------- */

HIDDEN void helper_relocate(void);
void helper_relocate(void)
{
  uint64_t base = (uint64_t)(uintptr_t)__helper_base;

  for (const uint64_t *r = __rela_start; r + 3 <= __rela_end; r += 3)
    if ((uint32_t)r[1] == R_AARCH64_RELATIVE)
      *(uint64_t *)(uintptr_t)(base + r[0]) = base + r[2];
}

/* --- small things, without the library ------------------------------------ */

static long swi(unsigned long number, long r[10])
{
  register long          x0 __asm__("x0") = r[0];
  register long          x1 __asm__("x1") = r[1];
  register long          x2 __asm__("x2") = r[2];
  register long          x3 __asm__("x3") = r[3];
  register long          x4 __asm__("x4") = r[4];
  register long          x5 __asm__("x5") = r[5];
  register long          x6 __asm__("x6") = r[6];
  register long          x7 __asm__("x7") = r[7];
  register long          x8 __asm__("x8") = r[8];
  register long          x9 __asm__("x9") = r[9];
  register unsigned long x10 __asm__("x10") = number;
  unsigned long          flags;

  __asm__ volatile("svc #0\n\tmrs %[f], nzcv"
                   : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6),
                     "+r"(x7), "+r"(x8), "+r"(x9), [f] "=&r"(flags)
                   : "r"(x10)
                   : "memory", "cc");
  r[0] = x0; r[1] = x1; r[2] = x2; r[3] = x3; r[4] = x4;
  r[5] = x5; r[6] = x6; r[7] = x7; r[8] = x8; r[9] = x9;
  return (flags & (1ul << 28)) != 0 ? -1 : 0;
}

static void copy(char *to, const char *from, size_t size)
{
  size_t n = 0;

  for (; n + 1 < size && from[n] != '\0'; n++)
    to[n] = from[n];
  for (; n < size; n++)
    to[n] = '\0';
}

/* malloc and free for CLib's few calls that want a buffer (sys_poll,
 * sys_socket, sys_unix): musl's allocator reads libc.page_size, which only
 * its start sets, and its errno is in TLS, so these stand in for it, each
 * block its own mapping.  Never the Linux program's: it has its own. */
#define SYS_munmap 215
#define SYS_mmap   222

void *malloc(size_t size);
void  free(void *block);

void *malloc(size_t size)
{
  size_t total = (size + 16 + 4095) & ~(size_t)4095;
  long   at;

  if (size > ((size_t)1 << 40))
    return NULL;
  at = __riscos_syscall(SYS_mmap, 0, (long)total, 3 /* PROT_READ | PROT_WRITE */,
                        0x22 /* MAP_PRIVATE | MAP_ANONYMOUS */, -1, 0);
  if (at < 0 && at > -4096)
    return NULL;
  *(size_t *)(uintptr_t)at = total;
  return (void *)(uintptr_t)(at + 16);
}

void free(void *block)
{
  if (block != NULL) {
    uint64_t at = (uint64_t)(uintptr_t)block - 16;
    (void)__riscos_syscall(SYS_munmap, (long)at, (long)*(size_t *)(uintptr_t)at, 0, 0, 0, 0);
  }
}

/* --- the start ------------------------------------------------------------- */

HIDDEN uint64_t helper_start(uint64_t *sp);
uint64_t helper_start(uint64_t *sp)
{
  uint64_t *p = sp + 1 + sp[0] + 1;             /* past argc, argv and its end */
  uint64_t  entry = 0;
  long      r[10] = { 0 };

  uint64_t  phdr = 0, phnum = 0, top = 0;

  while (*p != 0)                               /* the environment */
    p++;
  for (p++; p[0] != 0; p += 2) {
    if (p[0] == 9)                              /* AT_ENTRY */
      entry = p[1];
    else if (p[0] == 3)                         /* AT_PHDR */
      phdr = p[1];
    else if (p[0] == 5)                         /* AT_PHNUM */
      phnum = p[1];
    else if (p[0] == 7)                         /* AT_BASE: a static program has none */
      p[1] = 0;
  }
  for (uint64_t i = 0; phdr != 0 && i < phnum; i++) {
    const uint32_t *ph = (const uint32_t *)(uintptr_t)(phdr + i * 56);
    const uint64_t *ph64 = (const uint64_t *)(uintptr_t)(phdr + i * 56);
    if (ph[0] == 1 && ph64[2] + ph64[5] > top)  /* PT_LOAD: p_vaddr + p_memsz */
      top = ph64[2] + ph64[5];
  }
  brk_start = brk_now = (top + 4095) & ~(uint64_t)4095;
  brk_limit = (((uint64_t)(uintptr_t)sp - (8ul << 20)) & ~(uint64_t)4095);
  if (brk_start == 0 || brk_start >= 0x100000000ul || brk_limit < brk_start)
    brk_start = brk_now = brk_limit = 0;        /* none: brk always fails */
  table.magic = HELPER_MAGIC;
  table.version = 1;
  table.dispatch = (uint64_t)(uintptr_t)helper_dispatch;
  table.restorer = (uint64_t)(uintptr_t)helper_restorer;
  table.base = (uint64_t)(uintptr_t)__helper_base;
  table.end = (uint64_t)(uintptr_t)__helper_end;
  /* Escape is SIGINT for a Linux program, as Ctrl-C on a terminal is
   * (OS_Signal 8). */
  r[0] = 8;
  r[1] = 1;
  (void)swi(0x20084ul, r);                      /* XOS_Signal */
  r[0] = (long)(uintptr_t)&table;
  r[1] = 0;
  if (swi(XLinuxSubsystem_Attach, r) != 0 || entry == 0) {
    long q[10] = { 0 };
    q[1] = 0x58454241;                          /* "ABEX": R2 the return code */
    q[2] = 127;
    for (;;)
      (void)swi(0x20011ul, q);                  /* XOS_Exit */
  }
  return entry;
}

/* --- the calls ------------------------------------------------------------- */

static long thread_id(void)
{
  long r[10] = { 0 };

  r[0] = 4;                                     /* OS_Thread 4: Self */
  return swi(XOS_Thread, r) != 0 ? -EINVAL : r[0];
}

/* clone, as fork: glibc's fork, vfork and posix_spawn.  Threads (CLONE_VM
 * without CLONE_VFORK) are stage 1b's (Doc.Plans.LinuxBinaries 11, K6). */
static long clone_call(block_t *b, long flags, long stack, long ptid, long tls, long ctid)
{
  long child;

  if ((flags & CLONE_VM) != 0 && (flags & CLONE_VFORK) == 0)
    return -ENOSYS;
  if ((flags & (CLONE_THREAD | CLONE_SIGHAND)) != 0)
    return -EINVAL;
  child = __riscos_syscall(SYS_clone, flags & 0xFF, 0, 0, 0, 0, 0);
  if (child < 0)
    return child;
  if (child == 0) {
    long tid = thread_id();
    if ((flags & CLONE_CHILD_SETTID) != 0 && ctid != 0)
      *(volatile int *)(uintptr_t)ctid = (int)tid;
    if ((flags & CLONE_SETTLS) != 0)
      __asm__ volatile("msr tpidr_el0, %0" : : "r"(tls) : "memory");
    if (stack != 0)
      b->sp = (uint64_t)stack;
    return 0;
  }
  if ((flags & CLONE_PARENT_SETTID) != 0 && ptid != 0)
    *(volatile int *)(uintptr_t)ptid = (int)child;
  return child;
}

/* brk: never 0, as Linux's: the break as it now is when it cannot move.
 * Memory given back is zeroed, since a break that grows again must give
 * zeros (glibc's calloc counts on it), and the pages stay. */
static long brk_call(uint64_t want)
{
  if (brk_start == 0)
    return 0;
  if (want < brk_start || want > brk_limit)
    return (long)brk_now;
  if (want < brk_now)
    for (volatile uint8_t *q = (volatile uint8_t *)(uintptr_t)want;
         q < (volatile uint8_t *)(uintptr_t)brk_now; q++)
      *q = 0;
  brk_now = want;
  return (long)brk_now;
}

static long sigaction_call(long sig, long act, long old, long size)
{
  const ksigaction_t *given = (const ksigaction_t *)(uintptr_t)act;
  ksigaction_t        mine;
  long                e;

  if (given != NULL && given->handler > 1 && (given->flags & SA_RESTORER) == 0) {
    mine = *given;
    mine.flags |= SA_RESTORER;
    mine.restorer = table.restorer;
    act = (long)(uintptr_t)&mine;
  }
  e = __riscos_syscall(SYS_rt_sigaction, sig, act, old, size, 0, 0);
  if (e == 0 && old != 0) {
    ksigaction_t *o = (ksigaction_t *)(uintptr_t)old;
    if (o->restorer == table.restorer) {        /* ours: Linux would show none */
      o->flags &= ~SA_RESTORER;
      o->restorer = 0;
    }
  }
  return e;
}

static long uname_call(long at)
{
  utsname_t *u = (utsname_t *)(uintptr_t)at;
  long       e = __riscos_syscall(SYS_uname, at, 0, 0, 0, 0, 0);

  if (e < 0)
    return e;
  copy(u->sysname, "Linux", sizeof u->sysname);
  copy(u->release, "6.6.0-riscos64", sizeof u->release);
  copy(u->version, "#1 SMP RISC OS 8.00 LinuxSubsystem", sizeof u->version);
  copy(u->machine, "aarch64", sizeof u->machine);
  if (u->domainname[0] == '\0')
    copy(u->domainname, "(none)", sizeof u->domainname);
  return 0;
}

HIDDEN void helper_syscall(block_t *b);
void helper_syscall(block_t *b)
{
  long n = (long)b->x[8], a = (long)b->x[0], c1 = (long)b->x[1], c2 = (long)b->x[2],
       c3 = (long)b->x[3], c4 = (long)b->x[4], c5 = (long)b->x[5], r;

  switch (n) {
  case SYS_set_tid_address:
  case SYS_gettid:
    r = thread_id();
    break;
  case SYS_set_robust_list:
    r = 0;
    break;
  case SYS_rseq:
  case SYS_clone3:
    r = -ENOSYS;
    break;
  case SYS_exit:                                /* one thread a task, until stage 1b */
    r = __riscos_syscall(SYS_exit_group, a, 0, 0, 0, 0, 0);
    break;
  case SYS_clone:
    r = clone_call(b, a, c1, c2, c3, c4);
    break;
  case SYS_rt_sigaction:
    r = sigaction_call(a, c1, c2, c3);
    break;
  case SYS_uname:
    r = uname_call(a);
    break;
  case SYS_brk:
    r = brk_call((uint64_t)a);
    break;
  case SYS_mprotect:
    if ((unsigned long)a + (unsigned long)c1 <= 0x100000000ul) {
      r = (a & 4095) != 0 ? -EINVAL : 0;
      break;
    }
    r = __riscos_syscall(n, a, c1, c2, c3, c4, c5);
    break;
  default:
    r = __riscos_syscall(n, a, c1, c2, c3, c4, c5);
    if (r == -ENOSYS) {                         /* counted, and said once a task */
      long q[10] = { 0 };
      q[0] = n;
      (void)swi(XLinuxSubsystem_Unanswered, q);
    }
    break;
  }
  b->x[0] = (uint64_t)r;
}
