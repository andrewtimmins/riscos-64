/* Tools.pi.starts.tstamp: CLOCK_MONOTONIC in seconds, the clock the kernel
 * stamps its log with and the WaylandServer its "a window shown" lines;
 * built static for AArch64 (aarch64 GCC + CLib) and put on the board. */
#include <stdio.h>
#include <time.h>
int main(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  printf("%ld.%06ld\n", (long)ts.tv_sec, ts.tv_nsec / 1000);
  return 0;
}
