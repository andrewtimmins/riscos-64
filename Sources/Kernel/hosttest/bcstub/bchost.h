/* The host's side of bctest's stand-ins (bchost.c): every system header
 * any of them wants, included here first, so that nothing of the system's
 * is read after thread.h takes c.blockcache's AArch64 assembler away (see
 * there); and what bctest.c reaches into. */
#ifndef bchost_h
#define bchost_h

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Memory as the page allocator sees it: total_pages in all, of which hog
 * are taken by someone else (bctest's pressure thread), so that
 * pages_free_count falls and the cache stops growing. */
extern uint64_t bchost_total_pages;
extern uint64_t bchost_hog;
extern uint64_t bchost_reclaim_high;
extern uint64_t bchost_pages_used;      /* pages_alloc's, not given back */
extern uint64_t bchost_klogs;           /* lines klog said */
extern int      bchost_quiet;           /* klog to stderr only if 0 */

/* The shrinker c.blockcache registered (reclaim_register). */
struct reclaim_shrinker;
extern struct reclaim_shrinker *bchost_shrinker;

/* A wait (waitq, ksem) that has lasted this long is said, once a period:
 * on the machine it would be a hang. */
#define BCHOST_STUCK_S 5

/* Every host thread that has a thread_t, for the stuck report. */
void bchost_report_threads(FILE *f);

#endif
