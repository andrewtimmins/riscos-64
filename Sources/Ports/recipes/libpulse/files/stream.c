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

/* pa_stream: a playback stream is one SoundStream stream (Doc.Plans.
 * LinuxBinaries 6.2, Doc.Plans.Audio 3.2), so one SharedSound handler,
 * named after the program and mixed by SharedSound with every other
 * program's sound.  SoundStream opens at the stream's own rate and
 * SharedSound steps it to the output's; its volume is SharedSound_
 * HandlerVolume on that handler.  Nothing here mixes, resamples or
 * keeps a volume of its own.
 *
 * What is left to do here is what SoundStream does not take: samples in
 * any PulseAudio format and channel layout are made 16-bit stereo (a
 * format change and a fold-down by channel position, no rate change),
 * and the interface's buffering model (tlength, prebuf, minreq, write
 * requests, cork, flush, drain, timing) is kept on a buffer of the
 * program's bytes.  A feeder thread per stream moves that buffer into
 * SoundStream a few milliseconds at a time; whatever it needs said to
 * the program (ready, started, underflow, more wanted, drained) it hands
 * to the program's main loop (pa__context_wake), where every callback is
 * made, as the interface requires.
 *
 * A record stream is one SoundStream input stream (Doc.Plans.AudioInput
 * 3) on the source's device, at the stream's own rate (SoundStream
 * converts it): a reader thread takes 16-bit stereo from it a few
 * milliseconds at a time, makes it the stream's format and channels, and
 * keeps it for pa_stream_peek and pa_stream_drop, telling the main loop
 * when there is a fragment to read.  Sample uploads are not here.
 * RiscOS-64's own, from the interface's documentation. */

#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "pulse.h"

#define XSoundStream_Open          0xA1EC0L
#define XSoundStream_Close         0xA1EC1L
#define XSoundStream_Write         0xA1EC2L
#define XSoundStream_Info          0xA1EC3L
#define XSoundStream_OpenInput     0xA1EC4L
#define XSoundStream_Read          0xA1EC5L
#define XSharedSound_HandlerInfo   0x6B442L
#define XSharedSound_HandlerVolume 0x6B443L

#define SINK_LATENCY   (40 * PA_USEC_PER_MSEC)   /* as context.c: SoundDMA's ring */
#define CHUNK_MS       10u                       /* what the feeder moves at a time */
/* What SoundStream_Open is told the program writes at a time, so its ring
 * (twice this, a power of two) is 16 KB, 85 ms at 48 kHz.  The feeder still
 * moves CHUNK_MS at a time; the ring must hold more than the output takes
 * in one go.  RKSound (the Pinebook Pro), stopped after 3 s of silence,
 * calls SoundDMA every 50 ms for the ten or so buffers that time would have
 * played; a 4 KB ring (21 ms) underran in every one of those bursts, so a
 * silent stream played at about a tenth of its rate and VLC flushed and
 * restarted it over and over (28/11/2026, tsound2). */
#define RING_ASK       8192u
#define MAX_BUFFER     (16u * 1024u * 1024u)
#define TIMING_PERIOD  (100 * PA_USEC_PER_MSEC)

struct pa_stream {
  int                     ref;
  pa_context             *c;
  pa_stream              *next;
  int                     listed;
  char                   *name;
  pa_proplist            *proplist;
  pa_sample_spec          ss;
  pa_channel_map          map;
  pa_format_info         *format;
  pa_stream_state_t       state;
  pa_stream_direction_t   direction;
  unsigned                flags;
  uint32_t                index;
  pa_buffer_attr          attr;

  pa_stream_notify_cb_t   state_cb, overflow_cb, underflow_cb, started_cb, latency_cb,
                          moved_cb, suspended_cb, buffer_attr_cb;
  void                   *state_ud, *overflow_ud, *underflow_ud, *started_ud, *latency_ud,
                          *moved_ud, *suspended_ud, *buffer_attr_ud;
  pa_stream_request_cb_t  write_cb, read_cb;
  void                   *write_ud, *read_ud;
  pa_stream_event_cb_t    event_cb;
  void                   *event_ud;

  pa_cvolume              volume;
  int                     muted;
  float                   gain[2];        /* only when SharedSound's handler cannot be found */

  /* SoundStream */
  long                    handle;
  uint32_t                handler;        /* SharedSound's number, 0 if not known */
  uint32_t                ring_bytes;
  uint32_t                chunk_frames;

  /* shared with the feeder, under lock */
  pthread_mutex_t         lock;
  pthread_cond_t          cond;
  pthread_t               feeder;
  int                     feeder_running;
  uint8_t                *buf;
  size_t                  cap, rd, len;
  int64_t                 write_index, read_index;
  int                     corked, playing, triggered, draining, quit, reopen;
  uint32_t                new_rate;
  uint64_t                played;         /* SoundStream's bytes played (4 a frame), widened */
  uint32_t                played_low;
  uint64_t                offset_frames;  /* frames dropped by flushes, counted as played */
  pa_usec_t               last_time;
  int64_t                 since_underrun;
  int                     want_ready, want_started, want_underflow, want_request, want_drained;
  pa_operation           *drain_op;
  int                     wrote_last;     /* the program wrote in its last write callback */

  /* recording */
  size_t                  peeked;         /* bytes given by pa_stream_peek, not yet dropped */
  int                     want_read, want_overflow;
  int64_t                 captured;       /* bytes the reader has kept */

  pa_time_event          *timing_event;
  pa_timing_info          timing;
  int                     timing_valid;
  void                   *scratch;
  size_t                  scratch_size;
};

static uint32_t next_index = 1;

/* --- small things ---------------------------------------------------------------- */

pa_stream *pa__stream_next(pa_stream *s)
{
  return s->next;
}

void pa__stream_set_next(pa_stream *s, pa_stream *next)
{
  s->next = next;
}

uint32_t pa__stream_index(pa_stream *s)
{
  return s->index;
}

static void set_state(pa_stream *s, pa_stream_state_t st)
{
  if (s->state == st)
    return;
  pa_stream_ref(s);
  s->state = st;
  if (s->state_cb)
    s->state_cb(s, s->state_ud);
  pa_stream_unref(s);
}

static size_t frame_size(const pa_stream *s)
{
  return pa_frame_size(&s->ss);
}

/* SoundStream's played count, widened past its 32 bits. */
static int debug_on = -1;
static int debug(void)
{
  if (debug_on < 0)
    debug_on = getenv("RISCOS_PULSE_DEBUG") != NULL;
  return debug_on;
}

static void update_played(pa_stream *s)
{
  long r[8] = { s->handle };
  if (s->handle == 0)
    return;
  if (pa__swi(XSoundStream_Info, r)) {
    if (debug())
      fprintf(stderr, "libpulse: SoundStream_Info %lx: %s\n", s->handle, (const char *)(r[0] + 4));
    return;
  }
  if (debug())
    fprintf(stderr, "libpulse: info queued %ld ring %ld underruns %ld played %ld rate %ld\n", r[1], r[2], r[3], r[4], r[5]);
  s->played += (uint32_t)((uint32_t)r[4] - s->played_low);
  s->played_low = (uint32_t)r[4];
}

static uint32_t ss_queued(pa_stream *s)
{
  long r[8] = { s->handle };
  if (s->handle == 0 || pa__swi(XSoundStream_Info, r))
    return 0;
  return (uint32_t)r[1];
}

/* --- the handler's volume ---------------------------------------------------------- */

static void handler_numbers(uint8_t set[16])
{
  long r[8] = { 0 };
  memset(set, 0, 16);
  if (pa__swi(XSharedSound_HandlerInfo, r))
    return;
  for (long n = r[0]; n > 0 && n < 128;) {
    set[n >> 3] |= (uint8_t)(1u << (n & 7));
    memset(r, 0, sizeof(long) * 8);
    r[0] = n;
    if (pa__swi(XSharedSound_HandlerInfo, r))
      break;
    n = r[0];
  }
}

static void apply_volume(pa_stream *s)
{
  double l = 0, r = 0;
  unsigned nl = 0, nr = 0;
  if (s->muted) {
    l = r = 0;
  } else {
    for (unsigned i = 0; i < s->volume.channels; i++) {
      double v = pa_sw_volume_to_linear(s->volume.values[i] > PA_VOLUME_NORM ? PA_VOLUME_NORM : s->volume.values[i]);
      pa_channel_position_t p = i < s->map.channels ? s->map.map[i] : PA_CHANNEL_POSITION_MONO;
      int left = p == PA_CHANNEL_POSITION_FRONT_LEFT || p == PA_CHANNEL_POSITION_REAR_LEFT ||
                 p == PA_CHANNEL_POSITION_SIDE_LEFT || p == PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER;
      int right = p == PA_CHANNEL_POSITION_FRONT_RIGHT || p == PA_CHANNEL_POSITION_REAR_RIGHT ||
                  p == PA_CHANNEL_POSITION_SIDE_RIGHT || p == PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER;
      if (left || !right) { l += v; nl++; }
      if (right || !left) { r += v; nr++; }
    }
    l = nl ? l / nl : 1.0;
    r = nr ? r / nr : 1.0;
  }
  if (s->handler != 0) {
    long reg[8] = { (long)s->handler, (long)(((uint32_t)(l * 65535.0 + 0.5) << 16) | (uint32_t)(r * 65535.0 + 0.5)) };
    s->gain[0] = s->gain[1] = 1.0f;
    if (!pa__swi(XSharedSound_HandlerVolume, reg))
      return;
  }
  s->gain[0] = (float)l;
  s->gain[1] = (float)r;
}

int pa__stream_set_volume(pa_stream *s, const pa_cvolume *v, int mute, int set_volume, int set_mute)
{
  if (set_volume) {
    if (v->channels == s->ss.channels)
      s->volume = *v;
    else
      pa_cvolume_set(&s->volume, s->ss.channels, pa_cvolume_max(v));
  }
  if (set_mute)
    s->muted = mute;
  apply_volume(s);
  pa__context_notify_sink_input(s->c, PA_SUBSCRIPTION_EVENT_CHANGE, s->index);
  return 0;
}

/* --- formats: any PulseAudio sample to float, then folded to stereo ---------------- */

static float ulaw(uint8_t u)
{
  int t;
  u = (uint8_t)~u;
  t = ((u & 0x0F) << 3) + 0x84;
  t <<= (u & 0x70) >> 4;
  return (float)((u & 0x80) ? (0x84 - t) : (t - 0x84)) / 32768.0f;
}

static float alaw(uint8_t a)
{
  int t, seg;
  a ^= 0x55;
  t = (a & 0x0F) << 4;
  seg = (a & 0x70) >> 4;
  if (seg == 0) t += 8;
  else if (seg == 1) t += 0x108;
  else { t += 0x108; t <<= seg - 1; }
  return (float)((a & 0x80) ? t : -t) / 32768.0f;
}

static float sample(const uint8_t *p, pa_sample_format_t f)
{
  union { uint32_t u; float f; } x;
  switch (f) {
  case PA_SAMPLE_U8:        return ((int)p[0] - 128) / 128.0f;
  case PA_SAMPLE_ALAW:      return alaw(p[0]);
  case PA_SAMPLE_ULAW:      return ulaw(p[0]);
  case PA_SAMPLE_S16LE:     return (int16_t)(p[0] | p[1] << 8) / 32768.0f;
  case PA_SAMPLE_S16BE:     return (int16_t)(p[1] | p[0] << 8) / 32768.0f;
  case PA_SAMPLE_FLOAT32LE: x.u = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; return x.f;
  case PA_SAMPLE_FLOAT32BE: x.u = (uint32_t)p[3] | (uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24; return x.f;
  case PA_SAMPLE_S32LE:     return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24) / 2147483648.0f;
  case PA_SAMPLE_S32BE:     return (int32_t)((uint32_t)p[3] | (uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24) / 2147483648.0f;
  case PA_SAMPLE_S24LE:     return (int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) / 2147483648.0f;
  case PA_SAMPLE_S24BE:     return (int32_t)((uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24) / 2147483648.0f;
  case PA_SAMPLE_S24_32LE:  return (int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) / 2147483648.0f;
  case PA_SAMPLE_S24_32BE:  return (int32_t)((uint32_t)p[3] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 24) / 2147483648.0f;
  default:                  return 0.0f;
  }
}

/* The fold-down: each channel's share of left and right, by its position,
 * scaled so that a full-scale signal in every channel cannot clip. */
static void fold_coefficients(const pa_stream *s, float cl[], float cr[])
{
  float sl = 0, sr = 0;
  unsigned n = s->ss.channels;
  for (unsigned i = 0; i < n; i++) {
    pa_channel_position_t p = i < s->map.channels ? s->map.map[i] : PA_CHANNEL_POSITION_INVALID;
    float l = 0, r = 0;
    switch (p) {
    case PA_CHANNEL_POSITION_MONO:
      l = r = 1.0f; break;
    case PA_CHANNEL_POSITION_FRONT_LEFT: case PA_CHANNEL_POSITION_TOP_FRONT_LEFT:
      l = 1.0f; break;
    case PA_CHANNEL_POSITION_FRONT_RIGHT: case PA_CHANNEL_POSITION_TOP_FRONT_RIGHT:
      r = 1.0f; break;
    case PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER:
      l = 0.9f; r = 0.3f; break;
    case PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER:
      r = 0.9f; l = 0.3f; break;
    case PA_CHANNEL_POSITION_REAR_LEFT: case PA_CHANNEL_POSITION_SIDE_LEFT:
    case PA_CHANNEL_POSITION_TOP_REAR_LEFT:
      l = 0.707f; break;
    case PA_CHANNEL_POSITION_REAR_RIGHT: case PA_CHANNEL_POSITION_SIDE_RIGHT:
    case PA_CHANNEL_POSITION_TOP_REAR_RIGHT:
      r = 0.707f; break;
    case PA_CHANNEL_POSITION_FRONT_CENTER: case PA_CHANNEL_POSITION_REAR_CENTER:
    case PA_CHANNEL_POSITION_TOP_CENTER: case PA_CHANNEL_POSITION_TOP_FRONT_CENTER:
    case PA_CHANNEL_POSITION_TOP_REAR_CENTER:
      l = r = 0.707f; break;
    case PA_CHANNEL_POSITION_LFE:
      l = r = 0.5f; break;
    default:                              /* aux: alternate sides */
      if (n == 1) l = r = 1.0f;
      else if (i & 1) r = 1.0f;
      else l = 1.0f;
      break;
    }
    cl[i] = l;
    cr[i] = r;
    sl += l;
    sr += r;
  }
  if (sl > 1.0f || sr > 1.0f) {
    float m = sl > sr ? sl : sr;
    for (unsigned i = 0; i < n; i++) {
      cl[i] /= m;
      cr[i] /= m;
    }
  }
}

static inline int16_t to16(float v)
{
  v *= 32767.0f;
  if (v > 32767.0f) return 32767;
  if (v < -32768.0f) return -32768;
  return (int16_t)lrintf(v);
}

/* frames of the program's bytes to 16-bit stereo, left then right. */
static void convert(const pa_stream *s, const uint8_t *in, int16_t *out, size_t frames,
                    const float *cl, const float *cr)
{
  unsigned ch = s->ss.channels;
  size_t bs = pa_sample_size(&s->ss);
  float gl = s->gain[0], gr = s->gain[1];

  if (s->ss.format == PA_SAMPLE_S16LE && ch == 2 && gl == 1.0f && gr == 1.0f) {
    memcpy(out, in, frames * 4);
    return;
  }
  for (size_t f = 0; f < frames; f++) {
    float l = 0, r = 0;
    for (unsigned c = 0; c < ch; c++) {
      float v = sample(in, s->ss.format);
      in += bs;
      l += v * cl[c];
      r += v * cr[c];
    }
    out[2 * f] = to16(l * gl);
    out[2 * f + 1] = to16(r * gr);
  }
}

/* The other way, for recording: a sample in the stream's format. */
static void put_sample(uint8_t *p, pa_sample_format_t f, float v)
{
  union { uint32_t u; float f; } x;
  int32_t i;

  if (v > 1.0f) v = 1.0f;
  if (v < -1.0f) v = -1.0f;
  switch (f) {
  case PA_SAMPLE_U8:
    p[0] = (uint8_t)(lrintf(v * 127.0f) + 128);
    break;
  case PA_SAMPLE_S16LE: case PA_SAMPLE_S16BE:
    i = lrintf(v * 32767.0f);
    if (f == PA_SAMPLE_S16LE) { p[0] = (uint8_t)i; p[1] = (uint8_t)(i >> 8); }
    else { p[1] = (uint8_t)i; p[0] = (uint8_t)(i >> 8); }
    break;
  case PA_SAMPLE_FLOAT32LE: case PA_SAMPLE_FLOAT32BE:
    x.f = v;
    if (f == PA_SAMPLE_FLOAT32LE) { p[0] = (uint8_t)x.u; p[1] = (uint8_t)(x.u >> 8); p[2] = (uint8_t)(x.u >> 16); p[3] = (uint8_t)(x.u >> 24); }
    else { p[3] = (uint8_t)x.u; p[2] = (uint8_t)(x.u >> 8); p[1] = (uint8_t)(x.u >> 16); p[0] = (uint8_t)(x.u >> 24); }
    break;
  case PA_SAMPLE_S32LE: case PA_SAMPLE_S32BE:
    i = (int32_t)lrint((double)v * 2147483647.0);
    if (f == PA_SAMPLE_S32LE) { p[0] = (uint8_t)i; p[1] = (uint8_t)(i >> 8); p[2] = (uint8_t)(i >> 16); p[3] = (uint8_t)(i >> 24); }
    else { p[3] = (uint8_t)i; p[2] = (uint8_t)(i >> 8); p[1] = (uint8_t)(i >> 16); p[0] = (uint8_t)(i >> 24); }
    break;
  case PA_SAMPLE_S24LE: case PA_SAMPLE_S24BE:
    i = lrintf(v * 8388607.0f);
    if (f == PA_SAMPLE_S24LE) { p[0] = (uint8_t)i; p[1] = (uint8_t)(i >> 8); p[2] = (uint8_t)(i >> 16); }
    else { p[2] = (uint8_t)i; p[1] = (uint8_t)(i >> 8); p[0] = (uint8_t)(i >> 16); }
    break;
  case PA_SAMPLE_S24_32LE: case PA_SAMPLE_S24_32BE:
    i = lrintf(v * 8388607.0f);
    if (f == PA_SAMPLE_S24_32LE) { p[0] = (uint8_t)i; p[1] = (uint8_t)(i >> 8); p[2] = (uint8_t)(i >> 16); p[3] = (uint8_t)(i >> 24); }
    else { p[3] = (uint8_t)i; p[2] = (uint8_t)(i >> 8); p[1] = (uint8_t)(i >> 16); p[0] = (uint8_t)(i >> 24); }
    break;
  default:
    memset(p, 0, pa_sample_size_of_format(f));
    break;
  }
}

/* 16-bit stereo to frames of the stream's format and channels: a channel
 * on the left takes the left, on the right the right, anything else
 * (mono, centre, LFE, rear centre, aux) both halved.  The common case,
 * S16LE stereo, is a copy. */
static void unconvert(const pa_stream *s, const int16_t *in, uint8_t *out, size_t frames)
{
  unsigned ch = s->ss.channels;
  size_t   bs = pa_sample_size(&s->ss);

  if (s->ss.format == PA_SAMPLE_S16LE && ch == 2) {
    memcpy(out, in, frames * 4);
    return;
  }
  for (size_t f = 0; f < frames; f++) {
    float l = in[2 * f] / 32768.0f, r = in[2 * f + 1] / 32768.0f;
    for (unsigned c = 0; c < ch; c++) {
      pa_channel_position_t p = c < s->map.channels ? s->map.map[c] : PA_CHANNEL_POSITION_MONO;
      float v;
      switch (p) {
      case PA_CHANNEL_POSITION_FRONT_LEFT: case PA_CHANNEL_POSITION_REAR_LEFT:
      case PA_CHANNEL_POSITION_SIDE_LEFT: case PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER:
      case PA_CHANNEL_POSITION_TOP_FRONT_LEFT: case PA_CHANNEL_POSITION_TOP_REAR_LEFT:
        v = l; break;
      case PA_CHANNEL_POSITION_FRONT_RIGHT: case PA_CHANNEL_POSITION_REAR_RIGHT:
      case PA_CHANNEL_POSITION_SIDE_RIGHT: case PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER:
      case PA_CHANNEL_POSITION_TOP_FRONT_RIGHT: case PA_CHANNEL_POSITION_TOP_REAR_RIGHT:
        v = r; break;
      default:
        v = (l + r) * 0.5f; break;
      }
      put_sample(out, s->ss.format, v);
      out += bs;
    }
  }
}

/* --- SoundStream -------------------------------------------------------------------- */

static int ss_open(pa_stream *s, uint32_t rate)
{
  uint8_t before[16], after[16];
  char name[32];
  const char *app = pa__context_name(s->c);
  long r[8] = { 0 };

  snprintf(name, sizeof name, "%s", app != NULL && app[0] ? app : (s->name ? s->name : "PulseAudio"));
  handler_numbers(before);
  r[0] = 0;
  r[1] = (long)rate;
  r[2] = (long)(uintptr_t)name;
  r[3] = (long)(s->chunk_frames * 4u > RING_ASK ? s->chunk_frames * 4u : RING_ASK);
  if (pa__swi(XSoundStream_Open, r)) {
    if (debug())
      fprintf(stderr, "libpulse: SoundStream_Open: %s\n", (const char *)(r[0] + 4));
    return -1;
  }
  s->handle = r[0];
  if (debug())
    fprintf(stderr, "libpulse: SoundStream_Open %u Hz -> handle %lx, rate %ld, ring %ld, output %ld\n", rate, r[0], r[1], r[2], r[3]);
  s->ring_bytes = (uint32_t)r[2];
  s->played = 0;
  s->played_low = 0;
  handler_numbers(after);
  s->handler = 0;
  for (unsigned n = 1; n < 128; n++)
    if ((after[n >> 3] & (1u << (n & 7))) && !(before[n >> 3] & (1u << (n & 7)))) {
      if (s->handler != 0) {              /* two new ones: someone else opened too */
        s->handler = 0;
        break;
      }
      s->handler = n;
    }
  apply_volume(s);
  return 0;
}

static void ss_close(pa_stream *s, int at_once)
{
  long r[8] = { s->handle, at_once ? 1 : 0 };
  if (s->handle == 0)
    return;
  (void)pa__swi(XSoundStream_Close, r);
  s->handle = 0;
  s->handler = 0;
}

/* Writes all of out (16-bit stereo), a few milliseconds at a time, without
 * SoundStream's own wait: a stream being torn down must never be left
 * inside SoundStream_Write.  Returns 0, or -1 if told to stop. */
static int ss_write(pa_stream *s, const int16_t *out, size_t frames)
{
  size_t done = 0, bytes = frames * 4;
  while (done < bytes) {
    long r[8] = { s->handle, (long)(uintptr_t)((const uint8_t *)out + done), (long)(bytes - done), 0 };
    if (__atomic_load_n(&s->quit, __ATOMIC_ACQUIRE) || __atomic_load_n(&s->reopen, __ATOMIC_ACQUIRE))
      return -1;
    if (pa__swi(XSoundStream_Write, r)) {
      if (debug())
        fprintf(stderr, "libpulse: SoundStream_Write: %s\n", (const char *)(r[0] + 4));
      return -1;
    }
    done += (size_t)r[2];
    if (done < bytes) {
      /* The ring is full: sleep about half a chunk (the ring drains at the rate). */
      struct timespec ts = { 0, (long)(CHUNK_MS * 1000000L / 2) };
      nanosleep(&ts, NULL);
    }
  }
  return 0;
}

/* --- the feeder thread ------------------------------------------------------------- */

static void wake_loop(pa_stream *s)
{
  pa__context_wake(s->c);
}

static void request_if_room(pa_stream *s)
{
  /* Under lock: ask the program for more once a minreq's worth is free. */
  if (s->attr.tlength > s->len && s->attr.tlength - s->len >= s->attr.minreq && !s->want_request) {
    s->want_request = 1;
    wake_loop(s);
  }
}

static void *feeder(void *arg)
{
  pa_stream *s = arg;
  size_t     fs = frame_size(s);
  size_t     chunk_bytes;
  uint8_t   *in;
  int16_t   *out;
  float      cl[PA_CHANNELS_MAX], cr[PA_CHANNELS_MAX];

  fold_coefficients(s, cl, cr);
  pthread_mutex_lock(&s->lock);
  chunk_bytes = s->chunk_frames * fs;
  in = pa_xmalloc(chunk_bytes);
  out = pa_xmalloc(s->chunk_frames * 4u);
  while (!s->quit) {
    size_t n, first;
    if (s->reopen) {
      uint32_t rate = s->new_rate;
      pthread_mutex_unlock(&s->lock);
      ss_close(s, 1);
      s->ss.rate = rate;
      s->chunk_frames = rate * CHUNK_MS / 1000u;
      (void)ss_open(s, rate);
      pthread_mutex_lock(&s->lock);
      pa_xfree(in);
      pa_xfree(out);
      chunk_bytes = s->chunk_frames * fs;
      in = pa_xmalloc(chunk_bytes);
      out = pa_xmalloc(s->chunk_frames * 4u);
      s->reopen = 0;
      continue;
    }
    if (s->corked || s->len == 0 ||
        (!s->playing && s->len < s->attr.prebuf && !s->triggered && !s->draining)) {
      struct timespec ts;
      if (s->len == 0 && s->playing && !s->corked) {
        /* Nothing to give: an underrun once SoundStream's ring is empty too. */
        pthread_mutex_unlock(&s->lock);
        uint32_t q = ss_queued(s);
        pthread_mutex_lock(&s->lock);
        if (q == 0 && s->len == 0 && !s->draining) {
          s->playing = 0;
          s->triggered = 0;
          s->since_underrun = 0;
          s->want_underflow = 1;
          wake_loop(s);
        }
      }
      if (s->draining && s->len == 0) {
        pthread_mutex_unlock(&s->lock);
        uint32_t q = ss_queued(s);
        pthread_mutex_lock(&s->lock);
        if (q == 0 && s->len == 0 && s->draining) {
          s->draining = 0;
          s->playing = 0;
          s->want_drained = 1;
          wake_loop(s);
        }
      }
      clock_gettime(CLOCK_REALTIME, &ts);
      ts.tv_nsec += 5 * 1000000L;
      if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
      }
      pthread_cond_timedwait(&s->cond, &s->lock, &ts);
      continue;
    }
    if (!s->playing) {
      s->playing = 1;
      s->want_started = 1;
      wake_loop(s);
    }
    n = s->len < chunk_bytes ? s->len : chunk_bytes;
    n -= n % fs;
    if (n == 0) {                         /* less than a frame: wait for the rest */
      s->len = 0;
      continue;
    }
    first = s->cap - s->rd < n ? s->cap - s->rd : n;
    memcpy(in, s->buf + s->rd, first);
    memcpy(in + first, s->buf, n - first);
    s->rd = (s->rd + n) % s->cap;
    s->len -= n;
    s->read_index += (int64_t)n;
    s->since_underrun += (int64_t)n;
    request_if_room(s);
    pthread_mutex_unlock(&s->lock);
    convert(s, in, out, n / fs, cl, cr);
    (void)ss_write(s, out, n / fs);
    pthread_mutex_lock(&s->lock);
  }
  pthread_mutex_unlock(&s->lock);
  pa_xfree(in);
  pa_xfree(out);
  return NULL;
}

/* The reader thread of a record stream: SoundStream's input stream into
 * the stream's buffer, a few milliseconds at a time (SoundStream_Read
 * without its wait, so a stream being torn down is never left inside
 * it).  A full buffer loses its oldest bytes (an overflow), unless the
 * program has some of them peeked, when the newest are lost instead. */
static void *recorder(void *arg)
{
  pa_stream *s = arg;
  size_t     fs = frame_size(s), chunk = s->chunk_frames;
  int16_t   *in = pa_xmalloc(chunk * 4u);
  uint8_t   *out = pa_xmalloc(chunk * fs);

  pthread_mutex_lock(&s->lock);
  while (!s->quit) {
    long   r[8] = { s->handle, (long)(uintptr_t)in, (long)(chunk * 4u), 0 };
    size_t frames, n;

    pthread_mutex_unlock(&s->lock);
    if (pa__swi(XSoundStream_Read, r)) {
      if (debug())
        fprintf(stderr, "libpulse: SoundStream_Read: %s\n", (const char *)(r[0] + 4));
      r[2] = 0;
    }
    frames = (size_t)r[2] / 4u;
    if (frames > 0)
      unconvert(s, in, out, frames);
    pthread_mutex_lock(&s->lock);
    if (frames == 0) {
      struct timespec ts;
      clock_gettime(CLOCK_REALTIME, &ts);
      ts.tv_nsec += (long)(CHUNK_MS * 1000000L / 2);
      if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
      }
      pthread_cond_timedwait(&s->cond, &s->lock, &ts);
      continue;
    }
    if (s->corked)
      continue;
    n = frames * fs;
    if (s->len + n > s->cap) {
      size_t over = s->len + n - s->cap;
      if (s->peeked > 0 || over > s->len) {
        n = s->cap - s->len;               /* the newest lost */
        n -= n % fs;
      } else {
        s->rd = (s->rd + over) % s->cap;   /* the oldest lost */
        s->len -= over;
        s->read_index += (int64_t)over;
      }
      s->want_overflow = 1;
    }
    {
      size_t wr = (s->rd + s->len) % s->cap, first = s->cap - wr < n ? s->cap - wr : n;
      memcpy(s->buf + wr, out, first);
      memcpy(s->buf, out + first, n - first);
    }
    s->len += n;
    s->captured += (int64_t)n;
    s->write_index += (int64_t)n;
    if (!s->playing) {
      s->playing = 1;
      s->want_started = 1;
    }
    if (s->len >= s->attr.fragsize || s->want_overflow) {
      s->want_read = 1;
      wake_loop(s);
    }
  }
  pthread_mutex_unlock(&s->lock);
  pa_xfree(in);
  pa_xfree(out);
  return NULL;
}

/* --- in the program's main loop ----------------------------------------------------- */

static void fill_timing(pa_stream *s)
{
  pa_timing_info *t = &s->timing;
  pa_usec_t played;
  memset(t, 0, sizeof *t);
  pa_gettimeofday(&t->timestamp);
  t->synchronized_clocks = 1;
  if (s->direction == PA_STREAM_RECORD) {
    pthread_mutex_lock(&s->lock);
    t->playing = !s->corked;
    t->write_index = s->write_index;      /* captured */
    t->read_index = s->read_index;        /* read by the program */
    t->source_usec = pa_bytes_to_usec((uint64_t)ss_queued(s) / 4u * frame_size(s), &s->ss);
    pthread_mutex_unlock(&s->lock);
    s->timing_valid = 1;
    return;
  }
  update_played(s);
  played = s->played / 4u + s->offset_frames;
  t->sink_usec = SINK_LATENCY + (pa_usec_t)ss_queued(s) / 4u * PA_USEC_PER_SEC / (s->ss.rate ? s->ss.rate : 1);
  t->transport_usec = 0;
  pthread_mutex_lock(&s->lock);
  t->playing = s->playing && !s->corked;
  t->write_index = s->write_index;
  t->read_index = (int64_t)(played * frame_size(s));
  t->since_underrun = s->since_underrun;
  pthread_mutex_unlock(&s->lock);
  t->configured_sink_usec = SINK_LATENCY;
  s->timing_valid = 1;
}

static void timing_tick(pa_mainloop_api *a, pa_time_event *e, const struct timeval *tv, void *userdata)
{
  pa_stream *s = userdata;
  (void)a;
  (void)tv;
  if (s->state != PA_STREAM_READY)
    return;
  fill_timing(s);
  pa_context_rttime_restart(s->c, e, pa_rtclock_now() + TIMING_PERIOD);
  if (s->latency_cb)
    s->latency_cb(s, s->latency_ud);
}

void pa__stream_dispatch(pa_stream *s)
{
  int ready, started, underflow, request, drained;
  pa_operation *op;

  pa_stream_ref(s);
  if (debug())
    fprintf(stderr, "libpulse: stream dispatch\n");
  pthread_mutex_lock(&s->lock);
  int read = s->want_read, overflow = s->want_overflow;
  s->want_read = s->want_overflow = 0;
  ready = s->want_ready;
  started = s->want_started;
  underflow = s->want_underflow;
  request = s->want_request;
  drained = s->want_drained;
  s->want_ready = s->want_started = s->want_underflow = s->want_drained = 0;
  op = drained ? s->drain_op : NULL;
  if (drained)
    s->drain_op = NULL;
  pthread_mutex_unlock(&s->lock);

  if (ready && s->state == PA_STREAM_CREATING) {
    set_state(s, PA_STREAM_READY);
    if (s->flags & PA_STREAM_AUTO_TIMING_UPDATE) {
      fill_timing(s);
      s->timing_event = pa_context_rttime_new(s->c, pa_rtclock_now() + TIMING_PERIOD, timing_tick, s);
    }
  }
  if (s->state == PA_STREAM_READY) {
    if (started && s->started_cb)
      s->started_cb(s, s->started_ud);
    if (underflow && s->underflow_cb)
      s->underflow_cb(s, s->underflow_ud);
    if (overflow && s->overflow_cb)
      s->overflow_cb(s, s->overflow_ud);
    if (read && s->read_cb != NULL && s->direction == PA_STREAM_RECORD) {
      size_t n;
      pthread_mutex_lock(&s->lock);
      n = s->len;
      pthread_mutex_unlock(&s->lock);
      if (n > 0)
        s->read_cb(s, n, s->read_ud);
    }
    if (request) {
      size_t w;
      pthread_mutex_lock(&s->lock);
      s->want_request = 0;
      w = s->attr.tlength > s->len ? s->attr.tlength - s->len : 0;
      pthread_mutex_unlock(&s->lock);
      if (w > 0 && s->write_cb) {
        int64_t before = s->write_index;
        if (debug())
          fprintf(stderr, "libpulse: write request %zu\n", w);
        s->write_cb(s, w, s->write_ud);
        s->wrote_last = s->write_index != before;
        /* Less than asked for and still short of starting: ask again (the
         * feeder asks once it is taking data; a program that wrote nothing
         * is not asked again until it is). */
        pthread_mutex_lock(&s->lock);
        if (s->wrote_last && !s->playing && s->state == PA_STREAM_READY)
          request_if_room(s);
        pthread_mutex_unlock(&s->lock);
      }
    }
  }
  if (op != NULL) {
    void *ud;
    pa_stream_success_cb_t cb = (pa_stream_success_cb_t)pa__operation_callback(op, &ud);
    if (pa__operation_running(op)) {
      if (cb)
        cb(s, 1, ud);
      pa__operation_done(op);
    }
    pa_operation_unref(op);               /* the stream's */
  }
  pa_stream_unref(s);
}

/* --- creating and connecting ------------------------------------------------------- */

static pa_stream *stream_new(pa_context *c, const char *name, const pa_sample_spec *ss,
                             const pa_channel_map *map, const pa_proplist *p)
{
  pa_stream *s;
  if (c == NULL || ss == NULL || !pa_sample_spec_valid(ss)) {
    if (c)
      pa__context_set_error(c, PA_ERR_INVALID);
    return NULL;
  }
  if (map != NULL && !pa_channel_map_compatible(map, ss)) {
    pa__context_set_error(c, PA_ERR_INVALID);
    return NULL;
  }
  s = pa_xmalloc0(sizeof *s);
  s->ref = 1;
  s->c = pa_context_ref(c);
  s->ss = *ss;
  if (map != NULL)
    s->map = *map;
  else if (pa_channel_map_init_auto(&s->map, ss->channels, PA_CHANNEL_MAP_AIFF) == NULL)
    pa_channel_map_init_extend(&s->map, ss->channels, PA_CHANNEL_MAP_AIFF);
  s->proplist = p != NULL ? pa_proplist_copy(p) : pa_proplist_new();
  if (name != NULL)
    pa_proplist_sets(s->proplist, "media.name", name);
  s->name = pa_xstrdup(name != NULL ? name : pa_proplist_gets(s->proplist, "media.name"));
  s->format = pa_format_info_from_sample_spec(&s->ss, &s->map);
  s->state = PA_STREAM_UNCONNECTED;
  s->index = PA_INVALID_INDEX;
  pa_cvolume_set(&s->volume, ss->channels, PA_VOLUME_NORM);
  s->gain[0] = s->gain[1] = 1.0f;
  pthread_mutex_init(&s->lock, NULL);
  pthread_cond_init(&s->cond, NULL);
  pa__context_add_stream(c, s);
  s->listed = 1;
  return s;
}

EXPORT pa_stream *pa_stream_new_with_proplist(pa_context *c, const char *name, const pa_sample_spec *ss,
                                              const pa_channel_map *map, pa_proplist *p)
{
  return stream_new(c, name, ss, map, p);
}

EXPORT pa_stream *pa_stream_new(pa_context *c, const char *name, const pa_sample_spec *ss,
                                const pa_channel_map *map)
{
  return stream_new(c, name, ss, map, NULL);
}

EXPORT pa_stream *pa_stream_new_extended(pa_context *c, const char *name, pa_format_info *const *formats,
                                         unsigned int n_formats, pa_proplist *p)
{
  for (unsigned i = 0; i < n_formats; i++) {
    pa_sample_spec ss;
    pa_channel_map map;
    if (formats[i] == NULL || !pa_format_info_is_pcm(formats[i]))
      continue;
    if (pa_format_info_to_sample_spec(formats[i], &ss, &map) == 0)
      return stream_new(c, name, &ss, &map, p);
    /* A PCM format with properties left open: the sink's own. */
    if (pa_format_info_get_sample_format(formats[i], &ss.format) != 0)
      ss.format = PA_SAMPLE_S16LE;
    if (pa_format_info_get_rate(formats[i], &ss.rate) != 0)
      ss.rate = pa__output_rate() ? pa__output_rate() : 48000;
    if (pa_format_info_get_channels(formats[i], &ss.channels) != 0)
      ss.channels = 2;
    return stream_new(c, name, &ss, pa_format_info_get_channel_map(formats[i], &map) == 0 ? &map : NULL, p);
  }
  pa__context_set_error(c, PA_ERR_NOTSUPPORTED);
  return NULL;
}

static void teardown(pa_stream *s)
{
  if (s->feeder_running) {
    pthread_mutex_lock(&s->lock);
    s->quit = 1;
    pthread_cond_broadcast(&s->cond);
    pthread_mutex_unlock(&s->lock);
    pthread_join(s->feeder, NULL);
    s->feeder_running = 0;
  }
  ss_close(s, 1);
  if (s->timing_event != NULL) {
    pa__context_api(s->c)->time_free(s->timing_event);
    s->timing_event = NULL;
  }
  if (s->drain_op != NULL) {
    pa_operation_cancel(s->drain_op);
    pa_operation_unref(s->drain_op);
    s->drain_op = NULL;
  }
}

static void stream_free(pa_stream *s)
{
  teardown(s);
  if (s->listed)
    pa__context_remove_stream(s->c, s);
  pa_context_unref(s->c);
  pthread_mutex_destroy(&s->lock);
  pthread_cond_destroy(&s->cond);
  pa_xfree(s->buf);
  pa_xfree(s->scratch);
  pa_xfree(s->name);
  pa_proplist_free(s->proplist);
  pa_format_info_free(s->format);
  pa_xfree(s);
}

EXPORT pa_stream *pa_stream_ref(pa_stream *s)
{
  s->ref++;
  return s;
}

EXPORT void pa_stream_unref(pa_stream *s)
{
  if (s == NULL || --s->ref > 0)
    return;
  stream_free(s);
}

void pa__stream_context_gone(pa_stream *s)
{
  int was = s->state == PA_STREAM_READY || s->state == PA_STREAM_CREATING;
  pa_stream_ref(s);
  teardown(s);
  if (s->listed) {
    pa__context_remove_stream(s->c, s);
    s->listed = 0;
  }
  if (was)
    set_state(s, PA_STREAM_FAILED);
  pa_stream_unref(s);
}

static void apply_attr(pa_stream *s, const pa_buffer_attr *a)
{
  size_t fs = frame_size(s), bps = pa_bytes_per_second(&s->ss);
  pa_buffer_attr r;
  r.maxlength = a && a->maxlength != (uint32_t)-1 ? a->maxlength : 4u * 1024u * 1024u;
  r.tlength = a && a->tlength != (uint32_t)-1 && a->tlength ? a->tlength : (uint32_t)(bps * 2);
  r.minreq = a && a->minreq != (uint32_t)-1 && a->minreq ? a->minreq : (uint32_t)(bps / 50);
  if (r.tlength > MAX_BUFFER)
    r.tlength = MAX_BUFFER;
  if (r.tlength < 2u * s->chunk_frames * fs)
    r.tlength = (uint32_t)(2u * s->chunk_frames * fs);
  r.tlength -= r.tlength % (uint32_t)fs;
  if (r.minreq > r.tlength / 2)
    r.minreq = r.tlength / 2;
  if (r.minreq < fs)
    r.minreq = (uint32_t)fs;
  r.minreq -= r.minreq % (uint32_t)fs;
  r.prebuf = a && a->prebuf != (uint32_t)-1 ? a->prebuf : r.tlength - r.minreq;
  if (r.prebuf > r.tlength)
    r.prebuf = r.tlength;
  r.prebuf -= r.prebuf % (uint32_t)fs;
  if (r.maxlength < r.tlength)
    r.maxlength = r.tlength;
  r.fragsize = (uint32_t)-1;
  s->attr = r;
}

EXPORT int pa_stream_connect_playback(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags,
                                      const pa_cvolume *volume, pa_stream *sync_stream)
{
  (void)sync_stream;
  if (s->state != PA_STREAM_UNCONNECTED || pa_context_get_state(s->c) != PA_CONTEXT_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  if (dev != NULL && strcmp(dev, "riscos") != 0 && strcmp(dev, "@DEFAULT_SINK@") != 0) {
    pa__context_set_error(s->c, PA_ERR_NOENTITY);
    return -PA_ERR_NOENTITY;
  }
  if (s->ss.rate < 8000 || s->ss.rate > 192000) {
    pa__context_set_error(s->c, PA_ERR_NOTSUPPORTED);
    return -PA_ERR_NOTSUPPORTED;
  }
  s->direction = PA_STREAM_PLAYBACK;
  s->flags = flags;
  s->chunk_frames = s->ss.rate * CHUNK_MS / 1000u;
  apply_attr(s, attr);
  if (volume != NULL && pa_cvolume_valid(volume)) {
    if (volume->channels == s->ss.channels)
      s->volume = *volume;
    else
      pa_cvolume_set(&s->volume, s->ss.channels, pa_cvolume_max(volume));
  }
  s->muted = (flags & PA_STREAM_START_MUTED) != 0;
  if (ss_open(s, s->ss.rate) != 0) {
    pa__context_set_error(s->c, PA_ERR_CONNECTIONREFUSED);
    return -PA_ERR_CONNECTIONREFUSED;
  }
  s->cap = s->attr.tlength * 2u;
  s->buf = pa_xmalloc(s->cap);
  s->corked = (flags & PA_STREAM_START_CORKED) != 0;
  s->index = next_index++;
  if (pthread_create(&s->feeder, NULL, feeder, s) != 0) {
    ss_close(s, 1);
    pa__context_set_error(s->c, PA_ERR_INTERNAL);
    return -PA_ERR_INTERNAL;
  }
  s->feeder_running = 1;
  set_state(s, PA_STREAM_CREATING);
  pthread_mutex_lock(&s->lock);
  s->want_ready = 1;
  s->want_request = 1;
  pthread_mutex_unlock(&s->lock);
  pa__context_wake(s->c);
  pa__context_notify_sink_input(s->c, PA_SUBSCRIPTION_EVENT_NEW, s->index);
  return 0;
}

EXPORT int pa_stream_connect_record(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags)
{
  size_t   fs, bps;
  long     device = 0;
  char     name[32];
  const char *app;
  long     r[8] = { 0 };

  if (s->state != PA_STREAM_UNCONNECTED || pa_context_get_state(s->c) != PA_CONTEXT_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  if (dev != NULL && (device = pa__source_device(dev)) < 0) {
    pa__context_set_error(s->c, PA_ERR_NOENTITY);
    return -PA_ERR_NOENTITY;
  }
  if (s->ss.rate < 8000 || s->ss.rate > 192000 || s->ss.format == PA_SAMPLE_ALAW ||
      s->ss.format == PA_SAMPLE_ULAW) {
    pa__context_set_error(s->c, PA_ERR_NOTSUPPORTED);
    return -PA_ERR_NOTSUPPORTED;
  }
  s->direction = PA_STREAM_RECORD;
  s->flags = flags;
  s->chunk_frames = s->ss.rate * CHUNK_MS / 1000u;
  fs = frame_size(s);
  bps = pa_bytes_per_second(&s->ss);
  s->attr.maxlength = attr && attr->maxlength != (uint32_t)-1 && attr->maxlength ? attr->maxlength
                                                                                 : (uint32_t)(bps * 2);
  if (s->attr.maxlength > MAX_BUFFER)
    s->attr.maxlength = MAX_BUFFER;
  if (s->attr.maxlength < 4u * s->chunk_frames * fs)
    s->attr.maxlength = (uint32_t)(4u * s->chunk_frames * fs);
  s->attr.maxlength -= s->attr.maxlength % (uint32_t)fs;
  /* A fragment: what the program asked, else 20 ms (the read callback's
   * pace). */
  s->attr.fragsize = attr && attr->fragsize != (uint32_t)-1 && attr->fragsize ? attr->fragsize
                                                                              : (uint32_t)(bps / 50);
  if (s->attr.fragsize < fs)
    s->attr.fragsize = (uint32_t)fs;
  if (s->attr.fragsize > s->attr.maxlength / 2)
    s->attr.fragsize = s->attr.maxlength / 2;
  s->attr.fragsize -= s->attr.fragsize % (uint32_t)fs;
  s->attr.tlength = s->attr.prebuf = s->attr.minreq = (uint32_t)-1;
  app = pa__context_name(s->c);
  snprintf(name, sizeof name, "%s", app != NULL && app[0] ? app : (s->name ? s->name : "PulseAudio"));
  r[0] = device > 0 ? 1 : 0;
  r[1] = (long)s->ss.rate;
  r[2] = (long)(uintptr_t)name;
  r[3] = (long)(s->chunk_frames * 4u * 2u);
  r[4] = device;
  if (pa__swi(XSoundStream_OpenInput, r)) {
    if (debug())
      fprintf(stderr, "libpulse: SoundStream_OpenInput: %s\n", (const char *)(r[0] + 4));
    pa__context_set_error(s->c, PA_ERR_NOENTITY);
    return -PA_ERR_NOENTITY;
  }
  s->handle = r[0];
  s->ring_bytes = (uint32_t)r[2];
  if (debug())
    fprintf(stderr, "libpulse: SoundStream_OpenInput %u Hz -> handle %lx, device %ld at %ld Hz\n",
            s->ss.rate, r[0], r[4] & 0xFF, r[3]);
  s->cap = s->attr.maxlength;
  s->buf = pa_xmalloc(s->cap);
  s->corked = (flags & PA_STREAM_START_CORKED) != 0;
  s->index = next_index++;
  if (pthread_create(&s->feeder, NULL, recorder, s) != 0) {
    ss_close(s, 1);
    pa__context_set_error(s->c, PA_ERR_INTERNAL);
    return -PA_ERR_INTERNAL;
  }
  s->feeder_running = 1;
  set_state(s, PA_STREAM_CREATING);
  pthread_mutex_lock(&s->lock);
  s->want_ready = 1;
  pthread_mutex_unlock(&s->lock);
  pa__context_wake(s->c);
  pa__context_notify_source_output(s->c, PA_SUBSCRIPTION_EVENT_NEW, s->index);
  return 0;
}

EXPORT int pa_stream_connect_upload(pa_stream *s, size_t length)
{
  (void)length;
  pa__context_set_error(s->c, PA_ERR_NOTSUPPORTED);
  return -PA_ERR_NOTSUPPORTED;
}

EXPORT int pa_stream_finish_upload(pa_stream *s)
{
  pa__context_set_error(s->c, PA_ERR_BADSTATE);
  return -PA_ERR_BADSTATE;
}

EXPORT int pa_stream_disconnect(pa_stream *s)
{
  if (s->state != PA_STREAM_READY && s->state != PA_STREAM_CREATING) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  pa_stream_ref(s);
  teardown(s);
  if (s->direction == PA_STREAM_RECORD)
    pa__context_notify_source_output(s->c, PA_SUBSCRIPTION_EVENT_REMOVE, s->index);
  else
    pa__context_notify_sink_input(s->c, PA_SUBSCRIPTION_EVENT_REMOVE, s->index);
  set_state(s, PA_STREAM_TERMINATED);
  /* With a server the change arrives as a reply that ends the program's
   * poll; programs iterate once more, blocking, before they look at the
   * state (Wine's winepulse after its probe stream: "while
   * (pa_mainloop_iterate(ml, 1, &r) >= 0 && state == READY)"), which
   * waited for ever.  Wake the loop so that iteration returns. */
  pa__context_wake(s->c);
  pa_stream_unref(s);
  return 0;
}

/* --- writing ------------------------------------------------------------------------ */

EXPORT size_t pa_stream_writable_size(const pa_stream *cs)
{
  pa_stream *s = (pa_stream *)cs;
  size_t w;
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_PLAYBACK) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return (size_t)-1;
  }
  pthread_mutex_lock(&s->lock);
  w = s->attr.tlength > s->len ? s->attr.tlength - s->len : 0;
  pthread_mutex_unlock(&s->lock);
  return w;
}

EXPORT int pa_stream_begin_write(pa_stream *s, void **data, size_t *nbytes)
{
  size_t n;
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_PLAYBACK || data == NULL || nbytes == NULL) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  n = *nbytes;
  if (n == (size_t)-1 || n == 0) {
    n = pa_stream_writable_size(s);
    if (n == 0 || n == (size_t)-1)
      n = s->attr.minreq;
  }
  if (n > 65536)
    n = 65536 - 65536 % frame_size(s);
  if (n > s->scratch_size) {
    pa_xfree(s->scratch);
    s->scratch = pa_xmalloc(n);
    s->scratch_size = n;
  }
  *data = s->scratch;
  *nbytes = n;
  return 0;
}

EXPORT int pa_stream_cancel_write(pa_stream *s)
{
  (void)s;
  return 0;
}

EXPORT int pa_stream_write_ext_free(pa_stream *s, const void *data, size_t nbytes, pa_free_cb_t free_cb,
                                    void *free_cb_data, int64_t offset, pa_seek_mode_t seek)
{
  const uint8_t *p = data;
  (void)offset;
  (void)seek;
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_PLAYBACK) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  if (data == NULL || nbytes % frame_size(s) != 0) {
    pa__context_set_error(s->c, PA_ERR_INVALID);
    return -PA_ERR_INVALID;
  }
  pthread_mutex_lock(&s->lock);
  if (s->len + nbytes > s->cap) {
    size_t cap = s->cap, n = s->len, first;
    uint8_t *b;
    while (cap < s->len + nbytes)
      cap *= 2;
    if (cap > MAX_BUFFER * 2) {
      pthread_mutex_unlock(&s->lock);
      pa__context_set_error(s->c, PA_ERR_TOOLARGE);
      return -PA_ERR_TOOLARGE;
    }
    b = pa_xmalloc(cap);
    first = s->cap - s->rd < n ? s->cap - s->rd : n;
    memcpy(b, s->buf + s->rd, first);
    memcpy(b + first, s->buf, n - first);
    pa_xfree(s->buf);
    s->buf = b;
    s->cap = cap;
    s->rd = 0;
  }
  {
    size_t wr = (s->rd + s->len) % s->cap, first = s->cap - wr < nbytes ? s->cap - wr : nbytes;
    memcpy(s->buf + wr, p, first);
    memcpy(s->buf, p + first, nbytes - first);
  }
  s->len += nbytes;
  s->write_index += (int64_t)nbytes;
  /* PulseAudio's library moves the timing info's write index at every
   * write, not only at the next timing update. */
  s->timing.write_index = s->write_index;
  pthread_cond_broadcast(&s->cond);
  pthread_mutex_unlock(&s->lock);
  if (free_cb != NULL && data != s->scratch)
    free_cb(free_cb_data);
  return 0;
}

EXPORT int pa_stream_write(pa_stream *s, const void *data, size_t nbytes, pa_free_cb_t free_cb,
                           int64_t offset, pa_seek_mode_t seek)
{
  return pa_stream_write_ext_free(s, data, nbytes, free_cb, (void *)data, offset, seek);
}

/* --- reading ------------------------------------------------------------------------ */

/* The next run of the buffer that is in one piece (the buffer is a ring:
 * the rest comes at the next peek); a NULL and 0 if there is nothing. */
EXPORT int pa_stream_peek(pa_stream *s, const void **data, size_t *nbytes)
{
  if (data)
    *data = NULL;
  if (nbytes)
    *nbytes = 0;
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_RECORD || data == NULL ||
      nbytes == NULL) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  pthread_mutex_lock(&s->lock);
  if (s->len > 0) {
    size_t n = s->cap - s->rd < s->len ? s->cap - s->rd : s->len;
    *data = s->buf + s->rd;
    *nbytes = n;
    s->peeked = n;
  }
  pthread_mutex_unlock(&s->lock);
  return 0;
}

EXPORT int pa_stream_drop(pa_stream *s)
{
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_RECORD || s->peeked == 0) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  pthread_mutex_lock(&s->lock);
  s->rd = (s->rd + s->peeked) % s->cap;
  s->len -= s->peeked;
  s->read_index += (int64_t)s->peeked;
  s->peeked = 0;
  if (s->len >= s->attr.fragsize) {         /* more already there: say so */
    s->want_read = 1;
    wake_loop(s);
  }
  pthread_mutex_unlock(&s->lock);
  return 0;
}

EXPORT size_t pa_stream_readable_size(const pa_stream *cs)
{
  pa_stream *s = (pa_stream *)cs;
  size_t     n;
  if (s->state != PA_STREAM_READY || s->direction != PA_STREAM_RECORD) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return (size_t)-1;
  }
  pthread_mutex_lock(&s->lock);
  n = s->len;
  pthread_mutex_unlock(&s->lock);
  return n;
}

/* --- control ------------------------------------------------------------------------ */

static pa_operation *ready_or_null(pa_stream *s)
{
  if (s->state != PA_STREAM_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return (pa_operation *)1;
  }
  return NULL;
}

#define STREAM_READY(s) do { if (ready_or_null(s) != NULL) return NULL; } while (0)

EXPORT pa_operation *pa_stream_drain(pa_stream *s, pa_stream_success_cb_t cb, void *userdata)
{
  pa_operation *o;
  STREAM_READY(s);
  o = pa__operation_new(s->c, s, (void *)cb, userdata);
  pthread_mutex_lock(&s->lock);
  if (s->drain_op != NULL) {
    pa_operation_cancel(s->drain_op);
    pa_operation_unref(s->drain_op);
  }
  s->drain_op = pa_operation_ref(o);      /* the stream's reference, dropped when it is done */
  s->draining = 1;
  pthread_cond_broadcast(&s->cond);
  pthread_mutex_unlock(&s->lock);
  return o;
}

EXPORT pa_operation *pa_stream_cork(pa_stream *s, int b, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pthread_mutex_lock(&s->lock);
  s->corked = b != 0;
  if (!s->corked && s->len == 0)
    request_if_room(s);
  pthread_cond_broadcast(&s->cond);
  pthread_mutex_unlock(&s->lock);
  pa__context_notify_sink_input(s->c, PA_SUBSCRIPTION_EVENT_CHANGE, s->index);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_flush(pa_stream *s, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  if (s->direction == PA_STREAM_RECORD) {
    pthread_mutex_lock(&s->lock);
    if (s->peeked == 0) {
      s->read_index += (int64_t)s->len;
      s->len = 0;
      s->rd = 0;
    }
    pthread_mutex_unlock(&s->lock);
    return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
  }
  pthread_mutex_lock(&s->lock);
  s->offset_frames += s->len / frame_size(s);
  s->read_index += (int64_t)s->len;
  s->len = 0;
  s->rd = 0;
  s->playing = 0;
  s->triggered = 0;
  s->want_request = 0;
  request_if_room(s);
  pthread_mutex_unlock(&s->lock);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_prebuf(pa_stream *s, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pthread_mutex_lock(&s->lock);
  s->playing = 0;
  s->triggered = 0;
  pthread_mutex_unlock(&s->lock);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_trigger(pa_stream *s, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pthread_mutex_lock(&s->lock);
  s->triggered = 1;
  pthread_cond_broadcast(&s->cond);
  pthread_mutex_unlock(&s->lock);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_update_timing_info(pa_stream *s, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  fill_timing(s);
  if (s->latency_cb)
    s->latency_cb(s, s->latency_ud);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_set_buffer_attr(pa_stream *s, const pa_buffer_attr *attr,
                                               pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pthread_mutex_lock(&s->lock);
  apply_attr(s, attr);
  request_if_room(s);
  pthread_mutex_unlock(&s->lock);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_update_sample_rate(pa_stream *s, uint32_t rate, pa_stream_success_cb_t cb,
                                                  void *userdata)
{
  STREAM_READY(s);
  if (rate < 8000 || rate > 192000)
    return pa__stream_op(s->c, s, (void *)cb, userdata, PA_ERR_INVALID);
  pthread_mutex_lock(&s->lock);
  s->new_rate = rate;
  s->reopen = 1;
  pthread_cond_broadcast(&s->cond);
  pthread_mutex_unlock(&s->lock);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_set_name(pa_stream *s, const char *name, pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pa_xfree(s->name);
  s->name = pa_xstrdup(name);
  if (name != NULL)
    pa_proplist_sets(s->proplist, "media.name", name);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_proplist_update(pa_stream *s, pa_update_mode_t mode, pa_proplist *p,
                                               pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pa_proplist_update(s->proplist, mode, p);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

EXPORT pa_operation *pa_stream_proplist_remove(pa_stream *s, const char *const keys[],
                                               pa_stream_success_cb_t cb, void *userdata)
{
  STREAM_READY(s);
  pa_proplist_unset_many(s->proplist, keys);
  return pa__stream_op(s->c, s, (void *)cb, userdata, PA_OK);
}

/* --- time ------------------------------------------------------------------------- */

EXPORT int pa_stream_get_time(pa_stream *s, pa_usec_t *r_usec)
{
  pa_usec_t t;
  if (s->state != PA_STREAM_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return -PA_ERR_BADSTATE;
  }
  if (s->direction == PA_STREAM_RECORD) {
    /* What the program has read, as time (PulseAudio's for a record
     * stream: the read index plus what waits in the buffer). */
    pthread_mutex_lock(&s->lock);
    t = pa_bytes_to_usec((uint64_t)(s->read_index + (int64_t)s->len), &s->ss);
    pthread_mutex_unlock(&s->lock);
    if (r_usec)
      *r_usec = t;
    return 0;
  }
  update_played(s);
  t = (s->played / 4u + s->offset_frames) * PA_USEC_PER_SEC / s->ss.rate;
  t = t > SINK_LATENCY ? t - SINK_LATENCY : 0;
  if (t < s->last_time)
    t = s->last_time;
  s->last_time = t;
  if (r_usec)
    *r_usec = t;
  return 0;
}

EXPORT int pa_stream_get_latency(pa_stream *s, pa_usec_t *r_usec, int *negative)
{
  pa_usec_t t, w;
  int r = pa_stream_get_time(s, &t);
  if (r != 0)
    return r;
  if (s->direction == PA_STREAM_RECORD) {
    /* What waits to be read, here and in SoundStream's ring. */
    pthread_mutex_lock(&s->lock);
    w = pa_bytes_to_usec((uint64_t)s->len, &s->ss);
    pthread_mutex_unlock(&s->lock);
    w += pa_bytes_to_usec((uint64_t)ss_queued(s) / 4u * frame_size(s), &s->ss);
    if (r_usec) *r_usec = w;
    if (negative) *negative = 0;
    return 0;
  }
  w = pa_bytes_to_usec((uint64_t)s->write_index, &s->ss);
  if (w >= t) {
    if (r_usec) *r_usec = w - t;
    if (negative) *negative = 0;
  } else {
    if (r_usec) *r_usec = negative ? t - w : 0;
    if (negative) *negative = 1;
  }
  return 0;
}

EXPORT const pa_timing_info *pa_stream_get_timing_info(pa_stream *s)
{
  if (s->state != PA_STREAM_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return NULL;
  }
  if (!s->timing_valid)
    fill_timing(s);
  /* The write index is the program's own, always current (VLC takes its
   * latency as this minus pa_stream_get_time; the snapshot's, up to 100 ms
   * old, made it 0 at the start, which VLC takes for "no timing", and then
   * far too small: it inserted a second of silence and then flushed,
   * 28/11/2026). */
  pthread_mutex_lock(&s->lock);
  s->timing.write_index = s->write_index;
  pthread_mutex_unlock(&s->lock);
  return &s->timing;
}

/* --- what a program can ask of a stream ----------------------------------------------- */

EXPORT pa_stream_state_t pa_stream_get_state(const pa_stream *s) { return s->state; }
EXPORT pa_context *pa_stream_get_context(const pa_stream *s) { return s->c; }
EXPORT uint32_t pa_stream_get_index(const pa_stream *s) { return s->index; }
EXPORT const pa_sample_spec *pa_stream_get_sample_spec(pa_stream *s) { return &s->ss; }
EXPORT const pa_channel_map *pa_stream_get_channel_map(pa_stream *s) { return &s->map; }
EXPORT const pa_format_info *pa_stream_get_format_info(const pa_stream *s) { return s->format; }

EXPORT const pa_buffer_attr *pa_stream_get_buffer_attr(pa_stream *s)
{
  if (s->state != PA_STREAM_READY) {
    pa__context_set_error(s->c, PA_ERR_BADSTATE);
    return NULL;
  }
  return &s->attr;
}

EXPORT uint32_t pa_stream_get_device_index(const pa_stream *s)
{
  return s->state == PA_STREAM_READY ? 0 : PA_INVALID_INDEX;
}

EXPORT const char *pa_stream_get_device_name(const pa_stream *s)
{
  return s->state == PA_STREAM_READY ? "riscos" : NULL;
}

EXPORT int pa_stream_is_suspended(const pa_stream *s)
{
  return s->state == PA_STREAM_READY ? 0 : -PA_ERR_BADSTATE;
}

EXPORT int pa_stream_is_corked(const pa_stream *s)
{
  return s->state == PA_STREAM_READY ? s->corked : -PA_ERR_BADSTATE;
}

EXPORT int64_t pa_stream_get_underflow_index(const pa_stream *s)
{
  (void)s;
  return -1;
}

EXPORT int pa_stream_set_monitor_stream(pa_stream *s, uint32_t sink_input_idx)
{
  (void)sink_input_idx;
  pa__context_set_error(s->c, PA_ERR_NOTSUPPORTED);
  return -PA_ERR_NOTSUPPORTED;
}

EXPORT uint32_t pa_stream_get_monitor_stream(const pa_stream *s)
{
  (void)s;
  return PA_INVALID_INDEX;
}

#define SET_CB(fn, T, field) \
  EXPORT void fn(pa_stream *s, T cb, void *userdata) { s->field##_cb = cb; s->field##_ud = userdata; }

SET_CB(pa_stream_set_state_callback, pa_stream_notify_cb_t, state)
SET_CB(pa_stream_set_write_callback, pa_stream_request_cb_t, write)
SET_CB(pa_stream_set_read_callback, pa_stream_request_cb_t, read)
SET_CB(pa_stream_set_overflow_callback, pa_stream_notify_cb_t, overflow)
SET_CB(pa_stream_set_underflow_callback, pa_stream_notify_cb_t, underflow)
SET_CB(pa_stream_set_started_callback, pa_stream_notify_cb_t, started)
SET_CB(pa_stream_set_latency_update_callback, pa_stream_notify_cb_t, latency)
SET_CB(pa_stream_set_moved_callback, pa_stream_notify_cb_t, moved)
SET_CB(pa_stream_set_suspended_callback, pa_stream_notify_cb_t, suspended)
SET_CB(pa_stream_set_event_callback, pa_stream_event_cb_t, event)
SET_CB(pa_stream_set_buffer_attr_callback, pa_stream_notify_cb_t, buffer_attr)

int pa__stream_sink_input_info(pa_stream *s, pa_sink_input_info *i)
{
  if (s->state != PA_STREAM_READY)
    return -1;
  memset(i, 0, sizeof *i);
  i->index = s->index;
  i->name = s->name != NULL ? s->name : "";
  i->owner_module = PA_INVALID_INDEX;
  i->client = 0;
  i->sink = 0;
  i->sample_spec = s->ss;
  i->channel_map = s->map;
  i->volume = s->volume;
  pthread_mutex_lock(&s->lock);
  i->buffer_usec = pa_bytes_to_usec(s->len, &s->ss);
  i->corked = s->corked;
  pthread_mutex_unlock(&s->lock);
  i->sink_usec = SINK_LATENCY;
  i->resample_method = "SharedSound";
  i->driver = "SoundStream";
  i->mute = s->muted;
  i->proplist = s->proplist;
  i->has_volume = 1;
  i->volume_writable = 1;
  i->format = pa_format_info_from_sample_spec(&s->ss, &s->map);
  return 0;
}
