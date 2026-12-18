/* Host stand-in for h.thread: a kernel thread is a POSIX thread
 * (bchost.c), with the fields c.blockcache looks at and the host's own
 * for sched_block and sched_wake. */
#ifndef thread_h
#define thread_h
#include "bchost.h"

typedef enum {
  THREAD_READY,
  THREAD_RUNNING,
  THREAD_SLEEPING,
  THREAD_BLOCKED,
  THREAD_DEAD
} thread_state_t;

#define THREAD_ANY_CPU (-1)

typedef struct thread {
  thread_state_t  state;
  const char     *waits_for;
  const char     *name;
  /* The host's. */
  pthread_t       pt;
  pthread_mutex_t m;
  pthread_cond_t  cv;
  bool            woken;        /* sched_wake since the last sched_block */
  uint64_t        wake_at;      /* sched_sleep_prepare's, 0: none */
  void          (*entry)(void *);
  void           *arg;
  const char *volatile host_wait;   /* what it waits for in bchost.c, for the report */
  struct thread  *all_next;
} thread_t;

thread_t *thread_create(const char *name, void (*entry)(void *), void *arg,
                        unsigned priority, int affinity);
thread_t *thread_self(void);
void      thread_sleep(unsigned centiseconds);
void      thread_exit(void) __attribute__((noreturn));

/* c.blockcache's wait_for_kick masks interrupts around its sleep with
 * AArch64's mrs and msr of DAIF, which no x86 assembler takes and EL0
 * may not do.  bctest builds c.blockcache with BCHOST_NO_ASM, and from
 * here on `__asm__ volatile(...)` is nothing: volatile is a macro only
 * where a parenthesis follows it, so `volatile uint64_t gen` is as it
 * was.  Every system header is in already (bchost.h). */
#ifdef BCHOST_NO_ASM
#define __asm__
#define volatile(...)
#endif

#endif
