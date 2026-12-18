/* fakewimp.c: the host test's Wimp (test/host): just enough of the calls
 * c.server makes for its protocol code to run on Linux under the address
 * sanitizer, with real Wayland clients on a real socket.
 *
 * Each task is a thread (as on RISC OS); Wimp_Poll waits on the task's
 * queue.  A commit asking for a frame is answered by FrameDone at once
 * (but wl-framelate's, never),
 * a buffer replaced by BufferRelease, one asking for presentation feedback
 * by Presented; Wimp_SetCaretPosition gives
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
  const char *title;                     /* the block's indirected title */
  int32_t  flags;                        /* the window's flags (offset 28) */
  bool     edged;                        /* wl-edge's presses posted */
} window_t;

/* The module's WaylandServer_Log (c.module): the serial log, here the file
 * $WL_FAKE_SERIAL, so the test can see which lines went there and that
 * none went to the server's standard output (the console, on the board). */
#define WaylandServer_Log 0x81E80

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

static void post(int t, int reason, const int32_t *block, unsigned words);

/* --- a RISC OS program, for the clipboard (Doc.Plans.Wayland 7.6) ----------- *
 *
 * A task with no thread, answered here as its messages are posted: when a
 * task of the server claims the clipboard it pastes it at once (a
 * DataRequest broadcast; the holder's DataSave answered by RAMFetch; each
 * RAMTransmit appended), then copies "RISC OS got: " and what it pasted
 * (its own ClaimEntity), and answers a DataRequest with DataSave and each
 * RAMFetch with Wimp_TransferBlock and RAMTransmit, a buffer of 8 bytes at
 * a time so the server's fetch loops.  The server is built without PIE so
 * its RAM buffer is below 4 GB, where a message's word can name it. */
#define APP_CHUNK 8
static int     app = -1, app_claims;
static char    app_got[4096], app_has[4096];
static size_t  app_got_n, app_has_n, app_sent;
static int32_t app_save_ref, app_fetch_ref, app_request_ref;
static char    app_buffer[APP_CHUNK];

static void app_send(int to, int reason, int32_t *m)
{
  m[1] = tasks[app].handle;
  m[2] = next_ref++;
  if (to < 0) {
    for (int i = 0; i < TASKS; i++)
      if (tasks[i].used && i != app)
        post(i, reason, m, (unsigned)m[0] / 4u);
  } else {
    post(to, reason, m, (unsigned)m[0] / 4u);
  }
}

static int task_index(int32_t h)
{
  for (int i = 0; i < TASKS; i++)
    if (tasks[i].used && tasks[i].handle == h)
      return i;
  return -1;
}

static void app_message(const int32_t *m)
{
  int32_t r[64];
  int     from = task_index(m[1]);

  memset(r, 0, sizeof r);
  switch (m[4]) {
    case 15:                              /* ClaimEntity: paste what was claimed */
      if ((m[5] & 4) == 0 || ++app_claims == 1)
        break;                            /* the first left alone: Wayland to Wayland */
      app_got_n = 0;
      r[0] = 48; r[4] = 16; r[5] = tasks[app].handle; r[6] = -1; r[9] = 4; r[10] = 0xFFF; r[11] = -1;
      app_send(-1, 18, r);
      app_request_ref = r[2];
      break;
    case 1:                               /* DataSave: fetch it by RAM */
      if (m[3] != app_request_ref)
        break;
      r[0] = 28; r[3] = m[2]; r[4] = 6; r[5] = (int32_t)(uintptr_t)app_buffer; r[6] = APP_CHUNK;
      app_send(from, 18, r);
      app_fetch_ref = r[2];
      break;
    case 7:                               /* RAMTransmit: more of it */
      if (m[3] != app_fetch_ref)
        break;
      if (app_got_n + (size_t)m[6] < sizeof app_got) {
        memcpy(app_got + app_got_n, app_buffer, (size_t)m[6]);
        app_got_n += (size_t)m[6];
      }
      if (m[6] == APP_CHUNK) {
        r[0] = 28; r[3] = m[2]; r[4] = 6; r[5] = (int32_t)(uintptr_t)app_buffer; r[6] = APP_CHUNK;
        app_send(from, 18, r);
        app_fetch_ref = r[2];
      } else {
        /* All of it: copied back, prefixed, and the clipboard claimed. */
        app_has_n = (size_t)snprintf(app_has, sizeof app_has, "RISC OS got: %.*s",
                                     (int)app_got_n, app_got);
        fprintf(stderr, "fake Wimp: the RISC OS program pasted \"%.*s\" and copies it back\n",
                (int)app_got_n, app_got);
        r[0] = 24; r[4] = 15; r[5] = 4;
        app_send(-1, 17, r);
      }
      break;
    case 16:                              /* DataRequest: ours to give, by DataSave */
      if ((m[9] & 4) == 0 || app_has_n == 0)
        break;
      r[0] = 64; r[3] = m[2]; r[4] = 1; r[5] = m[5]; r[6] = m[6]; r[9] = (int32_t)app_has_n;
      r[10] = 0xFFF;
      strcpy((char *)&r[11], "Clip");
      app_send(from, 17, r);
      app_save_ref = r[2];
      app_sent = 0;
      break;
    case 6:                               /* RAMFetch: the next part, into their buffer */
      if (m[3] != app_save_ref && m[3] != app_fetch_ref)
        break;
      {
        size_t n = app_has_n - app_sent;

        if (n > (size_t)m[6])
          n = (size_t)m[6];
        memcpy((void *)(uintptr_t)(uint32_t)m[5], app_has + app_sent, n);
        app_sent += n;
        r[0] = 28; r[3] = m[2]; r[4] = 7; r[5] = m[5]; r[6] = (int32_t)n;
        app_send(from, n == (size_t)m[6] ? 18 : 17, r);
        app_fetch_ref = r[2];
        app_save_ref = r[2];
      }
      break;
    default:
      break;
  }
}

static uint32_t now_ms(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

static void post(int t, int reason, const int32_t *block, unsigned words)
{
  task_t *k;

  if (t < 0)
    return;
  k = &tasks[t];
  if (t == app && (reason == 17 || reason == 18)) {
    app_message(block);
    return;
  }
  if (!k->used || k->in - k->out >= QUEUE)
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

/* wl-edge's window (test/clients/wl-edge.c), the first time it is opened:
 * Select pressed and released 1 pixel inside its left edge, then in its
 * middle (the pointer's place 24.8, as the Wimp gives it).  The server
 * should take the first for the Wimp's resize (a drag, said below) and
 * give the client only the second. */
static void edge_events(window_t *w)
{
  if (w->edged || w->title == NULL || strstr(w->title, "wl-edge") == NULL)
    return;
  w->edged = true;
  if (strstr(w->title, "wl-edge-margin") != NULL) {
    /* In its input margin, 5 pixels left of what is shown, then 1 pixel
     * inside: both the client's (the Wimp's margin_at gives the first). */
    surface_event(w, 3, -5 * 256, 50 << 8, 0);       /* SURFACE_ENTER */
    surface_event(w, 6, 0x110, 1, 1);
    surface_event(w, 6, 0x110, 0, 2);
    surface_event(w, 5, 1 << 8, 50 << 8, 3);         /* SURFACE_MOTION */
    surface_event(w, 6, 0x110, 1, 4);
    surface_event(w, 6, 0x110, 0, 5);
    return;
  }
  surface_event(w, 3, 1 << 8, 50 << 8, 0);           /* SURFACE_ENTER */
  surface_event(w, 6, 0x110, 1, 1);                  /* SURFACE_BUTTON down */
  surface_event(w, 6, 0x110, 0, 2);                  /* and up */
  surface_event(w, 3, 100 << 8, 50 << 8, 0);
  surface_event(w, 6, 0x110, 1, 3);
  surface_event(w, 6, 0x110, 0, 4);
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
    case 12:                              /* SetInputMargin (twm) */
      if ((w = window_find((int32_t)r[2])) == NULL)
        return &err_bad;
      fprintf(stderr, "fake Wimp: window &%X input margin %d %d %d %d\n", (unsigned)w->handle,
              (int)r[3], (int)r[4], (int)r[5], (int)r[6]);
      return NULL;
    case 6:                               /* Commit */
      if ((w = window_find((int32_t)r[2])) == NULL)
        return &err_bad;
      if (w->attach_pending) {
        /* The first buffer: the pointer comes in and the wheel turns one
         * notch up, so the server's Enter and Axis are exercised. */
        if (w->current == 0 && w->attached != 0) {
          surface_event(w, 3, 10 << 8, 10 << 8, (int32_t)now_ms());
          surface_event(w, 8, 0, 1, (int32_t)now_ms());
        }
        if (w->current != 0 && w->current != w->attached)
          surface_event(w, 2, w->current, 0, 0);
        w->current = w->attached;
        w->attach_pending = false;
      }
      serial++;
      /* wl-framelate's window: its frames are never answered, as the Wimp
       * missed some (c.server, frame_timer_fired, answers them itself). */
      if ((r[3] & 1) != 0 && !(w->title != NULL && strstr(w->title, "wl-framelate") != NULL))
        surface_event(w, 1, (int32_t)serial, (int32_t)now_ms(), 0);
      if ((r[3] & 2) != 0) {
        /* Presented at once (Doc.Plans.Wayland 12.4), as at a vblank. */
        struct timespec ts;
        uint64_t        ns;
        int32_t         block[8];

        clock_gettime(CLOCK_MONOTONIC, &ts);
        ns = (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
        block[0] = w->handle;
        block[1] = 9;
        block[2] = (int32_t)serial;
        block[3] = (int32_t)serial;
        block[4] = (int32_t)(uint32_t)ns;
        block[5] = (int32_t)(ns >> 32);
        block[6] = 16666666;
        block[7] = 7;
        post(w->task, 64, block, 8);
      }
      if (out[0] != NULL)
        *out[0] = serial;
      return NULL;
    case 8:                               /* SetTaskUser */
      return NULL;
    case 9:                               /* SetViewport (Doc.Plans.Wayland 12.2) */
      return window_find((int32_t)r[2]) != NULL ? NULL : &err_bad;
    case 10:                              /* ImportBO (12.7) */
      fake_buffers_live++;
      if (out[0] != NULL)
        *out[0] = next_buffer++;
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
          if (app < 0) {                  /* the RISC OS program: the next slot */
            for (int a = 0; a < TASKS; a++)
              if (!tasks[a].used) {
                tasks[a].used = true;
                tasks[a].handle = 0x10000 * (a + 1) + 9;
                app = a;
                break;
              }
          }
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
          /* Message_Iconize recorded: no Pinboard here, so it comes back
           * to the sender unanswered (Wimp_EMessageAck). */
          if (reason == 18 && m[4] == 0x400CA && from >= 0)
            post(from, 19, m, (unsigned)(m[0] / 4 > 64 ? 64 : m[0] / 4));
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
          windows[i].title = (const char *)(uintptr_t)(uint32_t)b[18];
          windows[i].flags = b[7];
          if ((b[7] & 0x7F000000) == 0 && (b[7] & (1u << 31)) != 0 &&
              ((uint32_t)b[9] >> 24 & 0x40u) != 0)
            fprintf(stderr, "fake Wimp: window &%X made with no furniture and no border\n",
                    (unsigned)windows[i].handle);
          if ((b[7] & (1 << 26)) != 0 && windows[i].title != NULL)
            fprintf(stderr, "fake Wimp: window &%X made with the title \"%s\"\n",
                    (unsigned)windows[i].handle, windows[i].title);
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
      if (r[2] == 0x4B534154L && (int32_t)r[3] != -1) {   /* "TASK": the nested form */
        window_t *parent = window_find((int32_t)r[3]);

        if (parent == NULL || parent->task != w->task)
          return &err_bad;
        fprintf(stderr, "fake Wimp: window &%X opened as a child of &%X at %d,%d\n",
                (unsigned)w->handle, (unsigned)parent->handle, b[1] - parent->state[1],
                parent->state[4] - b[4]);
      }
      /* New flags (R4 ALF_SETFLAGS): a change of frame (c.server
       * frame_apply) or of the scroll bars. */
      if (r[2] == 0x4B534154L && (r[4] & 1) != 0 &&
          ((uint32_t)b[8] & 0x2F000000u) != ((uint32_t)w->flags & 0x2F000000u))
        fprintf(stderr, "fake Wimp: window &%X given %s\n", (unsigned)w->handle,
                ((uint32_t)b[8] & 0x7F000000u) == 0 ? "no furniture" : "the Wimp's furniture");
      if (r[2] == 0x4B534154L && (r[4] & 1) != 0)
        w->flags = b[8];
      memcpy(w->state, b, 4 * 8);
      w->state[8] = (w->flags & ~0x007F0000) | (1 << 16);
      edge_events(w);
      return NULL;
    }
    case Wimp_CloseWindow:
      if ((w = window_find(*(const int32_t *)r[1])) == NULL)
        return &err_bad;
      w->state[8] = 0;
      if (w->handle == caret_window)
        caret_window = -1;                /* as the Wimp's nocaret: no Lose_Caret */
      return NULL;
    case Wimp_GetCaretPosition: {
      int32_t *b = (int32_t *)r[1];

      memset(b, 0, 6 * 4);
      b[0] = caret_window;
      b[1] = -1;
      return NULL;
    }
    case Wimp_GetWindowState: {
      int32_t *b = (int32_t *)r[1];

      if ((w = window_find(b[0])) == NULL)
        return &err_bad;
      memcpy(&b[1], &w->state[1], 4 * 8);
      if (w->state[8] != 0)
        b[8] = w->state[8];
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
      if ((w = window_find((int32_t)r[1])) != NULL) {
        w->state[8] = 1 << 16;
        fprintf(stderr, "fake Wimp: window &%X opened as a submenu (a nested popup)\n",
                (unsigned)w->handle);
      }
      return NULL;
    case Wimp_DragBox:                     /* a client's move or resize: said */
      fprintf(stderr, "fake Wimp: drag type %d flags &%X\n", ((const int32_t *)r[1])[1],
              r[2] == 0x4B534154L ? (unsigned)r[3] : 0u);
      return NULL;
    case Wimp_SetExtent:                   /* riscos_scroll_v1: nothing to show here */
      return NULL;
    case Wimp_TransferBlock:
      memcpy((void *)(uintptr_t)r[3], (const void *)(uintptr_t)r[1], (size_t)r[4]);
      return NULL;
    case Wimp_Extend:
      if (r[0] == 65)
        return extend65(r, out);
      return NULL;
    case Wimp_ForceRedraw:
      /* The server redraws a title bar when its title changes (c.server,
       * retitle_job): the window whose top is the box's. */
      if (r[0] == -1)
        for (int i = 0; i < WINDOWS; i++)
          if (windows[i].used && windows[i].title != NULL && windows[i].state[4] == (int32_t)r[4] &&
              windows[i].state[1] == (int32_t)r[1])
            fprintf(stderr, "fake Wimp: window &%X retitled \"%s\"\n",
                    (unsigned)windows[i].handle, windows[i].title);
      return NULL;
    case WaylandServer_Log: {
      const char *path = getenv("WL_FAKE_SERIAL");
      FILE       *f = path != NULL ? fopen(path, "a") : NULL;

      if (f != NULL) {
        fprintf(f, "WaylandServer: %s\n", (const char *)(uintptr_t)r[0]);
        fclose(f);
      }
      return NULL;
    }
    case OS_ReadVarVal: {
      /* The variables a test sets (WL_FAKE_VARS: "name value" lines), read
       * at each call, so a client can set them before its window. */
      const char *path = getenv("WL_FAKE_VARS");
      FILE       *f = path != NULL ? fopen(path, "r") : NULL;
      char        line[600];
      size_t      n = strlen((const char *)r[0]);

      if (f == NULL)
        return &err_bad;
      while (fgets(line, sizeof line, f) != NULL) {
        size_t len;

        line[strcspn(line, "\n")] = 0;
        if (strncmp(line, (const char *)r[0], n) != 0 || line[n] != ' ')
          continue;
        len = strlen(line + n + 1);
        if ((long)len > r[2])
          len = (size_t)r[2];
        memcpy((char *)r[1], line + n + 1, len);
        if (out[2] != NULL)
          *out[2] = (long)len;
        fclose(f);
        return NULL;
      }
      fclose(f);
      return &err_bad;
    }
    case Wimp_GetPointerInfo: {
      /* Select held, unless the test's variables say Fake$Buttons. */
      int32_t *b = (int32_t *)r[1];
      const char *path = getenv("WL_FAKE_VARS");
      FILE       *f = path != NULL ? fopen(path, "r") : NULL;
      char        line[100];

      memset(b, 0, 5 * sizeof *b);
      b[2] = 4;
      if (f != NULL) {
        while (fgets(line, sizeof line, f) != NULL)
          if (strncmp(line, "Fake$Buttons ", 13) == 0)
            b[2] = atoi(line + 13);
        fclose(f);
      }
      return NULL;
    }
    /* OS_Process 25 (LoginSession), fast user switching (c.server's
     * frame callbacks while hidden): the server's own session is
     * WL_FAKE_SESSION (unset: 0, never hidden); the session shown is the
     * number in the file WL_FAKE_SHOWN names, which wl-frames --test
     * writes to play a switch to another person and back. */
    case OS_Process:
      if (r[0] == 25 && out[0] != NULL) {
        long        v = 0;
        const char *own = getenv("WL_FAKE_SESSION"), *path = getenv("WL_FAKE_SHOWN");

        if (r[1] == 0 && own != NULL)
          v = atol(own);
        else if (r[1] == -1 && path != NULL) {
          FILE *f = fopen(path, "r");

          if (f != NULL) {
            if (fscanf(f, "%ld", &v) != 1)
              v = 0;
            fclose(f);
          }
        }
        *out[0] = v;
      }
      return NULL;
    /* OS_Descriptor 43 (DeviceSources, c.ext gpu_source): no more
     * sources, so no GPU. */
    case OS_Descriptor:
      if (r[0] == 43 && out[0] != NULL)
        *out[0] = -1;
      return NULL;
    /* OS_Byte 71, 127, the alphabet: WL_FAKE_ALPHABET (unset: 101,
     * Latin1), so that the test runs under UTF8 (111) too. */
    case OS_Byte:
      if (r[0] == 71 && r[1] == 127 && out[1] != NULL) {
        const char *a = getenv("WL_FAKE_ALPHABET");

        *out[1] = a != NULL ? atol(a) : 101;
      }
      return NULL;
    /* Wimp_ReadSysInfo 20, the tasks one by one: R5 bit 1 for the RISC OS
     * program when WL_FAKE_TRANSLATED is set (a translated 32-bit program,
     * which reads and writes Latin-1 whatever the alphabet). */
    case Wimp_ReadSysInfo:
      if (r[0] == 20) {
        long k = r[1];

        if (out[0] != NULL)
          *out[0] = 0;
        for (int i = 0; i < TASKS; i++) {
          if (!tasks[i].used || k-- > 0)
            continue;
          if (out[0] != NULL)
            *out[0] = 1;
          if (out[2] != NULL)
            *out[2] = tasks[i].handle;
          if (out[5] != NULL)
            *out[5] = i == app && getenv("WL_FAKE_TRANSLATED") != NULL ? 2 : 0;
          break;
        }
      }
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

/* --- c.xwm: no Xwayland on the host, so the window manager is absent ------ */

#include "xwm.h"
#include "appmenu.h"
#include "portal.h"

void xwm_init(struct wl_display *display, const char *runtime, uint32_t uid, int first,
              bool publish)
{
  (void)display;
  (void)runtime;
  (void)uid;
  (void)first;
  (void)publish;
}

bool xwm_is_xwayland(struct wl_client *client)
{
  (void)client;
  return false;
}

void xwm_surface_created(surface_t *s, struct wl_client *client, uint32_t id)
{
  (void)s;
  (void)client;
  (void)id;
}

void xwm_surface_gone(xwin_t *w) { (void)w; }
void xwm_client_gone(struct wl_client *client) { (void)client; }
void xwm_moved(xwin_t *w, int32_t x, int32_t y) { (void)w; (void)x; (void)y; }
void xwm_resized(xwin_t *w, int32_t width, int32_t height) { (void)w; (void)width; (void)height; }
void xwm_close(xwin_t *w) { (void)w; }
void xwm_focus(xwin_t *w) { (void)w; }

/* The app menus and the file portal (c.appmenu, c.portal), not run here:
 * stubs, as xwm's are above. */
uint32_t xwm_id(const xwin_t *w) { (void)w; return 0; }
void appmenu_init(struct wl_display *display, const char *runtime, uint32_t uid)
{ (void)display; (void)runtime; (void)uid; }
void appmenu_client_added(void) {}
bool appmenu_press(client_t *c, struct wl_resource *surface, uint32_t xid)
{ (void)c; (void)surface; (void)xid; return false; }
bool appmenu_menu_select(client_t *c, const int32_t *b) { (void)c; (void)b; return false; }
void appmenu_client_gone(client_t *c) { (void)c; }
bool portal_click(client_t *c, const int32_t *b) { (void)c; (void)b; return false; }
bool portal_drag_end(client_t *c, const int32_t *b) { (void)c; (void)b; return false; }
bool portal_key(client_t *c, const int32_t *b) { (void)c; (void)b; return false; }
bool portal_close(client_t *c, const int32_t *b) { (void)c; (void)b; return false; }
bool portal_message(client_t *c, uint32_t reason, const int32_t *m)
{ (void)c; (void)reason; (void)m; return false; }
void portal_client_gone(client_t *c) { (void)c; }
bool portal_window(int32_t window) { (void)window; return false; }
bool portal_ro_to_posix(const char *ro, char *out, size_t size) { (void)ro; (void)out; (void)size; return false; }
bool portal_posix_to_ro(const char *px, char *out, size_t size) { (void)px; (void)out; (void)size; return false; }
void portal_uri_of(const char *px, char *out, size_t size) { (void)px; if (size > 0) out[0] = 0; }
