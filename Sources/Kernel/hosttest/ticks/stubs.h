/* Stand-ins for the kernel calls c.tick makes that the host test does not
 * look at (ticktest.c). */
#ifndef stubs_h
#define stubs_h
#include <stdbool.h>
typedef int (*irq_handler_fn)(int, void *);
void irq_claim(int device, irq_handler_fn fn, void *arg);
static inline void irq_name(int device, const char *name) { (void)device; (void)name; }
bool profile_wanted(unsigned cpu);
bool profile_interrupt(void *c);
bool deadline_precise(void);
void sched_tick(void);
static inline void console_tick(void) {}
static inline void timers_watch(void) {}
static inline void watchdog_tick(void) {}
static inline void watchdog_watch(void) {}
static inline void watchdog_boot(void) {}
static inline void lastwords_tick(void) {}
static inline void lastwords_start(void) {}
#define klog(...) ((void)0)
#endif
