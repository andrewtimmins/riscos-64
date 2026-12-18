/* Host stand-in for KernelLib's runtime.h with real threads (Tools.adfs
 * teststress, and the other filing systems' stress tests): OS_Futex is
 * Linux's futex, so a lock's sleepers really sleep and are really woken. */
#ifndef __runtime_h
#define __runtime_h
#include <stdint.h>
#include <linux/futex.h>
#include <sys/syscall.h>
#include <unistd.h>
static inline int runtime_futex_wait(volatile uint32_t *word, uint32_t value, int64_t ns)
{
  struct { long tv_sec; long tv_nsec; } ts, *t = 0;

  if (ns >= 0) {
    ts.tv_sec = (long)(ns / 1000000000);
    ts.tv_nsec = (long)(ns % 1000000000);
    t = &ts;
  }
  return syscall(SYS_futex, (uint32_t *)word, FUTEX_WAIT_PRIVATE, value, t, 0, 0) == 0 ? 0 : 1;
}
static inline void runtime_futex_wake(volatile uint32_t *word, uint64_t count)
{
  syscall(SYS_futex, (uint32_t *)word, FUTEX_WAKE_PRIVATE,
          count > 0x7FFFFFFF ? 0x7FFFFFFF : (int)count, 0, 0, 0);
}
#endif
