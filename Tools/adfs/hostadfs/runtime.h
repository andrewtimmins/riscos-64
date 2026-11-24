/* Host stand-in (Tools.adfs testgdriver): one thread, so the directory
 * lock's ticket is always served at once and nobody ever waits or is
 * woken (Sources.FileSys.ADFS c.module, adfs_dirs_lock). */
#ifndef __runtime_h
#define __runtime_h
#include <stdint.h>
static inline int runtime_futex_wait(volatile uint32_t *word, uint32_t value, int64_t ns)
{
  (void)word;
  (void)value;
  (void)ns;
  return 0;
}
static inline void runtime_futex_wake(volatile uint32_t *word, uint64_t count)
{
  (void)word;
  (void)count;
}
#endif
