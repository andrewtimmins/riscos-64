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

/* libpulse-simple: the blocking pa_simple interface, on libpulse's own
 * threaded main loop, context and stream (so on SoundStream): playback,
 * and recording from a SoundStream sound input.  RiscOS-64's own, from the interface's documentation. */

#include <string.h>

#include "pulse.h"

typedef struct pa_threaded_mainloop pa_threaded_mainloop;
pa_threaded_mainloop *pa_threaded_mainloop_new(void);
int  pa_threaded_mainloop_start(pa_threaded_mainloop *m);
void pa_threaded_mainloop_stop(pa_threaded_mainloop *m);
void pa_threaded_mainloop_free(pa_threaded_mainloop *m);
void pa_threaded_mainloop_lock(pa_threaded_mainloop *m);
void pa_threaded_mainloop_unlock(pa_threaded_mainloop *m);
void pa_threaded_mainloop_wait(pa_threaded_mainloop *m);
void pa_threaded_mainloop_signal(pa_threaded_mainloop *m, int wait_for_accept);
pa_mainloop_api *pa_threaded_mainloop_get_api(pa_threaded_mainloop *m);
pa_context *pa_context_new(pa_mainloop_api *mainloop, const char *name);
int  pa_context_connect(pa_context *c, const char *server, int flags, const pa_spawn_api *api);
void pa_context_disconnect(pa_context *c);
void pa_context_unref(pa_context *c);
int  pa_context_errno(const pa_context *c);
pa_context_state_t pa_context_get_state(const pa_context *c);
void pa_context_set_state_callback(pa_context *c, pa_context_notify_cb_t cb, void *userdata);
pa_stream *pa_stream_new(pa_context *c, const char *name, const pa_sample_spec *ss, const pa_channel_map *map);
int  pa_stream_connect_playback(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags,
                                const pa_cvolume *volume, pa_stream *sync_stream);
int  pa_stream_disconnect(pa_stream *s);
void pa_stream_unref(pa_stream *s);
pa_stream_state_t pa_stream_get_state(const pa_stream *s);
void pa_stream_set_state_callback(pa_stream *s, pa_stream_notify_cb_t cb, void *userdata);
void pa_stream_set_write_callback(pa_stream *s, pa_stream_request_cb_t cb, void *userdata);
void pa_stream_set_read_callback(pa_stream *s, pa_stream_request_cb_t cb, void *userdata);
int  pa_stream_connect_record(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags);
int  pa_stream_peek(pa_stream *s, const void **data, size_t *nbytes);
int  pa_stream_drop(pa_stream *s);
void pa_stream_set_latency_update_callback(pa_stream *s, pa_stream_notify_cb_t cb, void *userdata);
size_t pa_stream_writable_size(const pa_stream *s);
int  pa_stream_write(pa_stream *s, const void *data, size_t nbytes, pa_free_cb_t free_cb, int64_t offset,
                     pa_seek_mode_t seek);
pa_operation *pa_stream_drain(pa_stream *s, pa_stream_success_cb_t cb, void *userdata);
pa_operation *pa_stream_flush(pa_stream *s, pa_stream_success_cb_t cb, void *userdata);
int  pa_stream_get_latency(pa_stream *s, pa_usec_t *r_usec, int *negative);
pa_operation_state_t pa_operation_get_state(const pa_operation *o);
void pa_operation_unref(pa_operation *o);

typedef struct pa_simple {
  pa_threaded_mainloop *m;
  pa_context           *c;
  pa_stream            *s;
  int                   op_success;
  const void           *read_data;        /* a fragment peeked, not all read */
  size_t                read_length, read_index;
} pa_simple;

static void context_state(pa_context *c, void *userdata)
{
  (void)c;
  pa_threaded_mainloop_signal(((pa_simple *)userdata)->m, 0);
}

static void stream_state(pa_stream *s, void *userdata)
{
  (void)s;
  pa_threaded_mainloop_signal(((pa_simple *)userdata)->m, 0);
}

static void stream_request(pa_stream *s, size_t n, void *userdata)
{
  (void)s;
  (void)n;
  pa_threaded_mainloop_signal(((pa_simple *)userdata)->m, 0);
}

static void success(pa_stream *s, int ok, void *userdata)
{
  pa_simple *p = userdata;
  (void)s;
  p->op_success = ok;
  pa_threaded_mainloop_signal(p->m, 0);
}

static int stream_good(pa_simple *p, int *rerror)
{
  if (pa_context_get_state(p->c) != PA_CONTEXT_READY || pa_stream_get_state(p->s) != PA_STREAM_READY) {
    if (rerror)
      *rerror = pa_context_errno(p->c) ? pa_context_errno(p->c) : PA_ERR_BADSTATE;
    return 0;
  }
  return 1;
}

EXPORT void pa_simple_free(pa_simple *p)
{
  if (p == NULL)
    return;
  if (p->m != NULL)
    pa_threaded_mainloop_stop(p->m);
  if (p->s != NULL)
    pa_stream_unref(p->s);
  if (p->c != NULL) {
    pa_context_disconnect(p->c);
    pa_context_unref(p->c);
  }
  if (p->m != NULL)
    pa_threaded_mainloop_free(p->m);
  pa_xfree(p);
}

EXPORT pa_simple *pa_simple_new(const char *server, const char *name, pa_stream_direction_t dir,
                                const char *dev, const char *stream_name, const pa_sample_spec *ss,
                                const pa_channel_map *map, const pa_buffer_attr *attr, int *rerror)
{
  pa_simple *p;
  int error = PA_ERR_INTERNAL;

  if (dir != PA_STREAM_PLAYBACK && dir != PA_STREAM_RECORD) {
    if (rerror)
      *rerror = PA_ERR_NOTSUPPORTED;
    return NULL;
  }
  if (ss == NULL || !pa_sample_spec_valid(ss)) {
    if (rerror)
      *rerror = PA_ERR_INVALID;
    return NULL;
  }
  p = pa_xmalloc0(sizeof *p);
  if ((p->m = pa_threaded_mainloop_new()) == NULL ||
      (p->c = pa_context_new(pa_threaded_mainloop_get_api(p->m), name)) == NULL)
    goto fail;
  pa_context_set_state_callback(p->c, context_state, p);
  if (pa_context_connect(p->c, server, 0, NULL) < 0) {
    error = pa_context_errno(p->c);
    goto fail;
  }
  pa_threaded_mainloop_lock(p->m);
  if (pa_threaded_mainloop_start(p->m) < 0)
    goto unlock_fail;
  for (;;) {
    pa_context_state_t st = pa_context_get_state(p->c);
    if (st == PA_CONTEXT_READY)
      break;
    if (st == PA_CONTEXT_FAILED || st == PA_CONTEXT_TERMINATED) {
      error = pa_context_errno(p->c);
      goto unlock_fail;
    }
    pa_threaded_mainloop_wait(p->m);
  }
  if ((p->s = pa_stream_new(p->c, stream_name, ss, map)) == NULL) {
    error = pa_context_errno(p->c);
    goto unlock_fail;
  }
  pa_stream_set_state_callback(p->s, stream_state, p);
  pa_stream_set_write_callback(p->s, stream_request, p);
  pa_stream_set_read_callback(p->s, stream_request, p);
  if ((dir == PA_STREAM_PLAYBACK
         ? pa_stream_connect_playback(p->s, dev, attr, PA_STREAM_ADJUST_LATENCY, NULL, NULL)
         : pa_stream_connect_record(p->s, dev, attr, PA_STREAM_ADJUST_LATENCY)) < 0) {
    error = pa_context_errno(p->c);
    goto unlock_fail;
  }
  for (;;) {
    pa_stream_state_t st = pa_stream_get_state(p->s);
    if (st == PA_STREAM_READY)
      break;
    if (st == PA_STREAM_FAILED || st == PA_STREAM_TERMINATED) {
      error = pa_context_errno(p->c);
      goto unlock_fail;
    }
    pa_threaded_mainloop_wait(p->m);
  }
  pa_threaded_mainloop_unlock(p->m);
  return p;

unlock_fail:
  pa_threaded_mainloop_unlock(p->m);
fail:
  if (rerror)
    *rerror = error ? error : PA_ERR_INTERNAL;
  pa_simple_free(p);
  return NULL;
}

EXPORT int pa_simple_write(pa_simple *p, const void *data, size_t bytes, int *rerror)
{
  const uint8_t *d = data;
  pa_threaded_mainloop_lock(p->m);
  while (bytes > 0) {
    size_t n;
    if (!stream_good(p, rerror)) {
      pa_threaded_mainloop_unlock(p->m);
      return -1;
    }
    while ((n = pa_stream_writable_size(p->s)) == 0)
      pa_threaded_mainloop_wait(p->m);
    if (n == (size_t)-1) {
      if (rerror)
        *rerror = pa_context_errno(p->c);
      pa_threaded_mainloop_unlock(p->m);
      return -1;
    }
    if (n > bytes)
      n = bytes;
    if (pa_stream_write(p->s, d, n, NULL, 0, PA_SEEK_RELATIVE) < 0) {
      if (rerror)
        *rerror = pa_context_errno(p->c);
      pa_threaded_mainloop_unlock(p->m);
      return -1;
    }
    d += n;
    bytes -= n;
  }
  pa_threaded_mainloop_unlock(p->m);
  return 0;
}

static int run_op(pa_simple *p, pa_operation *(*fn)(pa_stream *, pa_stream_success_cb_t, void *), int *rerror)
{
  pa_operation *o;
  pa_threaded_mainloop_lock(p->m);
  if (!stream_good(p, rerror) || (o = fn(p->s, success, p)) == NULL) {
    if (rerror && stream_good(p, NULL))
      *rerror = pa_context_errno(p->c);
    pa_threaded_mainloop_unlock(p->m);
    return -1;
  }
  p->op_success = 0;
  while (pa_operation_get_state(o) == PA_OPERATION_RUNNING)
    pa_threaded_mainloop_wait(p->m);
  pa_operation_unref(o);
  pa_threaded_mainloop_unlock(p->m);
  if (!p->op_success) {
    if (rerror)
      *rerror = pa_context_errno(p->c);
    return -1;
  }
  return 0;
}

EXPORT int pa_simple_drain(pa_simple *p, int *rerror)
{
  return run_op(p, pa_stream_drain, rerror);
}

EXPORT int pa_simple_flush(pa_simple *p, int *rerror)
{
  return run_op(p, pa_stream_flush, rerror);
}

/* Blocks until bytes have been read, a fragment at a time, keeping any
 * part of a fragment left over for the next call. */
EXPORT int pa_simple_read(pa_simple *p, void *data, size_t bytes, int *rerror)
{
  uint8_t *d = data;
  pa_threaded_mainloop_lock(p->m);
  while (bytes > 0) {
    const void *frag;
    size_t      n;
    if (!stream_good(p, rerror)) {
      pa_threaded_mainloop_unlock(p->m);
      return -1;
    }
    if (p->read_data == NULL) {
      if (pa_stream_peek(p->s, &p->read_data, &p->read_length) < 0) {
        if (rerror)
          *rerror = pa_context_errno(p->c);
        pa_threaded_mainloop_unlock(p->m);
        return -1;
      }
      if (p->read_data == NULL) {
        pa_threaded_mainloop_wait(p->m);
        continue;
      }
      p->read_index = 0;
    }
    frag = (const uint8_t *)p->read_data + p->read_index;
    n = p->read_length - p->read_index < bytes ? p->read_length - p->read_index : bytes;
    memcpy(d, frag, n);
    d += n;
    bytes -= n;
    p->read_index += n;
    if (p->read_index == p->read_length) {
      p->read_data = NULL;
      p->read_length = p->read_index = 0;
      pa_stream_drop(p->s);
    }
  }
  pa_threaded_mainloop_unlock(p->m);
  return 0;
}

EXPORT pa_usec_t pa_simple_get_latency(pa_simple *p, int *rerror)
{
  pa_usec_t t = 0;
  int neg = 0;
  pa_threaded_mainloop_lock(p->m);
  if (!stream_good(p, rerror) || pa_stream_get_latency(p->s, &t, &neg) < 0) {
    pa_threaded_mainloop_unlock(p->m);
    if (rerror)
      *rerror = pa_context_errno(p->c);
    return (pa_usec_t)-1;
  }
  pa_threaded_mainloop_unlock(p->m);
  return neg ? 0 : t;
}
