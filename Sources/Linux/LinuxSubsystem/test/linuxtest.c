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

/* LinuxTest: a static Linux AArch64 program for LinuxSubsystem's self-test
 * (c.module, LinuxSubsystem_SelfTest; Kernel c.testsubsystem).  Linked
 * at &40_0000, GNU ld's Linux default, with EI_OSABI 3, so the kernel
 * claims it as a Linux program; it makes Linux's system calls with SVC #0
 * and X8, as Linux programs do, with no C library at all.  Each check
 * that fails adds 1 to its exit status; 0 is all passed.  It writes one
 * line saying so.  Every number is Linux's AArch64 uapi. */

#include <stddef.h>
#include <stdint.h>

static long sys6(long n, long a, long b, long c, long d, long e, long f)
{
  register long x8 __asm__("x8") = n;
  register long x0 __asm__("x0") = a;
  register long x1 __asm__("x1") = b;
  register long x2 __asm__("x2") = c;
  register long x3 __asm__("x3") = d;
  register long x4 __asm__("x4") = e;
  register long x5 __asm__("x5") = f;

  __asm__ volatile("svc #0"
                   : "+r"(x0)
                   : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                   : "memory", "cc");
  return x0;
}

#define sys0(n)          sys6(n, 0, 0, 0, 0, 0, 0)
#define sys1(n, a)       sys6(n, (long)(a), 0, 0, 0, 0, 0)
#define sys2(n, a, b)    sys6(n, (long)(a), (long)(b), 0, 0, 0, 0)
#define sys3(n, a, b, c) sys6(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)
#define sys4(n, a, b, c, d) sys6(n, (long)(a), (long)(b), (long)(c), (long)(d), 0, 0)

#define SYS_openat          56
#define SYS_readlinkat      78
#define SYS_close           57
#define SYS_write           64
#define SYS_exit_group      94
#define SYS_set_tid_address 96
#define SYS_clock_gettime   113
#define SYS_kill            129
#define SYS_rt_sigaction    134
#define SYS_uname           160
#define SYS_getpid          172
#define SYS_gettid          178
#define SYS_brk             214
#define SYS_munmap          215
#define SYS_clone           220
#define SYS_mmap            222
#define SYS_wait4           260
#define SYS_exit            93
#define SYS_futex           98
#define SYS_set_robust_list 99
#define SYS_get_robust_list 100

#define CLONE_THREADS 0x003D0F00l   /* glibc's: VM FS FILES SIGHAND THREAD SYSVSEM SETTLS
                                     * PARENT_SETTID CHILD_CLEARTID */

#define AT_FDCWD   (-100)
#define SIGUSR1    10
#define SIGCHLD    17

static unsigned failed, passed;
static char expect_leaf[] = "LinuxTest";      /* data from the file, as most programs have */
static volatile int caught;

static void check(int ok)
{
  if (ok)
    passed++;
  else
    failed++;
}

static int same(const char *a, const char *b)
{
  while (*a != '\0' && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

static void handler(int sig)
{
  caught = sig;
}

/* --- a thread, made as musl's __clone makes one (stage 1b) ---------------- */

/* clone_thread(fn, stack, flags, arg, ptid, tls, ctid): fn(arg) on the new
 * stack in a thread of this task, whose return value is its exit code. */
long clone_thread(int (*fn)(void *), void *stack, long flags, void *arg, int *ptid, void *tls,
                  int *ctid);
__asm__(".text\n"
        ".global clone_thread\n"
        "clone_thread:\n"
        "  stp x0, x3, [x1, #-16]!\n"
        "  mov x0, x2\n"
        "  mov x2, x4\n"
        "  mov x3, x5\n"
        "  mov x4, x6\n"
        "  mov x8, #220\n"
        "  svc #0\n"
        "  cbz x0, 1f\n"
        "  ret\n"
        "1: ldp x1, x0, [sp], #16\n"
        "  blr x1\n"
        "  mov x8, #93\n"
        "  svc #0\n"
        "  brk #1\n");

struct robust_entry { struct robust_entry *next; };
struct robust_head { struct robust_entry *list; long offset; struct robust_entry *pending; };

static struct {
  volatile int        ran, tid, tls_ok, lock;
  struct robust_entry entry;
  struct robust_head  head;
  long                tls_word;
} thread_seen;

static int thread_main(void *arg)
{
  uint64_t tls;

  __asm__ volatile("mrs %0, tpidr_el0" : "=r"(tls));
  thread_seen.tls_ok = tls == (uint64_t)(uintptr_t)&thread_seen.tls_word;
  thread_seen.tid = (int)sys0(SYS_gettid);
  /* A robust lock it holds as it ends: marked FUTEX_OWNER_DIED. */
  thread_seen.lock = thread_seen.tid;
  thread_seen.entry.next = (struct robust_entry *)&thread_seen.head;
  thread_seen.head.list = &thread_seen.entry;
  thread_seen.head.offset = (long)((char *)&thread_seen.lock - (char *)&thread_seen.entry);
  thread_seen.head.pending = NULL;
  (void)sys2(SYS_set_robust_list, &thread_seen.head, sizeof thread_seen.head);
  thread_seen.ran = (int)(long)arg;
  return 0;
}

/* The registers Linux keeps across a call: all but X0.  Set, called, read
 * back, in one block of assembler so the compiler cannot move them. */
static int registers_kept(void)
{
  uint64_t out[4];

  __asm__ volatile(
      "mov x9, #0x1111\n\t"
      "mov x15, #0x2222\n\t"
      "mov x18, #0x3333\n\t"
      "fmov d8, x9\n\t"
      "fmov d16, x15\n\t"
      "mov x8, #172\n\t"                         /* getpid */
      "svc #0\n\t"
      "str x9, [%0]\n\t"
      "str x15, [%0, #8]\n\t"
      "str x18, [%0, #16]\n\t"
      "fmov x9, d16\n\t"
      "str x9, [%0, #24]\n\t"
      :
      : "r"(out)
      : "x0", "x8", "x9", "x15", "x18", "d8", "d16", "memory", "cc");
  return out[0] == 0x1111 && out[1] == 0x2222 && out[2] == 0x3333 && out[3] == 0x2222;
}

static char *put(char *at, const char *s)
{
  while (*s != '\0')
    *at++ = *s++;
  return at;
}

static char *put_number(char *at, unsigned n)
{
  char digits[12];
  int  k = 0;

  do {
    digits[k++] = (char)('0' + n % 10);
    n /= 10;
  } while (n != 0);
  while (k > 0)
    *at++ = digits[--k];
  return at;
}

void linuxtest_main(long *sp);
void linuxtest_main(long *sp)
{
  struct { char f[6][65]; } u;
  long  pid, t0[2], t1[2], fd, map, child, status = -1;
  struct { uint64_t handler, flags, restorer, mask; } act = { 0, 0, 0, 0 };
  char  line[96], *at;

  check(sp[0] >= 1);                              /* argc */
  pid = sys0(SYS_getpid);
  check(pid > 0);
  check(registers_kept());
  check(sys1(SYS_set_tid_address, 0) > 0);
  check(sys0(SYS_gettid) > 0);
  /* glibc's static start asserts this (dl-origin.c): an absolute name,
   * the program's own. */
  {
    char exe[512];
    long n = sys4(SYS_readlinkat, AT_FDCWD, "/proc/self/exe", exe, sizeof exe - 1);
    int  ok = n > (long)9 && exe[0] == '/';
    if (ok) {
      exe[n] = '\0';
      ok = same(exe + n - 9, expect_leaf);
    }
    check(ok);
  }
  check(sys1(SYS_uname, &u) == 0 && same(u.f[0], "Linux") && same(u.f[4], "aarch64"));
  check(sys2(SYS_clock_gettime, 1, t0) == 0 && sys2(SYS_clock_gettime, 1, t1) == 0 &&
        (t1[0] > t0[0] || (t1[0] == t0[0] && t1[1] >= t0[1])));
  fd = sys4(SYS_openat, AT_FDCWD, "/dev/null", 1 /* O_WRONLY */, 0);
  check(fd >= 0 && sys3(SYS_write, fd, "x", 1) == 1 && sys1(SYS_close, fd) == 0);
  check(sys3(SYS_write, 999, "x", 1) == -9);       /* EBADF */
  map = sys6(SYS_mmap, 0, 8192, 3, 0x22, -1, 0);
  if (map > 0 || map < -4095) {
    volatile char *m = (volatile char *)map;
    m[0] = 1;
    m[8191] = 2;
    check(m[0] + m[8191] == 3 && sys2(SYS_munmap, map, 8192) == 0);
  } else
    check(0);
  /* brk, as Linux's: never 0, and memory there once it has moved. */
  {
    long now = sys1(SYS_brk, 0);
    check(now > 0 && sys1(SYS_brk, now + 8192) == now + 8192);
    if (now > 0) {
      volatile char *m = (volatile char *)now;
      m[0] = 5;
      m[8191] = 6;
      check(m[0] + m[8191] == 11 && sys1(SYS_brk, now) == now);
    } else
      check(0);
  }
  /* A handler with no SA_RESTORER returns through the helper's. */
  act.handler = (uint64_t)(uintptr_t)handler;
  check(sys4(SYS_rt_sigaction, SIGUSR1, &act, 0, 8) == 0);
  check(sys2(SYS_kill, pid, SIGUSR1) == 0 && caught == SIGUSR1);
  {
    struct { uint64_t handler, flags, restorer, mask; } old = { 0, 0, 0, 0 };
    check(sys4(SYS_rt_sigaction, SIGUSR1, 0, &old, 8) == 0 && old.handler == act.handler &&
          (old.flags & 0x04000000u) == 0);
  }
  /* fork as glibc's: the child ends with 42, the parent waits for it. */
  child = sys6(SYS_clone, SIGCHLD, 0, 0, 0, 0, 0);
  if (child == 0)
    for (;;)
      (void)sys1(SYS_exit_group, 42);
  check(child > 0 && sys4(SYS_wait4, child, &status, 0, 0) == child &&
        (status & 0x7F) == 0 && ((status >> 8) & 0xFF) == 42);

  /* A thread, as glibc's pthread_create makes one: its own id and TLS,
   * the caller's memory, its id cleared and woken as it ends, and its
   * robust lock marked; the task goes on without it. */
  {
    static volatile int ptid, ctid;
    long stack = sys6(SYS_mmap, 0, 65536, 3, 0x22, -1, 0), tid = -1;
    int  waits = 0;
    if (stack > 0 || stack < -4095)
      tid = clone_thread(thread_main, (void *)(stack + 65536),
                         CLONE_THREADS | 0x01000000l /* CHILD_SETTID */, (void *)7l,
                         (int *)&ptid, &thread_seen.tls_word, (int *)&ctid);
    check(tid > 0 && tid != sys0(SYS_gettid));
    check(ptid == tid);
    while (tid > 0 && ctid != 0 && waits++ < 1000)
      (void)sys6(SYS_futex, (long)&ctid, 0 /* FUTEX_WAIT */, ctid, 0, 0, 0);
    check(tid > 0 && ctid == 0);
    check(thread_seen.ran == 7 && thread_seen.tid == tid && thread_seen.tls_ok);
    check(thread_seen.lock == 0x40000000);   /* FUTEX_OWNER_DIED, no owner, as Linux leaves it */
    check(sys0(SYS_getpid) == pid);
    if (stack > 0 || stack < -4095)
      (void)sys2(SYS_munmap, stack, 65536);
  }

  at = put(line, "LinuxTest: ");
  at = put_number(at, passed);
  at = put(at, " passed, ");
  at = put_number(at, failed);
  at = put(at, " failed\n");
  (void)sys3(SYS_write, 1, line, at - line);
  for (;;)
    (void)sys1(SYS_exit_group, (long)failed);
}

__asm__(".section .text.start, \"ax\"\n"
        ".global _start\n"
        "_start:\n"
        "  mov x0, sp\n"
        "  bl linuxtest_main\n"
        "  brk #0\n"
        ".text\n");
