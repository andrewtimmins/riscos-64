/* osthread.h for test.gittest: what c.git uses of CLib's osthread.h (a
 * thread, a lock and a condition), on this computer's pthreads. */

#ifndef osthread_h
#define osthread_h

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  pthread_t thread;
  void    (*entry)(void *);
  void     *arg;
} osthread_t;

typedef struct {
  int         policy, priority, cpu;
  size_t      stack_size;
  bool        detached;
  const char *name;
  void       *stack;
} osthread_attr_t;

#define OSTHREAD_ATTR_DEFAULT { 0, -1, -1, 0, false, NULL, NULL }

static void *osthread_stub_entry(void *t)
{
  ((osthread_t *)t)->entry(((osthread_t *)t)->arg);
  return NULL;
}

/* NULL, or an error: any pointer that is not NULL will do here. */
static inline void *osthread_create(osthread_t *t, const osthread_attr_t *attr, void (*entry)(void *), void *arg)
{
  (void)attr;
  t->entry = entry;
  t->arg = arg;
  return pthread_create(&t->thread, NULL, osthread_stub_entry, t) == 0 ? NULL : t;
}

static inline void *osthread_join(osthread_t *t)
{
  return pthread_join(t->thread, NULL) == 0 ? NULL : t;
}

typedef pthread_mutex_t osmutex_t;
#define OSMUTEX_INIT PTHREAD_MUTEX_INITIALIZER
#define osmutex_lock(m)   pthread_mutex_lock(m)
#define osmutex_unlock(m) pthread_mutex_unlock(m)

typedef pthread_cond_t oscond_t;
#define OSCOND_INIT PTHREAD_COND_INITIALIZER

static inline bool oscond_wait(oscond_t *c, osmutex_t *m, int64_t ns)
{
  (void)ns;
  pthread_cond_wait(c, m);
  return true;
}

#define oscond_signal(c) pthread_cond_signal(c)

#endif
