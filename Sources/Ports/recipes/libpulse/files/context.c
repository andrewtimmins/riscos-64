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

/* pa_context and pa_operation, with no server (Doc.Plans.LinuxBinaries
 * 6.2): "connecting" only checks that SharedSound is playing, and the
 * server a program sees is described from RISC OS itself: one sink,
 * "riscos", at SharedSound's rate, whose volume and mute are
 * SoundControl's system mixer (the machine's volume, as the keys and
 * Configure set it); its monitor source, which cannot be recorded from;
 * a source for each of SoundStream's sound inputs (Doc.Plans.AudioInput
 * 3), the default one SoundStream's default, their level and mute its
 * own; this program's own streams as the sink inputs.  Every answer is
 * given in the program's main loop, never inside the call, as a server's
 * would be.  Written from the interface's documentation; RiscOS-64's own. */

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pulse.h"

#define SINK_NAME     "riscos"
#define MONITOR_NAME  "riscos.monitor"
#define SINK_LATENCY  (40 * PA_USEC_PER_MSEC)   /* SoundDMA's ring ahead of the speaker */

typedef struct pa_source_info {
  const char     *name;
  uint32_t        index;
  const char     *description;
  pa_sample_spec  sample_spec;
  pa_channel_map  channel_map;
  uint32_t        owner_module;
  pa_cvolume      volume;
  int             mute;
  uint32_t        monitor_of_sink;
  const char     *monitor_of_sink_name;
  pa_usec_t       latency;
  const char     *driver;
  int             flags;
  pa_proplist    *proplist;
  pa_usec_t       configured_latency;
  pa_volume_t     base_volume;
  int             state;
  uint32_t        n_volume_steps;
  uint32_t        card;
  uint32_t        n_ports;
  void          **ports;
  void           *active_port;
  uint8_t         n_formats;
  pa_format_info **formats;
} pa_source_info;

typedef void (*pa_source_info_cb_t)(pa_context *c, const pa_source_info *i, int eol, void *userdata);

typedef enum { RUN_SUCCESS, RUN_FAIL, RUN_SERVER, RUN_SINK, RUN_SOURCE, RUN_SINK_INPUT,
               RUN_CLIENT, RUN_EMPTY, RUN_INDEX_FAIL, RUN_STREAM } run_t;

struct pa_operation {
  int                      ref;
  pa_operation_state_t     state;
  pa_context              *c;
  pa_stream               *s;
  void                    *cb;
  void                    *userdata;
  pa_operation_notify_cb_t state_cb;
  void                    *state_userdata;
  run_t                    run;
  uint32_t                 idx;           /* an index asked for, or PA_INVALID_INDEX */
  char                    *name;          /* a name asked for */
  int                      list;          /* a whole list */
  int                      error;         /* for RUN_FAIL */
  struct pa_operation     *next;          /* the context's queue */
  int                      queued;
};

struct pa_context {
  int                       ref;
  pa_mainloop_api          *api;
  pa_context_state_t        state;
  int                       error;
  char                     *name;
  pa_proplist              *proplist;
  pa_context_notify_cb_t    state_cb;
  void                     *state_userdata;
  pa_context_subscribe_cb_t subscribe_cb;
  void                     *subscribe_userdata;
  pa_context_event_cb_t     event_cb;
  void                     *event_userdata;
  unsigned                  subscribed;
  pa_stream                *streams;
  pa_operation             *queue, *queue_end;
  pa_defer_event           *run_event;
  pa_defer_event           *connect_event;
  int                       wake[2];
  pa_io_event              *wake_event;
  int                       connect_step;
};

static void set_state(pa_context *c, pa_context_state_t st);

/* --- operations ------------------------------------------------------------------ */

static void run_queue(pa_mainloop_api *a, pa_defer_event *e, void *userdata);

static void op_set_state(pa_operation *o, pa_operation_state_t st)
{
  if (o->state != PA_OPERATION_RUNNING)
    return;
  o->state = st;
  if (o->state_cb)
    o->state_cb(o, o->state_userdata);
}

EXPORT pa_operation *pa_operation_ref(pa_operation *o)
{
  o->ref++;
  return o;
}

EXPORT void pa_operation_unref(pa_operation *o)
{
  if (o == NULL || --o->ref > 0)
    return;
  pa_xfree(o->name);
  pa_xfree(o);
}

/* A new operation, queued to run in the main loop (run) or left for the
 * stream to finish (RUN_STREAM).  It has two references: the caller's,
 * and the queue's (dropped when it is done or cancelled). */
static pa_operation *op_new(pa_context *c, pa_stream *s, run_t run, void *cb, void *userdata)
{
  pa_operation *o = pa_xmalloc0(sizeof *o);
  o->ref = 2;
  o->state = PA_OPERATION_RUNNING;
  o->c = c;
  o->s = s;
  o->cb = cb;
  o->userdata = userdata;
  o->run = run;
  o->idx = PA_INVALID_INDEX;
  if (run != RUN_STREAM) {
    o->queued = 1;
    if (c->queue_end != NULL)
      c->queue_end->next = o;
    else
      c->queue = o;
    c->queue_end = o;
    c->api->defer_enable(c->run_event, 1);
    /* Called from a thread other than the loop's (a threaded main loop's
     * program): the loop may be asleep in poll, as it would be waiting
     * for a server's reply; wake it as the reply would. */
    pa__context_wake(c);
  }
  return o;
}

pa_operation *pa__operation_new(pa_context *c, pa_stream *s, void *cb, void *userdata)
{
  return op_new(c, s, RUN_STREAM, cb, userdata);
}

int pa__operation_running(pa_operation *o)
{
  return o->state == PA_OPERATION_RUNNING;
}

void *pa__operation_callback(pa_operation *o, void **userdata)
{
  *userdata = o->userdata;
  return o->cb;
}

void pa__operation_done(pa_operation *o)
{
  if (o->state != PA_OPERATION_RUNNING)
    return;
  op_set_state(o, PA_OPERATION_DONE);
  pa_operation_unref(o);
}

EXPORT void pa_operation_cancel(pa_operation *o)
{
  if (o->state != PA_OPERATION_RUNNING)
    return;
  op_set_state(o, PA_OPERATION_CANCELLED);
  if (!o->queued)
    pa_operation_unref(o);                /* a stream's: the queue's reference */
  /* A queued one is dropped by run_queue, which sees it cancelled. */
}

EXPORT pa_operation_state_t pa_operation_get_state(const pa_operation *o)
{
  return o->state;
}

EXPORT void pa_operation_set_state_callback(pa_operation *o, pa_operation_notify_cb_t cb, void *userdata)
{
  o->state_cb = cb;
  o->state_userdata = userdata;
}

/* --- what the server would say ------------------------------------------------- */

static uint32_t rate_now(void)
{
  uint32_t r = pa__output_rate();
  return r ? r : 48000;
}

static void fill_sink(pa_sink_info *i, pa_proplist *pl, pa_format_info *f, pa_format_info **fl)
{
  pa_volume_t v = PA_VOLUME_NORM;
  int mute = 0;
  memset(i, 0, sizeof *i);
  (void)pa__system_volume(&v, &mute);
  i->name = SINK_NAME;
  i->index = 0;
  i->description = "RISC OS sound";
  i->sample_spec.format = PA_SAMPLE_S16LE;
  i->sample_spec.rate = rate_now();
  i->sample_spec.channels = 2;
  pa_channel_map_init_stereo(&i->channel_map);
  i->owner_module = PA_INVALID_INDEX;
  pa_cvolume_set(&i->volume, 2, v);
  i->mute = mute;
  i->monitor_source = 0;
  i->monitor_source_name = MONITOR_NAME;
  i->latency = SINK_LATENCY;
  i->driver = "SoundStream";
  i->flags = 0x01 | 0x02 | 0x04 | 0x10 | 0x20; /* hw volume, latency, hardware, hw mute, dB */
  pa_proplist_sets(pl, "device.description", "RISC OS sound");
  pa_proplist_sets(pl, "device.class", "sound");
  pa_proplist_sets(pl, "device.api", "riscos");
  pa_proplist_sets(pl, "device.icon_name", "audio-card");
  i->proplist = pl;
  i->configured_latency = SINK_LATENCY;
  i->base_volume = PA_VOLUME_NORM;
  i->state = 0;                           /* running */
  i->n_volume_steps = 65537;
  i->card = PA_INVALID_INDEX;
  f->encoding = PA_ENCODING_PCM;
  fl[0] = f;
  i->n_formats = 1;
  i->formats = fl;
}

/* SoundStream's sound inputs, as sources 1 onwards (0 is the monitor). */
#define XSoundStream_Input 0xA1EC6L
#define INPUTS_MAX 8
#define INPUT_PREFIX "riscos.input."

typedef struct {
  long     device;                        /* SoundStream's number */
  char     name[48], description[48];
  uint32_t rate, channels;
  int      is_default, muted, has_level;
  int32_t  gain, min_gain, max_gain;      /* dB x 16 */
} input_t;

static int inputs_read(input_t *in, int max)
{
  int n = 0;
  for (long i = 0; n < max; i++) {
    long r[8] = { 0, i };
    if (pa__swi(XSoundStream_Input, r) || r[1] == 0)
      break;
    in[n].device = r[1];
    snprintf(in[n].name, sizeof in[n].name, INPUT_PREFIX "%d", n + 1);
    snprintf(in[n].description, sizeof in[n].description, "%.47s", (const char *)(uintptr_t)r[2]);
    in[n].rate = (uint32_t)r[3];
    in[n].channels = (uint32_t)r[4];
    in[n].is_default = (r[5] & 1) != 0;
    in[n].has_level = (r[5] & 2) != 0;
    in[n].muted = (r[5] & 4) != 0;
    in[n].gain = (int32_t)r[6];
    in[n].max_gain = (int16_t)((uint32_t)r[7] >> 16);
    in[n].min_gain = (int16_t)((uint32_t)r[7] & 0xFFFFu);
    n++;
  }
  return n;
}

/* A source's name or index to its input (0-based), -1 the monitor, -2 none. */
static int source_lookup(const char *name, uint32_t idx, const input_t *in, int n)
{
  if (name != NULL) {
    if (strcmp(name, MONITOR_NAME) == 0 || strcmp(name, "@DEFAULT_MONITOR@") == 0)
      return -1;
    if (strcmp(name, "@DEFAULT_SOURCE@") == 0 || strcmp(name, "default") == 0) {
      for (int k = 0; k < n; k++)
        if (in[k].is_default)
          return k;
      return n > 0 ? 0 : -1;
    }
    for (int k = 0; k < n; k++)
      if (strcmp(name, in[k].name) == 0)
        return k;
    return -2;
  }
  if (idx == PA_INVALID_INDEX || idx == 0)
    return -1;
  return (int)idx - 1 < n ? (int)idx - 1 : -2;
}

/* For stream.c: the SoundStream device a record stream on this source
 * name opens (0: the default), or -1. */
long pa__source_device(const char *name)
{
  input_t in[INPUTS_MAX];
  int     n = inputs_read(in, INPUTS_MAX), k;

  if (name == NULL || strcmp(name, "@DEFAULT_SOURCE@") == 0 || strcmp(name, "default") == 0)
    return 0;
  k = source_lookup(name, PA_INVALID_INDEX, in, n);
  return k >= 0 ? in[k].device : -1;
}

static pa_volume_t gain_to_volume(int32_t gain)
{
  return gain <= -96 * 16 ? PA_VOLUME_MUTED : pa_sw_volume_from_dB(gain / 16.0);
}

static void fill_input(pa_source_info *i, const input_t *in, uint32_t index, pa_proplist *pl,
                       pa_format_info *f, pa_format_info **fl)
{
  memset(i, 0, sizeof *i);
  i->name = in->name;
  i->index = index;
  i->description = in->description;
  i->sample_spec.format = PA_SAMPLE_S16LE;
  i->sample_spec.rate = in->rate;
  i->sample_spec.channels = (uint8_t)in->channels;
  if (in->channels == 1)
    pa_channel_map_init_mono(&i->channel_map);
  else
    pa_channel_map_init_stereo(&i->channel_map);
  i->owner_module = PA_INVALID_INDEX;
  pa_cvolume_set(&i->volume, (unsigned)in->channels, gain_to_volume(in->gain));
  i->mute = in->muted;
  i->monitor_of_sink = PA_INVALID_INDEX;
  i->monitor_of_sink_name = NULL;
  i->latency = 0;
  i->driver = "SoundStream";
  i->flags = 0x02 | 0x04 | (in->has_level ? 0x01 | 0x10 | 0x20 : 0); /* latency, hardware, hw volume, hw mute, dB */
  pa_proplist_sets(pl, "device.description", in->description);
  pa_proplist_sets(pl, "device.class", "sound");
  pa_proplist_sets(pl, "device.api", "riscos");
  pa_proplist_sets(pl, "device.icon_name", "audio-input-microphone");
  i->proplist = pl;
  i->base_volume = PA_VOLUME_NORM;
  i->state = 0;
  i->n_volume_steps = 65537;
  i->card = PA_INVALID_INDEX;
  f->encoding = PA_ENCODING_PCM;
  fl[0] = f;
  i->n_formats = 1;
  i->formats = fl;
}

static void fill_source(pa_source_info *i, pa_proplist *pl, pa_format_info *f, pa_format_info **fl)
{
  memset(i, 0, sizeof *i);
  i->name = MONITOR_NAME;
  i->index = 0;
  i->description = "Monitor of RISC OS sound";
  i->sample_spec.format = PA_SAMPLE_S16LE;
  i->sample_spec.rate = rate_now();
  i->sample_spec.channels = 2;
  pa_channel_map_init_stereo(&i->channel_map);
  i->owner_module = PA_INVALID_INDEX;
  pa_cvolume_set(&i->volume, 2, PA_VOLUME_NORM);
  i->monitor_of_sink = 0;
  i->monitor_of_sink_name = SINK_NAME;
  i->latency = 0;
  i->driver = "SoundStream";
  i->flags = 0x20;
  pa_proplist_sets(pl, "device.description", "Monitor of RISC OS sound");
  pa_proplist_sets(pl, "device.class", "monitor");
  i->proplist = pl;
  i->base_volume = PA_VOLUME_NORM;
  i->state = 2;                           /* suspended: nothing records yet */
  i->n_volume_steps = 65537;
  i->card = PA_INVALID_INDEX;
  f->encoding = PA_ENCODING_PCM;
  fl[0] = f;
  i->n_formats = 1;
  i->formats = fl;
}

static int is_sink(const char *name, uint32_t idx)
{
  if (name != NULL)
    return strcmp(name, SINK_NAME) == 0 || strcmp(name, "@DEFAULT_SINK@") == 0;
  return idx == 0 || idx == PA_INVALID_INDEX;
}

/* The default source's name: SoundStream's default input, or the monitor. */
static const char *default_source_name(void)
{
  static char name[48];
  input_t     in[INPUTS_MAX];
  int         n = inputs_read(in, INPUTS_MAX);
  for (int k = 0; k < n; k++)
    if (in[k].is_default) {
      snprintf(name, sizeof name, "%s", in[k].name);
      return name;
    }
  return MONITOR_NAME;
}

static void run_one(pa_operation *o)
{
  pa_context *c = o->c;

  switch (o->run) {
  case RUN_SUCCESS:
  case RUN_FAIL:
    if (o->run == RUN_FAIL)
      c->error = o->error;
    if (o->cb != NULL) {
      if (o->s != NULL)
        ((pa_stream_success_cb_t)o->cb)(o->s, o->run == RUN_SUCCESS, o->userdata);
      else
        ((pa_context_success_cb_t)o->cb)(c, o->run == RUN_SUCCESS, o->userdata);
    }
    break;
  case RUN_INDEX_FAIL:
    c->error = o->error;
    if (o->cb != NULL)
      ((pa_context_index_cb_t)o->cb)(c, PA_INVALID_INDEX, o->userdata);
    break;
  case RUN_SERVER: {
    pa_server_info i;
    char user[64], host[64];
    memset(&i, 0, sizeof i);
    i.user_name = pa_get_user_name(user, sizeof user);
    i.host_name = pa_get_host_name(host, sizeof host);
    i.server_version = "17.0";
    i.server_name = "pulseaudio";
    i.sample_spec.format = PA_SAMPLE_S16LE;
    i.sample_spec.rate = rate_now();
    i.sample_spec.channels = 2;
    i.default_sink_name = SINK_NAME;
    i.default_source_name = default_source_name();
    i.cookie = 0x52495343u;
    pa_channel_map_init_stereo(&i.channel_map);
    if (o->cb != NULL)
      ((pa_server_info_cb_t)o->cb)(c, &i, o->userdata);
    break;
  }
  case RUN_SINK: {
    pa_sink_info_cb_t cb = (pa_sink_info_cb_t)o->cb;
    if (o->list || is_sink(o->name, o->idx)) {
      pa_sink_info i;
      pa_proplist *pl = pa_proplist_new();
      pa_format_info f = { PA_ENCODING_PCM, pa_proplist_new() }, *fl[1];
      fill_sink(&i, pl, &f, fl);
      if (cb != NULL)
        cb(c, &i, 0, o->userdata);
      pa_proplist_free(pl);
      pa_proplist_free(f.plist);
      if (cb != NULL && o->state == PA_OPERATION_RUNNING)
        cb(c, NULL, 1, o->userdata);
    } else {
      c->error = PA_ERR_NOENTITY;
      if (cb != NULL)
        cb(c, NULL, -1, o->userdata);
    }
    break;
  }
  case RUN_SOURCE: {
    pa_source_info_cb_t cb = (pa_source_info_cb_t)o->cb;
    input_t in[INPUTS_MAX];
    int     n = inputs_read(in, INPUTS_MAX), k = source_lookup(o->name, o->idx, in, n);
    if (o->list || k != -2) {
      for (int j = o->list ? -1 : k; j <= (o->list ? n - 1 : k); j++) {
        pa_source_info i;
        pa_proplist *pl = pa_proplist_new();
        pa_format_info f = { PA_ENCODING_PCM, pa_proplist_new() }, *fl[1];
        if (j < 0)
          fill_source(&i, pl, &f, fl);
        else
          fill_input(&i, &in[j], (uint32_t)j + 1u, pl, &f, fl);
        if (cb != NULL && o->state == PA_OPERATION_RUNNING)
          cb(c, &i, 0, o->userdata);
        pa_proplist_free(pl);
        pa_proplist_free(f.plist);
      }
      if (cb != NULL && o->state == PA_OPERATION_RUNNING)
        cb(c, NULL, 1, o->userdata);
    } else {
      c->error = PA_ERR_NOENTITY;
      if (cb != NULL)
        cb(c, NULL, -1, o->userdata);
    }
    break;
  }
  case RUN_SINK_INPUT: {
    pa_sink_input_info_cb_t cb = (pa_sink_input_info_cb_t)o->cb;
    int found = 0;
    for (pa_stream *s = c->streams; s != NULL && o->state == PA_OPERATION_RUNNING; s = pa__stream_next(s)) {
      pa_sink_input_info i;
      if (!o->list && pa__stream_index(s) != o->idx)
        continue;
      if (pa__stream_sink_input_info(s, &i) == 0) {
        found = 1;
        if (cb != NULL)
          cb(c, &i, 0, o->userdata);
        pa_format_info_free(i.format);
      }
    }
    if (!o->list && !found) {
      c->error = PA_ERR_NOENTITY;
      if (cb != NULL)
        cb(c, NULL, -1, o->userdata);
    } else if (cb != NULL && o->state == PA_OPERATION_RUNNING)
      cb(c, NULL, 1, o->userdata);
    break;
  }
  case RUN_CLIENT: {
    pa_client_info_cb_t cb = (pa_client_info_cb_t)o->cb;
    if (o->list || o->idx == 0) {
      pa_client_info i;
      i.index = 0;
      i.name = c->name != NULL ? c->name : "";
      i.owner_module = PA_INVALID_INDEX;
      i.driver = "libpulse";
      i.proplist = c->proplist;
      if (cb != NULL)
        cb(c, &i, 0, o->userdata);
      if (cb != NULL && o->state == PA_OPERATION_RUNNING)
        cb(c, NULL, 1, o->userdata);
    } else {
      c->error = PA_ERR_NOENTITY;
      if (cb != NULL)
        cb(c, NULL, -1, o->userdata);
    }
    break;
  }
  case RUN_EMPTY:
    if (o->cb != NULL) {
      if (o->list)
        ((pa_list_cb_t)o->cb)(c, NULL, 1, o->userdata);
      else {
        c->error = PA_ERR_NOENTITY;
        ((pa_list_cb_t)o->cb)(c, NULL, -1, o->userdata);
      }
    }
    break;
  case RUN_STREAM:
    break;
  }
}

static void run_queue(pa_mainloop_api *a, pa_defer_event *e, void *userdata)
{
  pa_context   *c = userdata;
  pa_operation *o;

  a->defer_enable(e, 0);
  pa_context_ref(c);
  while ((o = c->queue) != NULL) {
    c->queue = o->next;
    if (c->queue == NULL)
      c->queue_end = NULL;
    o->next = NULL;
    o->queued = 0;
    if (o->state == PA_OPERATION_RUNNING) {
      run_one(o);
      op_set_state(o, PA_OPERATION_DONE);
    }
    pa_operation_unref(o);
  }
  pa_context_unref(c);
}

/* --- the library's threads hand over to the loop -------------------------------- */

static void wake_read(pa_mainloop_api *a, pa_io_event *e, int fd, pa_io_event_flags_t f, void *userdata)
{
  pa_context *c = userdata;
  char buf[64];
  pa_stream *s, *next;

  (void)a;
  (void)e;
  (void)f;
  while (read(fd, buf, sizeof buf) > 0)
    ;
  if (getenv("RISCOS_PULSE_DEBUG"))
    fprintf(stderr, "libpulse: woken\n");
  pa_context_ref(c);
  for (s = c->streams; s != NULL; s = next) {
    next = pa__stream_next(s);
    pa__stream_dispatch(s);
  }
  pa_context_unref(c);
}

void pa__context_wake(pa_context *c)
{
  char ch = 0;
  if (c->wake[1] >= 0)
    (void)!write(c->wake[1], &ch, 1);
}

pa_mainloop_api *pa__context_api(pa_context *c)
{
  return c->api;
}

void pa__context_set_error(pa_context *c, int error)
{
  c->error = error;
}

const char *pa__context_name(pa_context *c)
{
  return c->name;
}

pa_stream *pa__context_streams(pa_context *c)
{
  return c->streams;
}

void pa__context_notify_source_output(pa_context *c, int what, uint32_t index)
{
  if (c->subscribe_cb != NULL && (c->subscribed & PA_SUBSCRIPTION_MASK_SOURCE_OUTPUT) &&
      c->state == PA_CONTEXT_READY)
    c->subscribe_cb(c, (pa_subscription_event_type_t)(PA_SUBSCRIPTION_EVENT_SOURCE_OUTPUT | what),
                    index, c->subscribe_userdata);
}

void pa__context_notify_sink_input(pa_context *c, int what, uint32_t index)
{
  if (c->subscribe_cb != NULL && (c->subscribed & PA_SUBSCRIPTION_MASK_SINK_INPUT) &&
      c->state == PA_CONTEXT_READY)
    c->subscribe_cb(c, (pa_subscription_event_type_t)(PA_SUBSCRIPTION_EVENT_SINK_INPUT | what),
                    index, c->subscribe_userdata);
}

/* --- the context ---------------------------------------------------------------- */

EXPORT pa_context *pa_context_new_with_proplist(pa_mainloop_api *mainloop, const char *name,
                                                const pa_proplist *proplist)
{
  pa_context *c;
  char bin[256];

  if (mainloop == NULL)
    return NULL;
  c = pa_xmalloc0(sizeof *c);
  c->ref = 1;
  c->api = mainloop;
  c->state = PA_CONTEXT_UNCONNECTED;
  c->proplist = proplist != NULL ? pa_proplist_copy(proplist) : pa_proplist_new();
  if (name != NULL)
    pa_proplist_sets(c->proplist, "application.name", name);
  if (pa_proplist_gets(c->proplist, "application.name") == NULL &&
      pa_get_binary_name(bin, sizeof bin) != NULL)
    pa_proplist_sets(c->proplist, "application.name", bin);
  if (pa_get_binary_name(bin, sizeof bin) != NULL)
    pa_proplist_sets(c->proplist, "application.process.binary", bin);
  c->name = pa_xstrdup(pa_proplist_gets(c->proplist, "application.name"));
  c->run_event = mainloop->defer_new(mainloop, run_queue, c);
  mainloop->defer_enable(c->run_event, 0);
  c->wake[0] = c->wake[1] = -1;
  if (pipe(c->wake) == 0) {
    for (int i = 0; i < 2; i++) {
      fcntl(c->wake[i], F_SETFL, fcntl(c->wake[i], F_GETFL) | O_NONBLOCK);
      fcntl(c->wake[i], F_SETFD, FD_CLOEXEC);
    }
    c->wake_event = mainloop->io_new(mainloop, c->wake[0], PA_IO_EVENT_INPUT, wake_read, c);
  }
  return c;
}

EXPORT pa_context *pa_context_new(pa_mainloop_api *mainloop, const char *name)
{
  return pa_context_new_with_proplist(mainloop, name, NULL);
}

EXPORT pa_context *pa_context_ref(pa_context *c)
{
  c->ref++;
  return c;
}

static void context_free(pa_context *c)
{
  pa_operation *o;
  while ((o = c->queue) != NULL) {
    c->queue = o->next;
    o->queued = 0;
    op_set_state(o, PA_OPERATION_CANCELLED);
    pa_operation_unref(o);
  }
  while (c->streams != NULL) {
    pa_stream *s = c->streams;
    pa__stream_context_gone(s);           /* takes it off the list */
  }
  if (c->connect_event != NULL)
    c->api->defer_free(c->connect_event);
  c->api->defer_free(c->run_event);
  if (c->wake_event != NULL)
    c->api->io_free(c->wake_event);
  if (c->wake[0] >= 0) {
    close(c->wake[0]);
    close(c->wake[1]);
  }
  pa_proplist_free(c->proplist);
  pa_xfree(c->name);
  pa_xfree(c);
}

EXPORT void pa_context_unref(pa_context *c)
{
  if (c == NULL || --c->ref > 0)
    return;
  context_free(c);
}

static void set_state(pa_context *c, pa_context_state_t st)
{
  if (c->state == st)
    return;
  pa_context_ref(c);
  c->state = st;
  if (st == PA_CONTEXT_FAILED || st == PA_CONTEXT_TERMINATED) {
    pa_stream *s, *next;
    for (s = c->streams; s != NULL; s = next) {
      next = pa__stream_next(s);
      pa__stream_context_gone(s);
    }
  }
  if (c->state_cb)
    c->state_cb(c, c->state_userdata);
  pa_context_unref(c);
}

static void connect_steps(pa_mainloop_api *a, pa_defer_event *e, void *userdata)
{
  pa_context *c = userdata;
  (void)a;
  (void)e;
  if (getenv("RISCOS_PULSE_DEBUG"))
    fprintf(stderr, "libpulse: connect step from state %d\n", c->state);
  if (c->state == PA_CONTEXT_CONNECTING)
    set_state(c, PA_CONTEXT_AUTHORIZING);
  else if (c->state == PA_CONTEXT_AUTHORIZING)
    set_state(c, PA_CONTEXT_SETTING_NAME);
  else {
    c->api->defer_enable(c->connect_event, 0);
    if (c->state == PA_CONTEXT_SETTING_NAME)
      set_state(c, PA_CONTEXT_READY);
  }
}

/* Off: PULSE_SERVER=none (the launcher's "no sound" for a program), or
 * the server named something other than ours. */
static int server_refused(const char *server)
{
  const char *env = getenv("PULSE_SERVER");
  if (server == NULL)
    server = env;
  if (server == NULL || server[0] == 0)
    return 0;
  return strcmp(server, "none") == 0;
}

EXPORT int pa_context_connect(pa_context *c, const char *server, int flags, const pa_spawn_api *api)
{
  (void)flags;
  (void)api;
  if (c->state != PA_CONTEXT_UNCONNECTED) {
    c->error = PA_ERR_BADSTATE;
    return -PA_ERR_BADSTATE;
  }
  if (server_refused(server) || pa__output_rate() == 0) {
    c->error = PA_ERR_CONNECTIONREFUSED;
    return -PA_ERR_CONNECTIONREFUSED;
  }
  pa_context_ref(c);
  set_state(c, PA_CONTEXT_CONNECTING);
  c->connect_event = c->api->defer_new(c->api, connect_steps, c);
  pa__context_wake(c);
  pa_context_unref(c);
  return 0;
}

EXPORT void pa_context_disconnect(pa_context *c)
{
  if (c->state == PA_CONTEXT_TERMINATED || c->state == PA_CONTEXT_FAILED)
    return;
  if (c->connect_event != NULL)
    c->api->defer_enable(c->connect_event, 0);
  set_state(c, PA_CONTEXT_TERMINATED);
  /* PulseAudio's own disconnect ends with the socket closing, which ends a
   * poll; a program may iterate its loop, blocking, once more before it
   * looks at the state.  So the loop is woken here too. */
  pa__context_wake(c);
}

EXPORT pa_context_state_t pa_context_get_state(const pa_context *c)
{
  return c->state;
}

EXPORT int pa_context_errno(const pa_context *c)
{
  return c == NULL ? PA_ERR_INVALID : c->error;
}

EXPORT int pa_context_is_pending(const pa_context *c)
{
  return c->queue != NULL;
}

EXPORT int pa_context_is_local(const pa_context *c)
{
  (void)c;
  return 1;
}

EXPORT const char *pa_context_get_server(const pa_context *c)
{
  (void)c;
  return "riscos";
}

EXPORT uint32_t pa_context_get_protocol_version(const pa_context *c)
{
  (void)c;
  return 35;
}

EXPORT uint32_t pa_context_get_server_protocol_version(const pa_context *c)
{
  return c->state == PA_CONTEXT_READY ? 35 : PA_INVALID_INDEX;
}

EXPORT uint32_t pa_context_get_index(const pa_context *c)
{
  return c->state == PA_CONTEXT_READY ? 0 : PA_INVALID_INDEX;
}

EXPORT size_t pa_context_get_tile_size(const pa_context *c, const pa_sample_spec *ss)
{
  size_t f = ss != NULL ? pa_frame_size(ss) : 1;
  (void)c;
  if (f == 0)
    f = 1;
  return (65536 / f) * f;
}

EXPORT int pa_context_load_cookie_from_file(pa_context *c, const char *cookie_file_path)
{
  (void)c;
  (void)cookie_file_path;
  return 0;
}

EXPORT void pa_context_set_state_callback(pa_context *c, pa_context_notify_cb_t cb, void *userdata)
{
  c->state_cb = cb;
  c->state_userdata = userdata;
}

EXPORT void pa_context_set_event_callback(pa_context *c, pa_context_event_cb_t cb, void *userdata)
{
  c->event_cb = cb;
  c->event_userdata = userdata;
}

EXPORT void pa_context_set_subscribe_callback(pa_context *c, pa_context_subscribe_cb_t cb, void *userdata)
{
  c->subscribe_cb = cb;
  c->subscribe_userdata = userdata;
}

static pa_operation *bad_state(pa_context *c)
{
  if (c->state != PA_CONTEXT_READY) {
    c->error = PA_ERR_BADSTATE;
    return (pa_operation *)1;
  }
  return NULL;
}

#define READY_OR_NULL(c) do { if (bad_state(c) != NULL) return NULL; } while (0)

static pa_operation *succeed(pa_context *c, pa_context_success_cb_t cb, void *userdata)
{
  READY_OR_NULL(c);
  return op_new(c, NULL, RUN_SUCCESS, (void *)cb, userdata);
}

static pa_operation *fail(pa_context *c, int error, pa_context_success_cb_t cb, void *userdata)
{
  pa_operation *o;
  READY_OR_NULL(c);
  o = op_new(c, NULL, RUN_FAIL, (void *)cb, userdata);
  o->error = error;
  return o;
}

static pa_operation *info(pa_context *c, run_t run, const char *name, uint32_t idx, int list,
                          void *cb, void *userdata)
{
  pa_operation *o;
  READY_OR_NULL(c);
  o = op_new(c, NULL, run, cb, userdata);
  o->name = pa_xstrdup(name);
  o->idx = idx;
  o->list = list;
  return o;
}

EXPORT pa_operation *pa_context_drain(pa_context *c, pa_context_notify_cb_t cb, void *userdata)
{
  (void)cb;
  (void)userdata;
  c->error = PA_ERR_BADSTATE;
  return NULL;                            /* nothing is ever outstanding with a server */
}

EXPORT pa_operation *pa_context_set_name(pa_context *c, const char *name, pa_context_success_cb_t cb, void *userdata)
{
  if (name != NULL) {
    pa_xfree(c->name);
    c->name = pa_xstrdup(name);
    pa_proplist_sets(c->proplist, "application.name", name);
  }
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_proplist_update(pa_context *c, pa_update_mode_t mode, const pa_proplist *p,
                                                pa_context_success_cb_t cb, void *userdata)
{
  pa_proplist_update(c->proplist, mode, p);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_proplist_remove(pa_context *c, const char *const keys[],
                                                pa_context_success_cb_t cb, void *userdata)
{
  pa_proplist_unset_many(c->proplist, keys);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_subscribe(pa_context *c, unsigned m, pa_context_success_cb_t cb, void *userdata)
{
  c->subscribed = m;
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_get_server_info(pa_context *c, pa_server_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SERVER, NULL, PA_INVALID_INDEX, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_sink_info_by_name(pa_context *c, const char *name, pa_sink_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SINK, name != NULL ? name : SINK_NAME, PA_INVALID_INDEX, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_sink_info_by_index(pa_context *c, uint32_t idx, pa_sink_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SINK, NULL, idx, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_sink_info_list(pa_context *c, pa_sink_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SINK, NULL, PA_INVALID_INDEX, 1, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_source_info_by_name(pa_context *c, const char *name, pa_source_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SOURCE, name != NULL ? name : MONITOR_NAME, PA_INVALID_INDEX, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_source_info_by_index(pa_context *c, uint32_t idx, pa_source_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SOURCE, NULL, idx, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_source_info_list(pa_context *c, pa_source_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SOURCE, NULL, PA_INVALID_INDEX, 1, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_sink_input_info(pa_context *c, uint32_t idx, pa_sink_input_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SINK_INPUT, NULL, idx, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_sink_input_info_list(pa_context *c, pa_sink_input_info_cb_t cb, void *userdata)
{
  return info(c, RUN_SINK_INPUT, NULL, PA_INVALID_INDEX, 1, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_client_info(pa_context *c, uint32_t idx, pa_client_info_cb_t cb, void *userdata)
{
  return info(c, RUN_CLIENT, NULL, idx, 0, (void *)cb, userdata);
}

EXPORT pa_operation *pa_context_get_client_info_list(pa_context *c, pa_client_info_cb_t cb, void *userdata)
{
  return info(c, RUN_CLIENT, NULL, PA_INVALID_INDEX, 1, (void *)cb, userdata);
}

/* The lists that are empty here. */
#define EMPTY_LIST(fn) \
  EXPORT pa_operation *fn(pa_context *c, pa_list_cb_t cb, void *userdata) \
  { return info(c, RUN_EMPTY, NULL, PA_INVALID_INDEX, 1, (void *)cb, userdata); }
#define EMPTY_BY_INDEX(fn) \
  EXPORT pa_operation *fn(pa_context *c, uint32_t idx, pa_list_cb_t cb, void *userdata) \
  { return info(c, RUN_EMPTY, NULL, idx, 0, (void *)cb, userdata); }
#define EMPTY_BY_NAME(fn) \
  EXPORT pa_operation *fn(pa_context *c, const char *name, pa_list_cb_t cb, void *userdata) \
  { return info(c, RUN_EMPTY, name, PA_INVALID_INDEX, 0, (void *)cb, userdata); }

EMPTY_LIST(pa_context_get_module_info_list)
EMPTY_BY_INDEX(pa_context_get_module_info)
EMPTY_LIST(pa_context_get_card_info_list)
EMPTY_BY_INDEX(pa_context_get_card_info_by_index)
EMPTY_BY_NAME(pa_context_get_card_info_by_name)
EMPTY_LIST(pa_context_get_sample_info_list)
EMPTY_BY_INDEX(pa_context_get_sample_info_by_index)
EMPTY_BY_NAME(pa_context_get_sample_info_by_name)
EMPTY_LIST(pa_context_get_autoload_info_list)
EMPTY_BY_INDEX(pa_context_get_autoload_info_by_index)
EMPTY_LIST(pa_context_get_source_output_info_list)
EMPTY_BY_INDEX(pa_context_get_source_output_info)

EXPORT pa_operation *pa_context_get_autoload_info_by_name(pa_context *c, const char *name, int type,
                                                         pa_list_cb_t cb, void *userdata)
{
  (void)type;
  return info(c, RUN_EMPTY, name, PA_INVALID_INDEX, 0, (void *)cb, userdata);
}

typedef struct { uint32_t memblock_total, memblock_total_size, memblock_allocated,
                 memblock_allocated_size, scache_size; } pa_stat_info;
typedef void (*pa_stat_info_cb_t)(pa_context *c, const pa_stat_info *i, void *userdata);

EXPORT pa_operation *pa_context_stat(pa_context *c, pa_stat_info_cb_t cb, void *userdata)
{
  pa_operation *o;
  (void)cb;
  (void)userdata;
  READY_OR_NULL(c);
  o = op_new(c, NULL, RUN_FAIL, NULL, NULL);
  o->error = PA_ERR_NOTSUPPORTED;
  return o;
}

/* --- volume and mute: the sink's is the machine's -------------------------------- */

static void notify_sink(pa_context *c)
{
  if (c->subscribe_cb != NULL && (c->subscribed & PA_SUBSCRIPTION_MASK_SINK))
    c->subscribe_cb(c, (pa_subscription_event_type_t)(PA_SUBSCRIPTION_EVENT_SINK | PA_SUBSCRIPTION_EVENT_CHANGE),
                    0, c->subscribe_userdata);
}

static pa_operation *sink_volume(pa_context *c, int ok, const pa_cvolume *v, pa_context_success_cb_t cb, void *userdata)
{
  READY_OR_NULL(c);
  if (!ok)
    return fail(c, PA_ERR_NOENTITY, cb, userdata);
  if (v == NULL || !pa_cvolume_valid(v))
    return fail(c, PA_ERR_INVALID, cb, userdata);
  if (pa__set_system_volume(pa_cvolume_max(v), 0, 1, 0) != 0)
    return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
  notify_sink(c);
  return succeed(c, cb, userdata);
}

static pa_operation *sink_mute(pa_context *c, int ok, int mute, pa_context_success_cb_t cb, void *userdata)
{
  READY_OR_NULL(c);
  if (!ok)
    return fail(c, PA_ERR_NOENTITY, cb, userdata);
  if (pa__set_system_volume(0, mute, 0, 1) != 0)
    return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
  notify_sink(c);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_set_sink_volume_by_index(pa_context *c, uint32_t idx, const pa_cvolume *v,
                                                         pa_context_success_cb_t cb, void *userdata)
{ return sink_volume(c, is_sink(NULL, idx), v, cb, userdata); }

EXPORT pa_operation *pa_context_set_sink_volume_by_name(pa_context *c, const char *name, const pa_cvolume *v,
                                                        pa_context_success_cb_t cb, void *userdata)
{ return sink_volume(c, is_sink(name ? name : SINK_NAME, 0), v, cb, userdata); }

EXPORT pa_operation *pa_context_set_sink_mute_by_index(pa_context *c, uint32_t idx, int mute,
                                                       pa_context_success_cb_t cb, void *userdata)
{ return sink_mute(c, is_sink(NULL, idx), mute, cb, userdata); }

EXPORT pa_operation *pa_context_set_sink_mute_by_name(pa_context *c, const char *name, int mute,
                                                      pa_context_success_cb_t cb, void *userdata)
{ return sink_mute(c, is_sink(name ? name : SINK_NAME, 0), mute, cb, userdata); }

static pa_stream *stream_by_index(pa_context *c, uint32_t idx)
{
  for (pa_stream *s = c->streams; s != NULL; s = pa__stream_next(s))
    if (pa__stream_index(s) == idx)
      return s;
  return NULL;
}

EXPORT pa_operation *pa_context_set_sink_input_volume(pa_context *c, uint32_t idx, const pa_cvolume *v,
                                                      pa_context_success_cb_t cb, void *userdata)
{
  pa_stream *s;
  READY_OR_NULL(c);
  if ((s = stream_by_index(c, idx)) == NULL)
    return fail(c, PA_ERR_NOENTITY, cb, userdata);
  if (v == NULL || !pa_cvolume_valid(v) || pa__stream_set_volume(s, v, 0, 1, 0) != 0)
    return fail(c, PA_ERR_INVALID, cb, userdata);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_set_sink_input_mute(pa_context *c, uint32_t idx, int mute,
                                                    pa_context_success_cb_t cb, void *userdata)
{
  pa_stream *s;
  READY_OR_NULL(c);
  if ((s = stream_by_index(c, idx)) == NULL)
    return fail(c, PA_ERR_NOENTITY, cb, userdata);
  if (pa__stream_set_volume(s, NULL, mute, 0, 1) != 0)
    return fail(c, PA_ERR_INVALID, cb, userdata);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_set_default_sink(pa_context *c, const char *name, pa_context_success_cb_t cb, void *userdata)
{
  return is_sink(name, 0) ? succeed(c, cb, userdata) : fail(c, PA_ERR_NOENTITY, cb, userdata);
}

EXPORT pa_operation *pa_context_set_default_source(pa_context *c, const char *name, pa_context_success_cb_t cb, void *userdata)
{
  input_t in[INPUTS_MAX];
  int     n = inputs_read(in, INPUTS_MAX), k = source_lookup(name, PA_INVALID_INDEX, in, n);
  if (k >= 0) {
    long r[8] = { 4, in[k].device };
    (void)pa__swi(XSoundStream_Input, r);
  }
  return k != -2 ? succeed(c, cb, userdata) : fail(c, PA_ERR_NOENTITY, cb, userdata);
}

/* A source's level and mute: SoundStream_Input 2 (the device's own). */
static pa_operation *set_source(pa_context *c, const char *name, uint32_t idx, const pa_cvolume *v,
                                int mute, pa_context_success_cb_t cb, void *userdata)
{
  input_t in[INPUTS_MAX];
  int     n = inputs_read(in, INPUTS_MAX), k = source_lookup(name, idx, in, n);
  long    r[8] = { 2, 0, (long)(int32_t)0x80000000, -1 };

  if (k == -1)                            /* the monitor: its level is the sink's */
    return succeed(c, cb, userdata);
  if (k < 0)
    return fail(c, PA_ERR_NOENTITY, cb, userdata);
  r[1] = in[k].device;
  if (v != NULL) {
    double db = pa_sw_volume_to_dB(pa_cvolume_max(v));
    long   g = isfinite(db) ? lround(db * 16.0) : in[k].min_gain;
    r[2] = g < in[k].min_gain ? in[k].min_gain : g > in[k].max_gain ? in[k].max_gain : g;
  }
  if (mute >= 0)
    r[3] = mute ? 1 : 0;
  if (pa__swi(XSoundStream_Input, r))
    return fail(c, PA_ERR_INVALID, cb, userdata);
  return succeed(c, cb, userdata);
}

EXPORT pa_operation *pa_context_set_source_volume_by_index(pa_context *c, uint32_t idx, const pa_cvolume *v,
                                                           pa_context_success_cb_t cb, void *userdata)
{
  return set_source(c, NULL, idx, v, -1, cb, userdata);
}

EXPORT pa_operation *pa_context_set_source_volume_by_name(pa_context *c, const char *name, const pa_cvolume *v,
                                                          pa_context_success_cb_t cb, void *userdata)
{
  return set_source(c, name, PA_INVALID_INDEX, v, -1, cb, userdata);
}

EXPORT pa_operation *pa_context_set_source_mute_by_index(pa_context *c, uint32_t idx, int mute,
                                                         pa_context_success_cb_t cb, void *userdata)
{
  return set_source(c, NULL, idx, NULL, mute != 0, cb, userdata);
}

EXPORT pa_operation *pa_context_set_source_mute_by_name(pa_context *c, const char *name, int mute,
                                                        pa_context_success_cb_t cb, void *userdata)
{
  return set_source(c, name, PA_INVALID_INDEX, NULL, mute != 0, cb, userdata);
}

/* What a server does that nothing here can: refused, in the loop. */
#define NOT_HERE_IDX(fn, T) \
  EXPORT pa_operation *fn(pa_context *c, uint32_t idx, T, pa_context_success_cb_t cb, void *userdata) \
  { (void)idx; (void)a; return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata); }
#define NOT_HERE_NAME(fn, T) \
  EXPORT pa_operation *fn(pa_context *c, const char *name, T, pa_context_success_cb_t cb, void *userdata) \
  { (void)name; (void)a; return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata); }

NOT_HERE_IDX(pa_context_set_source_output_volume, const pa_cvolume *a)
NOT_HERE_IDX(pa_context_set_source_output_mute, int a)
NOT_HERE_IDX(pa_context_move_sink_input_by_name, const char *a)
NOT_HERE_IDX(pa_context_move_source_output_by_name, const char *a)
NOT_HERE_IDX(pa_context_set_sink_port_by_index, const char *a)
NOT_HERE_NAME(pa_context_set_sink_port_by_name, const char *a)
NOT_HERE_IDX(pa_context_set_source_port_by_index, const char *a)
NOT_HERE_NAME(pa_context_set_source_port_by_name, const char *a)
NOT_HERE_IDX(pa_context_set_card_profile_by_index, const char *a)
NOT_HERE_NAME(pa_context_set_card_profile_by_name, const char *a)
EXPORT pa_operation *pa_context_set_port_latency_offset(pa_context *c, const char *card_name, const char *port_name,
                                                       int64_t offset, pa_context_success_cb_t cb, void *userdata)
{
  (void)card_name;
  (void)port_name;
  (void)offset;
  return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
}
NOT_HERE_IDX(pa_context_suspend_sink_by_index, int a)
NOT_HERE_NAME(pa_context_suspend_sink_by_name, int a)
NOT_HERE_IDX(pa_context_suspend_source_by_index, int a)
NOT_HERE_NAME(pa_context_suspend_source_by_name, int a)

EXPORT pa_operation *pa_context_move_sink_input_by_index(pa_context *c, uint32_t idx, uint32_t sink_idx,
                                                         pa_context_success_cb_t cb, void *userdata)
{
  (void)idx;
  return sink_idx == 0 ? succeed(c, cb, userdata) : fail(c, PA_ERR_NOENTITY, cb, userdata);
}

EXPORT pa_operation *pa_context_move_source_output_by_index(pa_context *c, uint32_t idx, uint32_t source_idx,
                                                            pa_context_success_cb_t cb, void *userdata)
{
  (void)idx;
  (void)source_idx;
  return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
}

#define NOT_HERE_KILL(fn) \
  EXPORT pa_operation *fn(pa_context *c, uint32_t idx, pa_context_success_cb_t cb, void *userdata) \
  { (void)idx; return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata); }

NOT_HERE_KILL(pa_context_kill_client)
NOT_HERE_KILL(pa_context_kill_sink_input)
NOT_HERE_KILL(pa_context_kill_source_output)
NOT_HERE_KILL(pa_context_unload_module)
NOT_HERE_KILL(pa_context_remove_autoload_by_index)

EXPORT pa_operation *pa_context_exit_daemon(pa_context *c, pa_context_success_cb_t cb, void *userdata)
{
  return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
}

EXPORT pa_operation *pa_context_remove_autoload_by_name(pa_context *c, const char *name, int type,
                                                        pa_context_success_cb_t cb, void *userdata)
{
  (void)name;
  (void)type;
  return fail(c, PA_ERR_NOTSUPPORTED, cb, userdata);
}

static pa_operation *index_fail(pa_context *c, pa_context_index_cb_t cb, void *userdata)
{
  pa_operation *o;
  READY_OR_NULL(c);
  o = op_new(c, NULL, RUN_INDEX_FAIL, (void *)cb, userdata);
  o->error = PA_ERR_NOTSUPPORTED;
  return o;
}

EXPORT pa_operation *pa_context_load_module(pa_context *c, const char *name, const char *argument,
                                            pa_context_index_cb_t cb, void *userdata)
{
  (void)name;
  (void)argument;
  return index_fail(c, cb, userdata);
}

EXPORT pa_operation *pa_context_add_autoload(pa_context *c, const char *name, int type, const char *module,
                                             const char *argument, pa_context_index_cb_t cb, void *userdata)
{
  (void)name;
  (void)type;
  (void)module;
  (void)argument;
  return index_fail(c, cb, userdata);
}

EXPORT pa_operation *pa_context_play_sample(pa_context *c, const char *name, const char *dev, pa_volume_t volume,
                                            pa_context_success_cb_t cb, void *userdata)
{
  (void)name;
  (void)dev;
  (void)volume;
  return fail(c, PA_ERR_NOENTITY, cb, userdata);
}

EXPORT pa_operation *pa_context_play_sample_with_proplist(pa_context *c, const char *name, const char *dev,
                                                          pa_volume_t volume, const pa_proplist *proplist,
                                                          pa_context_index_cb_t cb, void *userdata)
{
  (void)name;
  (void)dev;
  (void)volume;
  (void)proplist;
  return index_fail(c, cb, userdata);
}

EXPORT pa_operation *pa_context_remove_sample(pa_context *c, const char *name, pa_context_success_cb_t cb, void *userdata)
{
  (void)name;
  return fail(c, PA_ERR_NOENTITY, cb, userdata);
}

typedef void (*pa_context_string_cb_t)(pa_context *c, int success, char *response, void *userdata);

EXPORT pa_operation *pa_context_send_message_to_object(pa_context *c, const char *recipient_name, const char *message,
                                                       const char *message_parameters, pa_context_string_cb_t cb,
                                                       void *userdata)
{
  (void)recipient_name;
  (void)message;
  (void)message_parameters;
  (void)cb;
  (void)userdata;
  c->error = PA_ERR_NOTSUPPORTED;
  return NULL;
}

EXPORT pa_time_event *pa_context_rttime_new(const pa_context *c, pa_usec_t usec, pa_time_event_cb_t cb, void *userdata)
{
  struct timeval tv;
  if (usec == PA_USEC_INVALID)
    return c->api->time_new(c->api, NULL, cb, userdata);
  pa_timeval_store(&tv, usec);
  tv.tv_usec |= PA_TIMEVAL_RTCLOCK;
  return c->api->time_new(c->api, &tv, cb, userdata);
}

EXPORT void pa_context_rttime_restart(const pa_context *c, pa_time_event *e, pa_usec_t usec)
{
  struct timeval tv;
  if (usec == PA_USEC_INVALID) {
    c->api->time_restart(e, NULL);
    return;
  }
  pa_timeval_store(&tv, usec);
  tv.tv_usec |= PA_TIMEVAL_RTCLOCK;
  c->api->time_restart(e, &tv);
}

void pa__context_add_stream(pa_context *c, pa_stream *s)
{
  pa__stream_set_next(s, c->streams);
  c->streams = s;
}

void pa__context_remove_stream(pa_context *c, pa_stream *s)
{
  if (c->streams == s) {
    c->streams = pa__stream_next(s);
    return;
  }
  for (pa_stream *p = c->streams; p != NULL; p = pa__stream_next(p))
    if (pa__stream_next(p) == s) {
      pa__stream_set_next(p, pa__stream_next(s));
      return;
    }
}

/* --- extensions: none here (module-stream-restore, device-manager, device-restore) --- */

#define NO_EXT(fn, ...) \
  EXPORT pa_operation *fn(pa_context *c, __VA_ARGS__) { c->error = PA_ERR_NOEXTENSION; return NULL; }
#define NO_EXT_CB(fn) \
  EXPORT void fn(pa_context *c, void *cb, void *userdata) { (void)c; (void)cb; (void)userdata; }

NO_EXT(pa_ext_stream_restore_test, void *cb, void *userdata)
NO_EXT(pa_ext_stream_restore_read, void *cb, void *userdata)
NO_EXT(pa_ext_stream_restore_write, int mode, const void *data, unsigned n, int apply_immediately, void *cb, void *userdata)
NO_EXT(pa_ext_stream_restore_delete, const char *const s[], void *cb, void *userdata)
NO_EXT(pa_ext_stream_restore_subscribe, int enable, void *cb, void *userdata)
NO_EXT_CB(pa_ext_stream_restore_set_subscribe_cb)
NO_EXT(pa_ext_device_manager_test, void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_read, void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_set_device_description, const char *device, const char *description, void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_delete, const char *const s[], void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_enable_role_device_priority_routing, int enable, void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_reorder_devices_for_role, const char *role, const char **devices, void *cb, void *userdata)
NO_EXT(pa_ext_device_manager_subscribe, int enable, void *cb, void *userdata)
NO_EXT_CB(pa_ext_device_manager_set_subscribe_cb)
NO_EXT(pa_ext_device_restore_test, void *cb, void *userdata)
NO_EXT(pa_ext_device_restore_subscribe, int enable, void *cb, void *userdata)
NO_EXT_CB(pa_ext_device_restore_set_subscribe_cb)
NO_EXT(pa_ext_device_restore_read_formats_all, void *cb, void *userdata)
NO_EXT(pa_ext_device_restore_read_formats, int type, uint32_t idx, void *cb, void *userdata)
NO_EXT(pa_ext_device_restore_save_formats, int type, uint32_t idx, uint8_t n_formats, pa_format_info **formats, void *cb, void *userdata)

/* A stream's operation that is answered at once, in the loop. */
pa_operation *pa__stream_op(pa_context *c, pa_stream *s, void *cb, void *userdata, int error)
{
  pa_operation *o = op_new(c, s, error == PA_OK ? RUN_SUCCESS : RUN_FAIL, cb, userdata);
  o->error = error;
  return o;
}
