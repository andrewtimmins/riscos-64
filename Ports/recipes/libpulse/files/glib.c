/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* libpulse-mainloop-glib: the PulseAudio main loop interface as one GLib
 * GSource on a GMainContext, so a GTK program's own loop runs libpulse's
 * events.  RiscOS-64's own, from the interface's documentation. */

#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pulse.h"

typedef struct pa_glib_mainloop pa_glib_mainloop;

struct pa_io_event {
  pa_glib_mainloop        *g;
  struct pa_io_event      *next;
  int                      dead;
  GPollFD                  pfd;
  int                      polled;
  pa_io_event_cb_t         cb;
  pa_io_event_destroy_cb_t destroy;
  void                    *userdata;
};

struct pa_time_event {
  pa_glib_mainloop          *g;
  struct pa_time_event      *next;
  int                        dead, enabled;
  pa_usec_t                  when;
  struct timeval             tv;
  pa_time_event_cb_t         cb;
  pa_time_event_destroy_cb_t destroy;
  void                      *userdata;
};

struct pa_defer_event {
  pa_glib_mainloop           *g;
  struct pa_defer_event      *next;
  int                         dead, enabled;
  pa_defer_event_cb_t         cb;
  pa_defer_event_destroy_cb_t destroy;
  void                       *userdata;
};

struct pa_glib_mainloop {
  GSource          source;
  pa_mainloop_api  api;
  GMainContext    *context;
  pa_io_event     *ios;
  pa_time_event   *times;
  pa_defer_event  *defers;
  int              n_dead;
};

static pa_usec_t deadline(const struct timeval *tv)
{
  pa_usec_t t = (pa_usec_t)tv->tv_sec * PA_USEC_PER_SEC + (pa_usec_t)(tv->tv_usec & ~PA_TIMEVAL_RTCLOCK);
  struct timeval now;
  pa_usec_t wall;
  if (tv->tv_usec & PA_TIMEVAL_RTCLOCK)
    return t;
  gettimeofday(&now, NULL);
  wall = (pa_usec_t)now.tv_sec * PA_USEC_PER_SEC + (pa_usec_t)now.tv_usec;
  return t > wall ? pa_rtclock_now() + (t - wall) : pa_rtclock_now();
}

static gushort to_glib(pa_io_event_flags_t f)
{
  return (gushort)(((f & PA_IO_EVENT_INPUT) ? G_IO_IN : 0) | ((f & PA_IO_EVENT_OUTPUT) ? G_IO_OUT : 0) |
                   G_IO_HUP | G_IO_ERR);
}

static pa_io_event *g_io_new(pa_mainloop_api *a, int fd, pa_io_event_flags_t events, pa_io_event_cb_t cb,
                             void *userdata)
{
  pa_glib_mainloop *g = a->userdata;
  pa_io_event *e = pa_xmalloc0(sizeof *e);
  e->g = g;
  e->pfd.fd = fd;
  e->pfd.events = to_glib(events);
  e->cb = cb;
  e->userdata = userdata;
  g_source_add_poll(&g->source, &e->pfd);
  e->polled = 1;
  e->next = g->ios;
  g->ios = e;
  return e;
}

static void g_io_enable(pa_io_event *e, pa_io_event_flags_t events)
{
  e->pfd.events = to_glib(events);
}

static void g_io_free(pa_io_event *e)
{
  if (e->dead)
    return;
  e->dead = 1;
  e->g->n_dead++;
  if (e->polled) {
    g_source_remove_poll(&e->g->source, &e->pfd);
    e->polled = 0;
  }
  if (e->destroy)
    e->destroy(&e->g->api, e, e->userdata);
}

static void g_io_set_destroy(pa_io_event *e, pa_io_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static pa_time_event *g_time_new(pa_mainloop_api *a, const struct timeval *tv, pa_time_event_cb_t cb,
                                 void *userdata)
{
  pa_glib_mainloop *g = a->userdata;
  pa_time_event *e = pa_xmalloc0(sizeof *e);
  e->g = g;
  e->cb = cb;
  e->userdata = userdata;
  e->enabled = tv != NULL;
  if (tv != NULL) {
    e->tv = *tv;
    e->when = deadline(tv);
  }
  e->next = g->times;
  g->times = e;
  if (g->context)
    g_main_context_wakeup(g->context);
  return e;
}

static void g_time_restart(pa_time_event *e, const struct timeval *tv)
{
  e->enabled = tv != NULL;
  if (tv != NULL) {
    e->tv = *tv;
    e->when = deadline(tv);
  }
  if (e->g->context)
    g_main_context_wakeup(e->g->context);
}

static void g_time_free(pa_time_event *e)
{
  if (e->dead)
    return;
  e->dead = 1;
  e->enabled = 0;
  e->g->n_dead++;
  if (e->destroy)
    e->destroy(&e->g->api, e, e->userdata);
}

static void g_time_set_destroy(pa_time_event *e, pa_time_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static pa_defer_event *g_defer_new(pa_mainloop_api *a, pa_defer_event_cb_t cb, void *userdata)
{
  pa_glib_mainloop *g = a->userdata;
  pa_defer_event *e = pa_xmalloc0(sizeof *e);
  e->g = g;
  e->cb = cb;
  e->userdata = userdata;
  e->enabled = 1;
  e->next = g->defers;
  g->defers = e;
  if (g->context)
    g_main_context_wakeup(g->context);
  return e;
}

static void g_defer_enable(pa_defer_event *e, int b)
{
  e->enabled = b;
  if (b && e->g->context)
    g_main_context_wakeup(e->g->context);
}

static void g_defer_free(pa_defer_event *e)
{
  if (e->dead)
    return;
  e->dead = 1;
  e->enabled = 0;
  e->g->n_dead++;
  if (e->destroy)
    e->destroy(&e->g->api, e, e->userdata);
}

static void g_defer_set_destroy(pa_defer_event *e, pa_defer_event_destroy_cb_t cb)
{
  e->destroy = cb;
}

static void g_quit(pa_mainloop_api *a, int retval)
{
  (void)a;
  (void)retval;                           /* a GLib loop is the program's to stop */
}

static void collect(pa_glib_mainloop *g)
{
  pa_io_event **i;
  pa_time_event **t;
  pa_defer_event **d;
  if (g->n_dead == 0)
    return;
  for (i = &g->ios; *i;) {
    pa_io_event *e = *i;
    if (e->dead) { *i = e->next; pa_xfree(e); } else i = &e->next;
  }
  for (t = &g->times; *t;) {
    pa_time_event *e = *t;
    if (e->dead) { *t = e->next; pa_xfree(e); } else t = &e->next;
  }
  for (d = &g->defers; *d;) {
    pa_defer_event *e = *d;
    if (e->dead) { *d = e->next; pa_xfree(e); } else d = &e->next;
  }
  g->n_dead = 0;
}

static gboolean src_prepare(GSource *source, gint *timeout)
{
  pa_glib_mainloop *g = (pa_glib_mainloop *)source;
  pa_usec_t soonest = PA_USEC_INVALID, now;
  if (getenv("RISCOS_PULSE_DEBUG"))
    fprintf(stderr, "libpulse: glib prepare\n");
  collect(g);
  for (pa_defer_event *e = g->defers; e; e = e->next)
    if (e->enabled && !e->dead) {
      *timeout = 0;
      return TRUE;
    }
  for (pa_time_event *e = g->times; e; e = e->next)
    if (e->enabled && !e->dead && e->when < soonest)
      soonest = e->when;
  if (soonest == PA_USEC_INVALID) {
    *timeout = -1;
    return FALSE;
  }
  now = pa_rtclock_now();
  if (soonest <= now) {
    *timeout = 0;
    return TRUE;
  }
  *timeout = (gint)((soonest - now + 999) / 1000);
  return FALSE;
}

static gboolean src_check(GSource *source)
{
  pa_glib_mainloop *g = (pa_glib_mainloop *)source;
  if (getenv("RISCOS_PULSE_DEBUG"))
    for (pa_io_event *e = g->ios; e; e = e->next)
      fprintf(stderr, "libpulse: glib check fd %d events %x revents %x dead %d\n", e->pfd.fd, e->pfd.events, e->pfd.revents, e->dead);
  pa_usec_t now = pa_rtclock_now();
  for (pa_defer_event *e = g->defers; e; e = e->next)
    if (e->enabled && !e->dead)
      return TRUE;
  for (pa_time_event *e = g->times; e; e = e->next)
    if (e->enabled && !e->dead && e->when <= now)
      return TRUE;
  for (pa_io_event *e = g->ios; e; e = e->next)
    if (!e->dead && e->pfd.revents)
      return TRUE;
  return FALSE;
}

static gboolean src_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
  pa_glib_mainloop *g = (pa_glib_mainloop *)source;
  pa_usec_t now;
  (void)callback;
  (void)user_data;
  if (getenv("RISCOS_PULSE_DEBUG"))
    fprintf(stderr, "libpulse: glib dispatch\n");
  for (pa_defer_event *e = g->defers; e; e = e->next)
    if (e->enabled && !e->dead)
      e->cb(&g->api, e, e->userdata);
  now = pa_rtclock_now();
  for (pa_time_event *e = g->times; e; e = e->next)
    if (e->enabled && !e->dead && e->when <= now) {
      struct timeval tv = e->tv;
      e->enabled = 0;
      e->cb(&g->api, e, &tv, e->userdata);
    }
  for (pa_io_event *e = g->ios; e; e = e->next)
    if (!e->dead && e->pfd.revents) {
      gushort r = e->pfd.revents;
      e->pfd.revents = 0;
      e->cb(&g->api, e, e->pfd.fd,
            (pa_io_event_flags_t)(((r & G_IO_IN) ? PA_IO_EVENT_INPUT : 0) | ((r & G_IO_OUT) ? PA_IO_EVENT_OUTPUT : 0) |
                                  ((r & G_IO_HUP) ? PA_IO_EVENT_HANGUP : 0) | ((r & G_IO_ERR) ? PA_IO_EVENT_ERROR : 0)),
            e->userdata);
    }
  return TRUE;
}

static void src_finalize(GSource *source)
{
  (void)source;
}

static GSourceFuncs source_funcs = { src_prepare, src_check, src_dispatch, src_finalize, NULL, NULL };

static const pa_mainloop_api glib_api = {
  NULL, g_io_new, g_io_enable, g_io_free, g_io_set_destroy, g_time_new, g_time_restart, g_time_free,
  g_time_set_destroy, g_defer_new, g_defer_enable, g_defer_free, g_defer_set_destroy, g_quit
};

EXPORT pa_glib_mainloop *pa_glib_mainloop_new(GMainContext *c)
{
  pa_glib_mainloop *g = (pa_glib_mainloop *)g_source_new(&source_funcs, sizeof(pa_glib_mainloop));
  g->context = c != NULL ? g_main_context_ref(c) : g_main_context_ref(g_main_context_default());
  g->api = glib_api;
  g->api.userdata = g;
  g->ios = NULL;
  g->times = NULL;
  g->defers = NULL;
  g->n_dead = 0;
  g_source_set_priority(&g->source, G_PRIORITY_DEFAULT);
  g_source_set_can_recurse(&g->source, FALSE);
  g_source_attach(&g->source, g->context);
  return g;
}

EXPORT void pa_glib_mainloop_free(pa_glib_mainloop *g)
{
  for (pa_io_event *e = g->ios; e; e = e->next)
    g_io_free(e);
  for (pa_time_event *e = g->times; e; e = e->next)
    g_time_free(e);
  for (pa_defer_event *e = g->defers; e; e = e->next)
    g_defer_free(e);
  collect(g);
  g_source_destroy(&g->source);
  g_main_context_unref(g->context);
  g_source_unref(&g->source);
}

EXPORT pa_mainloop_api *pa_glib_mainloop_get_api(pa_glib_mainloop *g)
{
  return &g->api;
}
