/* Host stub of KernelLib's platform.h for the host tests: no counter here. */
#ifndef platform_h
#define platform_h
static inline int board_emulated(void) { return 0; }
static inline unsigned long platform_timer_frequency(void) { return 0; }
#endif
