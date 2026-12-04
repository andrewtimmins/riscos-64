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

/* pulsetest: libpulse on the board, as the programs use it.
 *
 *   pulsetest info                    the server, its sink and source
 *   pulsetest tone [secs] [rate] [ch] a near-silent 440 Hz tone (PULSETEST_AMP, 0-1), float32, through the
 *                                     threaded main loop and write callbacks
 *                                     (as Firefox's cubeb and Chromium do),
 *                                     printing latency and timing as it goes
 *   pulsetest wav <file.wav>          a WAV through pa_simple (as paplay)
 *   pulsetest rec <secs> [rate] [ch]  records through pa_simple (as parec), S16LE,
 *                                     and prints each channel's RMS
 *   pulsetest arec <secs> [rate] [ch] records float32 through the threaded main loop,
 *                                     the read callback, pa_stream_peek and _drop
 *                                     (as Firefox's cubeb, Chromium and PortAudio)
 *
 * Built against libpulse.so.0 with the same header as the library. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#include "pulse.h"

typedef struct pa_threaded_mainloop pa_threaded_mainloop;
typedef struct pa_simple pa_simple;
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
int  pa_context_errno(const pa_context *c);
void pa_context_set_state_callback(pa_context *c, pa_context_notify_cb_t cb, void *userdata);
pa_operation *pa_context_get_server_info(pa_context *c, pa_server_info_cb_t cb, void *userdata);
pa_operation *pa_context_get_sink_info_list(pa_context *c, pa_sink_info_cb_t cb, void *userdata);
pa_operation *pa_context_get_source_info_list(pa_context *c, pa_list_cb_t cb, void *userdata);
pa_operation *pa_context_get_sink_input_info_list(pa_context *c, pa_sink_input_info_cb_t cb, void *userdata);
pa_stream *pa_stream_new(pa_context *c, const char *name, const pa_sample_spec *ss, const pa_channel_map *map);
int  pa_stream_connect_playback(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags,
                                const pa_cvolume *volume, pa_stream *sync_stream);
int  pa_stream_disconnect(pa_stream *s);
pa_stream_state_t pa_stream_get_state(const pa_stream *s);
void pa_stream_set_state_callback(pa_stream *s, pa_stream_notify_cb_t cb, void *userdata);
void pa_stream_set_write_callback(pa_stream *s, pa_stream_request_cb_t cb, void *userdata);
int  pa_stream_begin_write(pa_stream *s, void **data, size_t *nbytes);
int  pa_stream_write(pa_stream *s, const void *data, size_t nbytes, pa_free_cb_t free_cb, int64_t offset,
                     pa_seek_mode_t seek);
pa_operation *pa_stream_drain(pa_stream *s, pa_stream_success_cb_t cb, void *userdata);
pa_operation *pa_stream_cork(pa_stream *s, int b, pa_stream_success_cb_t cb, void *userdata);
int  pa_stream_get_latency(pa_stream *s, pa_usec_t *r_usec, int *negative);
int  pa_stream_get_time(pa_stream *s, pa_usec_t *r_usec);
const pa_buffer_attr *pa_stream_get_buffer_attr(pa_stream *s);
pa_operation_state_t pa_operation_get_state(const pa_operation *o);
void pa_operation_unref(pa_operation *o);
const char *pa_strerror(int error);
pa_simple *pa_simple_new(const char *server, const char *name, int dir, const char *dev, const char *stream_name,
                         const pa_sample_spec *ss, const pa_channel_map *map, const pa_buffer_attr *attr, int *error);
int  pa_simple_write(pa_simple *s, const void *data, size_t bytes, int *error);
int  pa_simple_drain(pa_simple *s, int *error);
int  pa_simple_read(pa_simple *s, void *data, size_t bytes, int *error);
int  pa_stream_connect_record(pa_stream *s, const char *dev, const pa_buffer_attr *attr, unsigned flags);
void pa_stream_set_read_callback(pa_stream *s, pa_stream_request_cb_t cb, void *userdata);
int  pa_stream_peek(pa_stream *s, const void **data, size_t *nbytes);
int  pa_stream_drop(pa_stream *s);
pa_usec_t pa_simple_get_latency(pa_simple *s, int *error);
void pa_simple_free(pa_simple *s);

static pa_threaded_mainloop *m;
static double phase, step;
static unsigned channels = 2;
static size_t frames_left;
static int done_info;
static double amplitude = 0.0003;            /* near silence (peak about 10 of 32767): PULSETEST_AMP for more */

static void signal_loop(void) { pa_threaded_mainloop_signal(m, 0); }
static void ctx_state(pa_context *c, void *u) { (void)c; (void)u; signal_loop(); }
static void st_state(pa_stream *s, void *u) { (void)s; (void)u; signal_loop(); }
static void ok_cb(pa_stream *s, int ok, void *u) { (void)s; *(int *)u = ok; signal_loop(); }

static void server_cb(pa_context *c, const pa_server_info *i, void *u)
{
  (void)c; (void)u;
  printf("server: %s %s, user %s, host %s, %u Hz %u ch, default sink %s, source %s\n", i->server_name,
         i->server_version, i->user_name, i->host_name, (unsigned)i->sample_spec.rate,
         (unsigned)i->sample_spec.channels, i->default_sink_name, i->default_source_name);
  done_info++;
  signal_loop();
}

static void sink_cb(pa_context *c, const pa_sink_info *i, int eol, void *u)
{
  (void)c; (void)u;
  if (eol) { done_info++; signal_loop(); return; }
  printf("sink %u: %s \"%s\", %u Hz, volume %u (%.1f dB) mute %d, latency %llu us, driver %s\n", (unsigned)i->index,
         i->name, i->description, (unsigned)i->sample_spec.rate, (unsigned)i->volume.values[0],
         pa_sw_volume_to_dB(i->volume.values[0]), i->mute, (unsigned long long)i->latency, i->driver);
}

static void source_cb(pa_context *c, const void *i, int eol, void *u)
{
  (void)c; (void)u;
  if (eol) { done_info++; signal_loop(); return; }
  /* pa_source_info: name, index, description, then the sample spec. */
  {
    const struct { const char *name; uint32_t index; const char *description; pa_sample_spec ss; } *p = i;
    printf("source %u: %s \"%s\", %u Hz %u ch\n", (unsigned)p->index, p->name, p->description,
           (unsigned)p->ss.rate, (unsigned)p->ss.channels);
  }
}

static void input_cb(pa_context *c, const pa_sink_input_info *i, int eol, void *u)
{
  (void)c; (void)u;
  if (eol) { done_info++; signal_loop(); return; }
  printf("sink input %u: %s, %u Hz %u ch, corked %d, buffered %llu us\n", (unsigned)i->index, i->name,
         (unsigned)i->sample_spec.rate, (unsigned)i->sample_spec.channels, i->corked,
         (unsigned long long)i->buffer_usec);
}

static void write_cb(pa_stream *s, size_t n, void *u)
{
  float *buf;
  size_t frames;
  (void)u;
  if (frames_left == 0)
    return;
  pa_stream_begin_write(s, (void **)&buf, &n);
  frames = n / (sizeof(float) * channels);
  if (frames > frames_left)
    frames = frames_left;
  for (size_t f = 0; f < frames; f++) {
    float v = (float)(amplitude * sin(phase));
    phase += step;
    for (unsigned c = 0; c < channels; c++)
      buf[f * channels + c] = v;
  }
  frames_left -= frames;
  pa_stream_write(s, buf, frames * sizeof(float) * channels, NULL, 0, PA_SEEK_RELATIVE);
}

static pa_context *connect_ctx(void)
{
  pa_context *c;
  m = pa_threaded_mainloop_new();
  c = pa_context_new(pa_threaded_mainloop_get_api(m), "pulsetest");
  pa_context_set_state_callback(c, ctx_state, NULL);
  if (pa_context_connect(c, NULL, 0, NULL) < 0) {
    printf("connect: %s\n", pa_strerror(pa_context_errno(c)));
    exit(1);
  }
  printf("connecting, state %d\n", pa_context_get_state(c));
  pa_threaded_mainloop_lock(m);
  printf("start %d\n", pa_threaded_mainloop_start(m));
  while (pa_context_get_state(c) != PA_CONTEXT_READY) {
    printf("state %d\n", pa_context_get_state(c));
    if (pa_context_get_state(c) >= PA_CONTEXT_FAILED) {
      printf("context failed: %s\n", pa_strerror(pa_context_errno(c)));
      exit(1);
    }
    pa_threaded_mainloop_wait(m);
  }
  return c;
}

static void wait_op(pa_operation *o)
{
  while (pa_operation_get_state(o) == PA_OPERATION_RUNNING)
    pa_threaded_mainloop_wait(m);
  pa_operation_unref(o);
}

static double cpu_seconds(void)
{
  struct rusage r;
  getrusage(RUSAGE_SELF, &r);
  return r.ru_utime.tv_sec + r.ru_stime.tv_sec + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1e6;
}

static double now(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int info(void)
{
  pa_context *c = connect_ctx();
  done_info = 0;
  pa_operation_unref(pa_context_get_server_info(c, server_cb, NULL));
  pa_operation_unref(pa_context_get_sink_info_list(c, sink_cb, NULL));
  pa_operation_unref(pa_context_get_source_info_list(c, source_cb, NULL));
  while (done_info < 3)
    pa_threaded_mainloop_wait(m);
  pa_threaded_mainloop_unlock(m);
  return 0;
}

static int tone(double secs, unsigned rate)
{
  pa_context *c = connect_ctx();
  pa_sample_spec ss = { PA_SAMPLE_FLOAT32LE, rate, (uint8_t)channels };
  pa_buffer_attr a = { (uint32_t)-1, 0, (uint32_t)-1, 0, (uint32_t)-1 };
  pa_stream *s;
  int ok = 0;
  double t0, c0;

  a.tlength = (uint32_t)(rate / 20 * sizeof(float) * channels);      /* 50 ms */
  a.minreq = a.tlength / 4;
  step = 2 * M_PI * 440.0 / rate;
  frames_left = (size_t)(secs * rate);
  s = pa_stream_new(c, "Tone", &ss, NULL);
  pa_stream_set_state_callback(s, st_state, NULL);
  pa_stream_set_write_callback(s, write_cb, NULL);
  if (pa_stream_connect_playback(s, NULL, &a, PA_STREAM_START_CORKED | PA_STREAM_ADJUST_LATENCY |
                                 PA_STREAM_AUTO_TIMING_UPDATE | 0x2 /* interpolate */, NULL, NULL) < 0) {
    printf("connect_playback: %s\n", pa_strerror(pa_context_errno(c)));
    return 1;
  }
  while (pa_stream_get_state(s) != PA_STREAM_READY) {
    if (pa_stream_get_state(s) >= PA_STREAM_FAILED) {
      printf("stream failed: %s\n", pa_strerror(pa_context_errno(c)));
      return 1;
    }
    pa_threaded_mainloop_wait(m);
  }
  {
    const pa_buffer_attr *b = pa_stream_get_buffer_attr(s);
    printf("stream ready: %u Hz %u ch float32; tlength %u minreq %u prebuf %u\n", rate, channels,
           (unsigned)b->tlength, (unsigned)b->minreq, (unsigned)b->prebuf);
  }
  wait_op(pa_stream_cork(s, 0, ok_cb, &ok));
  t0 = now();
  c0 = cpu_seconds();
  done_info = 0;
  pa_operation_unref(pa_context_get_sink_input_info_list(c, input_cb, NULL));
  while (frames_left > 0) {
    pa_usec_t lat = 0, t = 0;
    int neg = 0;
    pa_threaded_mainloop_unlock(m);
    {
      struct timespec ts = { 0, 500000000L };
      nanosleep(&ts, NULL);
    }
    pa_threaded_mainloop_lock(m);
    pa_stream_get_latency(s, &lat, &neg);
    pa_stream_get_time(s, &t);
    if (getenv("PULSETEST_CLI")) {
      long r[8] = { (long)getenv("PULSETEST_CLI") };
      pa_threaded_mainloop_unlock(m);
      pa__swi(0x20005, r);
      pa_threaded_mainloop_lock(m);
    }
    printf("  at %.2f s: stream time %.3f s, latency %s%.1f ms\n", now() - t0, t / 1e6, neg ? "-" : "",
           lat / 1000.0);
  }
  ok = 0;
  wait_op(pa_stream_drain(s, ok_cb, &ok));
  printf("drained (%d) after %.2f s; CPU %.2f s (%.1f%%)\n", ok, now() - t0, cpu_seconds() - c0,
         100.0 * (cpu_seconds() - c0) / (now() - t0));
  pa_stream_disconnect(s);
  pa_threaded_mainloop_unlock(m);
  return 0;
}

static unsigned le16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

static int wav(const char *name)
{
  FILE *f = fopen(name, "rb");
  unsigned char h[12], ck[8], fmt[40];
  pa_sample_spec ss = { PA_SAMPLE_INVALID, 0, 0 };
  pa_simple *p;
  int error = 0;
  unsigned long len = 0;
  static unsigned char buf[16384];
  double t0, c0;

  if (f == NULL || fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) {
    printf("%s: not a WAV file\n", name);
    return 1;
  }
  while (fread(ck, 1, 8, f) == 8) {
    unsigned n = le32(ck + 4);
    if (!memcmp(ck, "fmt ", 4)) {
      unsigned tag, bits;
      if (fread(fmt, 1, n < sizeof fmt ? n : sizeof fmt, f) < 16)
        return 1;
      if (n > sizeof fmt)
        fseek(f, n - sizeof fmt, SEEK_CUR);
      tag = le16(fmt);
      if (tag == 0xFFFE && n >= 26)
        tag = le16(fmt + 24);
      ss.channels = (uint8_t)le16(fmt + 2);
      ss.rate = le32(fmt + 4);
      bits = le16(fmt + 14);
      ss.format = tag == 3 ? PA_SAMPLE_FLOAT32LE : bits == 8 ? PA_SAMPLE_U8 : bits == 16 ? PA_SAMPLE_S16LE :
                  bits == 24 ? PA_SAMPLE_S24LE : bits == 32 ? PA_SAMPLE_S32LE : PA_SAMPLE_INVALID;
    } else if (!memcmp(ck, "data", 4)) {
      len = n;
      break;
    } else
      fseek(f, (n + 1) & ~1u, SEEK_CUR);
  }
  printf("%s: %u Hz, %u channels, format %d, %lu bytes\n", name, (unsigned)ss.rate, (unsigned)ss.channels,
         ss.format, len);
  if ((p = pa_simple_new(NULL, "pulsetest", PA_STREAM_PLAYBACK, NULL, name, &ss, NULL, NULL, &error)) == NULL) {
    printf("pa_simple_new: %s\n", pa_strerror(error));
    return 1;
  }
  t0 = now();
  c0 = cpu_seconds();
  while (len > 0) {
    size_t n = fread(buf, 1, len < sizeof buf ? len : sizeof buf, f);
    if (n == 0)
      break;
    n -= n % pa_frame_size(&ss);
    if (pa_simple_write(p, buf, n, &error) < 0) {
      printf("pa_simple_write: %s\n", pa_strerror(error));
      return 1;
    }
    len -= n;
  }
  printf("written in %.2f s, latency %llu us\n", now() - t0, (unsigned long long)pa_simple_get_latency(p, &error));
  if (pa_simple_drain(p, &error) < 0)
    printf("pa_simple_drain: %s\n", pa_strerror(error));
  printf("played in %.2f s; CPU %.2f s\n", now() - t0, cpu_seconds() - c0);
  pa_simple_free(p);
  return 0;
}

static void report(const char *how, const double *sum, const double *sq, size_t frames, unsigned ch)
{
  for (unsigned c = 0; c < ch; c++) {
    double mean = frames ? sum[c] / frames : 0, rms = frames ? sqrt(sq[c] / frames - mean * mean) : 0;
    printf("%s: channel %u: %zu frames, RMS %.6f (%.1f dBFS), mean %.6f\n", how, c, frames, rms,
           rms > 0 ? 20 * log10(rms) : -999.0, mean);
  }
}

static int rec(double secs, unsigned rate)
{
  pa_sample_spec ss = { PA_SAMPLE_S16LE, rate, (uint8_t)channels };
  pa_simple *p;
  int error = 0;
  size_t frames = (size_t)(secs * rate), got = 0, skip = rate / 5;
  int16_t buf[1024 * 8];
  double sum[8] = { 0 }, sq[8] = { 0 }, t0;

  if ((p = pa_simple_new(NULL, "pulsetest", PA_STREAM_RECORD, NULL, "Record", &ss, NULL, NULL, &error)) == NULL) {
    printf("pa_simple_new (record): %s\n", pa_strerror(error));
    return 1;
  }
  t0 = now();
  while (got < frames) {
    size_t n = frames - got < 1024 ? frames - got : 1024;
    if (pa_simple_read(p, buf, n * channels * 2, &error) < 0) {
      printf("pa_simple_read: %s\n", pa_strerror(error));
      return 1;
    }
    for (size_t f = 0; f < n; f++)
      if (got + f >= skip)
        for (unsigned c = 0; c < channels; c++) {
          double v = buf[f * channels + c] / 32768.0;
          sum[c] += v;
          sq[c] += v * v;
        }
    got += n;
  }
  printf("rec: %zu frames at %u Hz in %.2f s, latency %llu us\n", got, rate, now() - t0,
         (unsigned long long)pa_simple_get_latency(p, &error));
  report("rec", sum, sq, got - skip, channels);
  pa_simple_free(p);
  return 0;
}

static size_t arec_left, arec_got, arec_calls, arec_skip;
static double arec_sum[8], arec_sq[8];

static void read_cb(pa_stream *s, size_t n, void *u)
{
  const void *data;
  size_t      bytes;
  (void)n; (void)u;
  arec_calls++;
  while (pa_stream_peek(s, &data, &bytes) == 0 && bytes > 0) {
    const float *f = data;
    size_t frames = bytes / (sizeof(float) * channels);
    if (data != NULL)
      for (size_t k = 0; k < frames && arec_left > 0; k++, arec_left--, arec_got++)
        if (arec_got >= arec_skip)
          for (unsigned c = 0; c < channels; c++) {
            arec_sum[c] += f[k * channels + c];
            arec_sq[c] += (double)f[k * channels + c] * f[k * channels + c];
          }
    pa_stream_drop(s);
  }
  if (arec_left == 0)
    signal_loop();
}

static int arec(double secs, unsigned rate)
{
  pa_context *c = connect_ctx();
  pa_sample_spec ss = { PA_SAMPLE_FLOAT32LE, rate, (uint8_t)channels };
  pa_buffer_attr a = { (uint32_t)-1, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1 };
  pa_stream *s;
  double t0;

  a.fragsize = (uint32_t)(rate / 100 * sizeof(float) * channels);    /* 10 ms */
  arec_left = (size_t)(secs * rate);
  arec_skip = rate / 5;
  s = pa_stream_new(c, "Record", &ss, NULL);
  pa_stream_set_state_callback(s, st_state, NULL);
  pa_stream_set_read_callback(s, read_cb, NULL);
  if (pa_stream_connect_record(s, NULL, &a, PA_STREAM_ADJUST_LATENCY) < 0) {
    printf("connect_record: %s\n", pa_strerror(pa_context_errno(c)));
    return 1;
  }
  while (pa_stream_get_state(s) != PA_STREAM_READY) {
    if (pa_stream_get_state(s) >= PA_STREAM_FAILED) {
      printf("stream failed: %s\n", pa_strerror(pa_context_errno(c)));
      return 1;
    }
    pa_threaded_mainloop_wait(m);
  }
  {
    const pa_buffer_attr *b = pa_stream_get_buffer_attr(s);
    printf("record stream ready: %u Hz %u ch float32; maxlength %u fragsize %u\n", rate, channels,
           (unsigned)b->maxlength, (unsigned)b->fragsize);
  }
  t0 = now();
  while (arec_left > 0)
    pa_threaded_mainloop_wait(m);
  {
    pa_usec_t lat = 0;
    int neg = 0;
    pa_stream_get_latency(s, &lat, &neg);
    printf("arec: %zu frames in %.2f s, %zu read callbacks, latency %.1f ms\n", arec_got, now() - t0,
           arec_calls, lat / 1000.0);
  }
  report("arec", arec_sum, arec_sq, arec_got - arec_skip, channels);
  pa_stream_disconnect(s);
  pa_threaded_mainloop_unlock(m);
  return 0;
}

int main(int argc, char **argv)
{
  setvbuf(stdout, NULL, _IONBF, 0);
  if (getenv("PULSETEST_AMP"))
    amplitude = atof(getenv("PULSETEST_AMP"));
  if (argc >= 2 && !strcmp(argv[1], "info"))
    return info();
  if (argc >= 2 && !strcmp(argv[1], "tone")) {
    if (argc >= 5)
      channels = (unsigned)atoi(argv[4]);
    return tone(argc >= 3 ? atof(argv[2]) : 2.0, argc >= 4 ? (unsigned)atoi(argv[3]) : 44100);
  }
  if (argc >= 3 && !strcmp(argv[1], "wav"))
    return wav(argv[2]);
  if (argc >= 3 && (!strcmp(argv[1], "rec") || !strcmp(argv[1], "arec"))) {
    if (argc >= 5)
      channels = (unsigned)atoi(argv[4]);
    if (channels < 1 || channels > 8)
      channels = 2;
    return (argv[1][0] == 'a' ? arec : rec)(atof(argv[2]), argc >= 4 ? (unsigned)atoi(argv[3]) : 48000);
  }
  printf("pulsetest info | tone [secs] [rate] [channels] | wav <file.wav> | rec|arec <secs> [rate] [channels]\n");
  return 2;
}
