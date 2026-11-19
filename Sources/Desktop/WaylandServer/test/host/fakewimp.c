/* fakewimp.c: the host test's Wimp (test/host): just enough of the calls
 * c.server makes for its protocol code to run on Linux under the address
 * sanitizer, with real Wayland clients on a real socket.
 *
 * Each task is a thread (as on RISC OS); Wimp_Poll waits on the task's
 * queue.  A commit asking for a frame is answered by FrameDone at once,
 * a buffer replaced by BufferRelease; Wimp_SetCaretPosition gives
 * Gain_Caret and Lose_Caret; Wimp_CreateMenu and Wimp_CreateSubMenu keep
 * a menu tree of windows, and Wimp_CreateMenu -1 or a new tree tells the
 * owner Message_MenusDeleted.  A broadcast message goes to every task. */

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kernel.h"
#include "osthread.h"
#include "swis.h"

#define TASKS   64
#define WINDOWS 512
#define QUEUE   256

typedef struct {
  int      reason;
  int32_t  block[64];
} event_t;

typedef struct {
  bool     used;
  int32_t  handle;
  event_t  q[QUEUE];
  unsigned in, out;
} task_t;

typedef struct {
  bool     used;
  int32_t  handle;
  int      task;                         /* index in tasks */
  int32_t  state[9];                     /* as Wimp_GetWindowState's block */
  int32_t  current, attached;            /* surface buffers */
  bool     attach_pending;
} window_t;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  cond = PTHREAD_COND_INITIALIZER;
static task_t          tasks[TASKS];
static window_t        windows[WINDOWS];
static int32_t         next_window = 0x1000, next_buffer = 1, next_ref = 100;
static uint32_t        serial;
static __thread int    me = -1;
static int32_t         caret_window = -1;
static int32_t         menu_root = -1;
static int             menu_owner = -1;
unsigned long          fake_buffers_live, fake_windows_live;

static _kernel_oserror err_bad = { 1, "fake Wimp: bad handle" };

static uint32_t now_ms(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

static void post(int t, int reason, const int32_t *block, unsigned words)
{
  task_t *k = &tasks[t];

  if (t < 0 || !k->used || k->in - k->out >= QUEUE)
    return;
  k->q[k->in % QUEUE].reason = reason;
  memset(k->q[k->in % QUEUE].block, 0, sizeof k->q[0].block);
  memcpy(k->q[k->in % QUEUE].block, block, words * 4u);
  k->in++;
  pthread_cond_broadcast(&cond);
}

static int task_of_handle(int32_t h)
{
  for (int i = 0; i < TASKS; i++)
    if (tasks[i].used && tasks[i].handle == h)
      return i;
  return -1;
}

static window_t *window_find(int32_t h)
{
  for (int i = 0; i < WINDOWS; i++)
    if (windows[i].used && windows[i].handle == h)
      return &windows[i];
  return NULL;
}

static void menus_deleted(void)
{
  if (menu_owner >= 0) {
    int32_t m[6] = { 24, 0, 0, 0, 0x400C9, menu_root };

    post(menu_owner, 17, m, 6);
  }
  menu_root = -1;
  menu_owner = -1;
}

static void surface_event(window_t *w, uint32_t type, int32_t a, int32_t b, int32_t c)
{
  int32_t block[5] = { w->handle, (int32_t)type, a, b, c };

  post(w->task, 64, block, 5);
}

static _kernel_oserror *extend65(long *r, long **out)
{
  window_t *w;

  switch (r[1]) {
    case 1:                               /* CreateBuffer */
    case 2:                               /* ImportBuffer */
      fake_buffers_live++;
      if (out[0] != NULL)
        *out[0] = next_buffer++;
      return NULL;
    case 3:                               /* DestroyBuffer */
      fake_buffers_live--;
      return NULL;
    case 4:                               /* Attach */
      if ((w = window_find((int32_t)r[2])) == NULL)
        return &err_bad;
      w->attached = (int32_t)r[3];
      w->attach_pending = true;
      return NULL;
    case 5:                               /* Damage */
      return window_find((int32_t)r[2]) != NULL ? NULL : &err_bad;
    case 6:                               /* Commit */
      if ((w = window_find((int32_t)r[2])) == NULL)
        return &err_bad;
      if (w->attach_pending) {
        if (w->current != 0 && w->current != w->attached)
          surface_event(w, 2, w->current, 0, 0);
        w->current = w->attached;
        w->attach_pending = false;
      }
      serial++;
      if ((r[3] & 1) != 0)
        surface_event(w, 1, (int32_t)serial, (int32_t)now_ms(), 0);
      if (out[0] != NULL)
        *out[0] = serial;
      return NULL;
    case 8:                               /* SetTaskUser */
      return NULL;
    default:
      return NULL;
  }
}

static _kernel_oserror *wimp_poll(int32_t *block, long **out)
{
  task_t *k;

  if (me < 0)
    return &err_bad;
  k = &tasks[me];
  while (k->in == k->out)
    pthread_cond_wait(&cond, &lock);
  memcpy(block, k->q[k->out % QUEUE].block, sizeof k->q[0].block);
  if (out[0] != NULL)
    *out[0] = k->q[k->out % QUEUE].reason;
  k->out++;
  return NULL;
}

static _kernel_oserror *fake(int swi, long *r, long **out)
{
  window_t *w;

  switch (swi) {
    case Wimp_Initialise:
      for (int i = 0; i < TASKS; i++)
        if (!tasks[i].used) {
          memset(&tasks[i], 0, sizeof tasks[i]);
          tasks[i].used = true;
          tasks[i].handle = 0x10000 * (i + 1) + 7;
          me = i;
          if (out[1] != NULL)
            *out[1] = tasks[i].handle;
          return NULL;
        }
      return &err_bad;
    case Wimp_CloseDown:
      if (me >= 0) {
        for (int i = 0; i < WINDOWS; i++)
          if (windows[i].used && windows[i].task == me) {
            windows[i].used = false;
            fake_windows_live--;
          }
        if (menu_owner == me)
          menu_owner = -1, menu_root = -1;
        tasks[me].used = false;
        me = -1;
      }
      return NULL;
    case Wimp_Poll:
      return wimp_poll((int32_t *)r[1], out);
    case Wimp_SendMessage: {
      int32_t *m = (int32_t *)r[1];
      int      reason = (int)r[0];

      if (reason == 17 || reason == 18) {
        int     from = me;
        int32_t sender = from >= 0 ? tasks[from].handle : 0;

        m[1] = sender;
        m[2] = next_ref++;
        if ((int32_t)r[2] == 0) {
          for (int i = 0; i < TASKS; i++)
            if (tasks[i].used && i != from)
              post(i, reason, m, (unsigned)(m[0] / 4 > 64 ? 64 : m[0] / 4));
          return NULL;
        }
        {
          int t = task_of_handle((int32_t)r[2]);

          if (t < 0 && (w = window_find((int32_t)r[2])) != NULL)
            t = w->task;
          if (t < 0)
            return &err_bad;
          post(t, reason, m, (unsigned)(m[0] / 4 > 64 ? 64 : m[0] / 4));
        }
        return NULL;
      }
      /* Anything else: delivered as it is (the poll word's wake). */
      {
        int t = task_of_handle((int32_t)r[2]);

        if (t < 0)
          return &err_bad;
        post(t, reason, m, 8);
      }
      return NULL;
    }
    case Wimp_CreateWindow: {
      const int32_t *b = (const int32_t *)r[1];

      for (int i = 0; i < WINDOWS; i++)
        if (!windows[i].used) {
          memset(&windows[i], 0, sizeof windows[i]);
          windows[i].used = true;
          windows[i].handle = next_window += 4;
          windows[i].task = me;
          memcpy(&windows[i].state[1], b, 4 * 7);
          fake_windows_live++;
          if (out[0] != NULL)
            *out[0] = windows[i].handle;
          return NULL;
        }
      return &err_bad;
    }
    case Wimp_DeleteWindow: {
      int32_t h = *(const int32_t *)r[1];

      if ((w = window_find(h)) == NULL || w->task != me)
        return &err_bad;
      if (h == menu_root)
        menu_root = -1, menu_owner = -1;
      if (h == caret_window)
        caret_window = -1;
      w->used = false;
      fake_windows_live--;
      return NULL;
    }
    case Wimp_OpenWindow: {
      const int32_t *b = (const int32_t *)r[1];

      if ((w = window_find(b[0])) == NULL)
        return &err_bad;
      memcpy(w->state, b, 4 * 8);
      w->state[8] = 1 << 16;
      return NULL;
    }
    case Wimp_CloseWindow:
      if ((w = window_find(*(const int32_t *)r[1])) == NULL)
        return &err_bad;
      w->state[8] = 0;
      return NULL;
    case Wimp_GetWindowState: {
      int32_t *b = (int32_t *)r[1];

      if ((w = window_find(b[0])) == NULL)
        return &err_bad;
      memcpy(&b[1], &w->state[1], 4 * 8);
      return NULL;
    }
    case Wimp_GetWindowOutline: {
      int32_t *b = (int32_t *)r[1];

      if ((w = window_find(b[0])) == NULL)
        return &err_bad;
      memcpy(&b[1], &w->state[1], 4 * 4);
      return NULL;
    }
    case Wimp_SetCaretPosition: {
      int32_t h = (int32_t)r[0];
      window_t *was = window_find(caret_window);

      if (h == caret_window)
        return NULL;
      if (was != NULL) {
        int32_t b[6] = { caret_window, -1, 0, 0, 0, 0 };
        post(was->task, 11, b, 6);
      }
      caret_window = h;
      if ((w = window_find(h)) != NULL) {
        int32_t b[6] = { h, -1, 0, 0, 0, 0 };
        post(w->task, 12, b, 6);
      }
      return NULL;
    }
    case Wimp_CreateMenu:
      if ((int32_t)r[1] == -1) {
        menus_deleted();
        return NULL;
      }
      if (menu_root != -1)
        menus_deleted();
      menu_root = (int32_t)r[1];
      menu_owner = me;
      if ((w = window_find(menu_root)) != NULL)
        w->state[8] = 1 << 16;
      return NULL;
    case Wimp_CreateSubMenu:
      if (menu_owner != me)
        return NULL;
      if ((w = window_find((int32_t)r[1])) != NULL)
        w->state[8] = 1 << 16;
      return NULL;
    case Wimp_Extend:
      if (r[0] == 65)
        return extend65(r, out);
      return NULL;
    case OS_ReadModeVariable:
      if (out[2] != NULL)
        *out[2] = r[1] == 4 || r[1] == 5 ? 1 : r[1] == 11 ? 1919 : r[1] == 12 ? 1079 : 0;
      return NULL;
    default:
      return NULL;
  }
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  long             r[10] = { 0 };
  long            *out[10] = { NULL };
  va_list          ap;
  _kernel_oserror *e;

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      r[i] = va_arg(ap, long);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i)))
      out[i] = va_arg(ap, long *);
  va_end(ap);
  pthread_mutex_lock(&lock);
  e = fake(swi, r, out);
  pthread_mutex_unlock(&lock);
  return e;
}

/* --- osthread on pthreads ---------------------------------------------------- */

typedef struct { void (*entry)(void *); void *arg; } start_t;

static void *trampoline(void *p)
{
  start_t s = *(start_t *)p;

  free(p);
  s.entry(s.arg);
  return NULL;
}

_kernel_oserror *osthread_create(osthread_t *thread, const osthread_attr_t *attr,
                                 void (*entry)(void *), void *arg)
{
  start_t *s = malloc(sizeof *s);

  (void)attr;
  if (s == NULL)
    return &err_bad;
  s->entry = entry;
  s->arg = arg;
  if (pthread_create(&thread->t, NULL, trampoline, s) != 0) {
    free(s);
    return &err_bad;
  }
  return NULL;
}

_kernel_oserror *osthread_join(osthread_t *thread)
{
  pthread_join(thread->t, NULL);
  return NULL;
}

/* The server's records are calloc'd, so its mutexes and conditions are
 * all zeros: a zeroed pthread mutex and condition are the initialised
 * ones on glibc. */
void osmutex_lock(osmutex_t *m) { pthread_mutex_lock(&m->m); }
void osmutex_unlock(osmutex_t *m) { pthread_mutex_unlock(&m->m); }
void oscond_broadcast(oscond_t *c) { pthread_cond_broadcast(&c->c); }

bool oscond_wait(oscond_t *c, osmutex_t *m, int64_t ns)
{
  struct timespec ts;

  if (ns < 0)
    return pthread_cond_wait(&c->c, &m->m) == 0;
  clock_gettime(CLOCK_REALTIME, &ts);
  ts.tv_sec += ns / 1000000000;
  ts.tv_nsec += ns % 1000000000;
  if (ts.tv_nsec >= 1000000000) {
    ts.tv_sec++;
    ts.tv_nsec -= 1000000000;
  }
  return pthread_cond_timedwait(&c->c, &m->m, &ts) == 0;
}
