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

/* The parts of the PulseAudio client interface that touch no sound:
 * memory, strings, time, sample specifications, channel maps, volumes,
 * property lists and format descriptions.  Written from the interface's
 * documentation (the meaning of each call), RiscOS-64's own. */

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "pulse.h"

/* --- memory --------------------------------------------------------------------- */

EXPORT void *pa_xmalloc(size_t n)
{
  void *p = malloc(n ? n : 1);
  if (p == NULL)
    abort();
  return p;
}

EXPORT void *pa_xmalloc0(size_t n)
{
  void *p = calloc(1, n ? n : 1);
  if (p == NULL)
    abort();
  return p;
}

EXPORT void *pa_xrealloc(void *p, size_t n)
{
  p = realloc(p, n ? n : 1);
  if (p == NULL)
    abort();
  return p;
}

EXPORT void *pa_xmemdup(const void *p, size_t l)
{
  void *q;
  if (p == NULL)
    return NULL;
  q = pa_xmalloc(l);
  memcpy(q, p, l);
  return q;
}

EXPORT char *pa_xstrdup(const char *s)
{
  return s == NULL ? NULL : pa_xmemdup(s, strlen(s) + 1);
}

EXPORT char *pa_xstrndup(const char *s, size_t l)
{
  const char *e;
  char       *q;
  if (s == NULL)
    return NULL;
  e = memchr(s, 0, l);
  if (e != NULL)
    l = (size_t)(e - s);
  q = pa_xmalloc(l + 1);
  memcpy(q, s, l);
  q[l] = 0;
  return q;
}

EXPORT void pa_xfree(void *p)
{
  free(p);
}

/* --- strings -------------------------------------------------------------------- */

static int utf8_len(const unsigned char *p)
{
  /* The length of the valid UTF-8 sequence at p, or 0. */
  int n, i;
  uint32_t c;
  if (p[0] < 0x80)
    return 1;
  if ((p[0] & 0xE0) == 0xC0) { n = 2; c = p[0] & 0x1F; }
  else if ((p[0] & 0xF0) == 0xE0) { n = 3; c = p[0] & 0x0F; }
  else if ((p[0] & 0xF8) == 0xF0) { n = 4; c = p[0] & 0x07; }
  else return 0;
  for (i = 1; i < n; i++) {
    if ((p[i] & 0xC0) != 0x80)
      return 0;
    c = (c << 6) | (p[i] & 0x3F);
  }
  if ((n == 2 && c < 0x80) || (n == 3 && c < 0x800) || (n == 4 && c < 0x10000) || c > 0x10FFFF ||
      (c >= 0xD800 && c <= 0xDFFF))
    return 0;
  return n;
}

EXPORT char *pa_utf8_valid(const char *str)
{
  const unsigned char *p = (const unsigned char *)str;
  while (*p) {
    int n = utf8_len(p);
    if (n == 0)
      return NULL;
    p += n;
  }
  return (char *)str;
}

EXPORT char *pa_utf8_filter(const char *str)
{
  const unsigned char *p = (const unsigned char *)str;
  char *out = pa_xmalloc(strlen(str) + 1), *o = out;
  while (*p) {
    int n = utf8_len(p);
    if (n == 0) {
      *o++ = '_';
      p++;
    } else {
      memcpy(o, p, (size_t)n);
      o += n;
      p += n;
    }
  }
  *o = 0;
  return out;
}

EXPORT char *pa_ascii_valid(const char *str)
{
  for (const unsigned char *p = (const unsigned char *)str; *p; p++)
    if (*p >= 128)
      return NULL;
  return (char *)str;
}

EXPORT char *pa_ascii_filter(const char *str)
{
  char *out = pa_xstrdup(str);
  for (unsigned char *p = (unsigned char *)out; *p; p++)
    if (*p >= 128)
      *p = '_';
  return out;
}

/* The locale here is always UTF-8. */
EXPORT char *pa_utf8_to_locale(const char *str)
{
  return pa_utf8_filter(str);
}

EXPORT char *pa_locale_to_utf8(const char *str)
{
  return pa_utf8_valid(str) != NULL ? pa_xstrdup(str) : NULL;
}

EXPORT char *pa_path_get_filename(const char *p)
{
  const char *s;
  if (p == NULL)
    return NULL;
  s = strrchr(p, '/');
  return (char *)(s != NULL ? s + 1 : p);
}

EXPORT char *pa_bytes_snprint(char *s, size_t l, unsigned v)
{
  if (v >= 1024u * 1024u * 1024u)
    snprintf(s, l, "%0.1f GiB", v / 1024.0 / 1024.0 / 1024.0);
  else if (v >= 1024u * 1024u)
    snprintf(s, l, "%0.1f MiB", v / 1024.0 / 1024.0);
  else if (v >= 1024u)
    snprintf(s, l, "%0.1f KiB", v / 1024.0);
  else
    snprintf(s, l, "%u B", v);
  return s;
}

/* --- who and where -------------------------------------------------------------- */

EXPORT char *pa_get_user_name(char *s, size_t l)
{
  const char     *n = getenv("USER");
  struct passwd  *pw;
  if (n == NULL || n[0] == 0)
    n = getenv("LOGNAME");
  if ((n == NULL || n[0] == 0) && (pw = getpwuid(getuid())) != NULL)
    n = pw->pw_name;
  snprintf(s, l, "%s", n != NULL && n[0] ? n : "user");
  return s;
}

EXPORT char *pa_get_host_name(char *s, size_t l)
{
  if (gethostname(s, l) != 0 || s[0] == 0)
    snprintf(s, l, "riscos");
  s[l - 1] = 0;
  return s;
}

EXPORT char *pa_get_fqdn(char *s, size_t l)
{
  return pa_get_host_name(s, l);
}

EXPORT char *pa_get_home_dir(char *s, size_t l)
{
  const char *h = getenv("HOME");
  struct passwd *pw;
  if ((h == NULL || h[0] == 0) && (pw = getpwuid(getuid())) != NULL)
    h = pw->pw_dir;
  if (h == NULL)
    return NULL;
  snprintf(s, l, "%s", h);
  return s;
}

EXPORT char *pa_get_binary_name(char *s, size_t l)
{
  extern char *program_invocation_short_name;
  ssize_t n = readlink("/proc/self/exe", s, l - 1);
  if (n > 0) {
    s[n] = 0;
    memmove(s, pa_path_get_filename(s), strlen(pa_path_get_filename(s)) + 1);
    return s;
  }
  if (program_invocation_short_name != NULL) {
    snprintf(s, l, "%s", program_invocation_short_name);
    return s;
  }
  return NULL;
}

EXPORT const char *pa_get_library_version(void)
{
  return "17.0.0";
}

EXPORT int pa_msleep(unsigned long t)
{
  struct timespec ts = { (time_t)(t / 1000), (long)(t % 1000) * 1000000L };
  return nanosleep(&ts, NULL);
}

EXPORT int pa_thread_make_realtime(int rtprio)
{
  (void)rtprio;
  return -1;                              /* the sound thread is SoundDMA's, not the program's */
}

static const char *const error_text[PA_ERR_MAX] = {
  "OK", "Access denied", "Unknown command", "Invalid argument", "Entity exists",
  "No such entity", "Connection refused", "Protocol error", "Timeout", "No authentication key",
  "Internal error", "Connection terminated", "Entity killed", "Invalid server",
  "Module initialization failed", "Bad state", "No data", "Incompatible protocol version",
  "Too large", "Not supported", "Unknown error code", "No such extension",
  "Obsolete functionality", "Missing implementation", "Client forked", "Input/Output error",
  "Device or resource busy"
};

EXPORT const char *pa_strerror(int error)
{
  if (error < 0)
    error = -error;
  if (error >= PA_ERR_MAX)
    return NULL;
  return error_text[error];
}

/* --- time ----------------------------------------------------------------------- */

EXPORT struct timeval *pa_gettimeofday(struct timeval *tv)
{
  gettimeofday(tv, NULL);
  return tv;
}

EXPORT pa_usec_t pa_timeval_load(const struct timeval *tv)
{
  if (tv == NULL)
    return PA_USEC_INVALID;
  return (pa_usec_t)tv->tv_sec * PA_USEC_PER_SEC + (pa_usec_t)(tv->tv_usec & ~PA_TIMEVAL_RTCLOCK);
}

EXPORT struct timeval *pa_timeval_store(struct timeval *tv, pa_usec_t v)
{
  if (v == PA_USEC_INVALID) {
    tv->tv_sec = (time_t)-1;
    tv->tv_usec = -1;
    return tv;
  }
  tv->tv_sec = (time_t)(v / PA_USEC_PER_SEC);
  tv->tv_usec = (suseconds_t)(v % PA_USEC_PER_SEC);
  return tv;
}

EXPORT int pa_timeval_cmp(const struct timeval *a, const struct timeval *b)
{
  pa_usec_t x = pa_timeval_load(a), y = pa_timeval_load(b);
  return x < y ? -1 : x > y ? 1 : 0;
}

EXPORT pa_usec_t pa_timeval_diff(const struct timeval *a, const struct timeval *b)
{
  pa_usec_t x = pa_timeval_load(a), y = pa_timeval_load(b);
  return x > y ? x - y : y - x;
}

EXPORT pa_usec_t pa_timeval_age(const struct timeval *tv)
{
  struct timeval now;
  return pa_timeval_diff(pa_gettimeofday(&now), tv);
}

EXPORT struct timeval *pa_timeval_add(struct timeval *tv, pa_usec_t v)
{
  long rt = tv->tv_usec & PA_TIMEVAL_RTCLOCK;
  pa_timeval_store(tv, pa_timeval_load(tv) + v);
  tv->tv_usec |= rt;
  return tv;
}

EXPORT struct timeval *pa_timeval_sub(struct timeval *tv, pa_usec_t v)
{
  long rt = tv->tv_usec & PA_TIMEVAL_RTCLOCK;
  pa_usec_t t = pa_timeval_load(tv);
  pa_timeval_store(tv, t > v ? t - v : 0);
  tv->tv_usec |= rt;
  return tv;
}

EXPORT pa_usec_t pa_rtclock_now(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (pa_usec_t)ts.tv_sec * PA_USEC_PER_SEC + (pa_usec_t)ts.tv_nsec / 1000u;
}

/* --- sample specifications ------------------------------------------------------ */

static const char *const format_names[PA_SAMPLE_MAX] = {
  "u8", "aLaw", "uLaw", "s16le", "s16be", "float32le", "float32be", "s32le", "s32be",
  "s24le", "s24be", "s24-32le", "s24-32be"
};
static const uint8_t format_sizes[PA_SAMPLE_MAX] = { 1, 1, 1, 2, 2, 4, 4, 4, 4, 3, 3, 4, 4 };

EXPORT int pa_sample_format_valid(unsigned format)
{
  return format < PA_SAMPLE_MAX;
}

EXPORT int pa_sample_rate_valid(uint32_t rate)
{
  return rate > 0 && rate <= PA_RATE_MAX * 101 / 100;
}

EXPORT int pa_channels_valid(uint8_t channels)
{
  return channels > 0 && channels <= PA_CHANNELS_MAX;
}

EXPORT int pa_sample_spec_valid(const pa_sample_spec *spec)
{
  return spec != NULL && pa_sample_format_valid((unsigned)spec->format) &&
         pa_sample_rate_valid(spec->rate) && pa_channels_valid(spec->channels);
}

EXPORT size_t pa_sample_size_of_format(pa_sample_format_t f)
{
  return pa_sample_format_valid((unsigned)f) ? format_sizes[f] : 0;
}

EXPORT size_t pa_sample_size(const pa_sample_spec *spec)
{
  return pa_sample_size_of_format(spec->format);
}

EXPORT size_t pa_frame_size(const pa_sample_spec *spec)
{
  return pa_sample_size(spec) * spec->channels;
}

EXPORT size_t pa_bytes_per_second(const pa_sample_spec *spec)
{
  return spec->rate * pa_frame_size(spec);
}

EXPORT pa_usec_t pa_bytes_to_usec(uint64_t length, const pa_sample_spec *spec)
{
  size_t f = pa_frame_size(spec);
  if (f == 0 || spec->rate == 0)
    return 0;
  return (length / f) * PA_USEC_PER_SEC / spec->rate;
}

EXPORT size_t pa_usec_to_bytes(pa_usec_t t, const pa_sample_spec *spec)
{
  return (size_t)(t * spec->rate / PA_USEC_PER_SEC) * pa_frame_size(spec);
}

EXPORT pa_sample_spec *pa_sample_spec_init(pa_sample_spec *spec)
{
  spec->format = PA_SAMPLE_INVALID;
  spec->rate = 0;
  spec->channels = 0;
  return spec;
}

EXPORT int pa_sample_spec_equal(const pa_sample_spec *a, const pa_sample_spec *b)
{
  if (a == b)
    return 1;
  return a->format == b->format && a->rate == b->rate && a->channels == b->channels;
}

EXPORT const char *pa_sample_format_to_string(pa_sample_format_t f)
{
  return pa_sample_format_valid((unsigned)f) ? format_names[f] : NULL;
}

EXPORT int pa_sample_format_is_le(pa_sample_format_t f)
{
  switch (f) {
  case PA_SAMPLE_S16LE: case PA_SAMPLE_S24LE: case PA_SAMPLE_S32LE: case PA_SAMPLE_S24_32LE:
  case PA_SAMPLE_FLOAT32LE:
    return 1;
  case PA_SAMPLE_S16BE: case PA_SAMPLE_S24BE: case PA_SAMPLE_S32BE: case PA_SAMPLE_S24_32BE:
  case PA_SAMPLE_FLOAT32BE:
    return 0;
  default:
    return -1;
  }
}

EXPORT int pa_sample_format_is_be(pa_sample_format_t f)
{
  int r = pa_sample_format_is_le(f);
  return r < 0 ? -1 : !r;
}

EXPORT pa_sample_format_t pa_parse_sample_format(const char *f)
{
  static const struct { const char *n; pa_sample_format_t f; } aliases[] = {
    { "s16", PA_SAMPLE_S16LE }, { "s16ne", PA_SAMPLE_S16LE }, { "s16re", PA_SAMPLE_S16BE },
    { "u8", PA_SAMPLE_U8 }, { "8", PA_SAMPLE_U8 }, { "float32", PA_SAMPLE_FLOAT32LE },
    { "float32ne", PA_SAMPLE_FLOAT32LE }, { "float32re", PA_SAMPLE_FLOAT32BE },
    { "float", PA_SAMPLE_FLOAT32LE }, { "float32le", PA_SAMPLE_FLOAT32LE },
    { "float32be", PA_SAMPLE_FLOAT32BE }, { "ulaw", PA_SAMPLE_ULAW }, { "mulaw", PA_SAMPLE_ULAW },
    { "alaw", PA_SAMPLE_ALAW }, { "s32", PA_SAMPLE_S32LE }, { "s32ne", PA_SAMPLE_S32LE },
    { "s32re", PA_SAMPLE_S32BE }, { "s24", PA_SAMPLE_S24LE }, { "s24ne", PA_SAMPLE_S24LE },
    { "s24re", PA_SAMPLE_S24BE }, { "s24-32", PA_SAMPLE_S24_32LE },
    { "s24-32ne", PA_SAMPLE_S24_32LE }, { "s24-32re", PA_SAMPLE_S24_32BE },
  };
  if (f == NULL)
    return PA_SAMPLE_INVALID;
  for (int i = 0; i < PA_SAMPLE_MAX; i++)
    if (strcasecmp(f, format_names[i]) == 0)
      return (pa_sample_format_t)i;
  for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; i++)
    if (strcasecmp(f, aliases[i].n) == 0)
      return aliases[i].f;
  return PA_SAMPLE_INVALID;
}

EXPORT char *pa_sample_spec_snprint(char *s, size_t l, const pa_sample_spec *spec)
{
  if (!pa_sample_spec_valid(spec))
    snprintf(s, l, "(invalid)");
  else
    snprintf(s, l, "%s %uch %uHz", pa_sample_format_to_string(spec->format),
             (unsigned)spec->channels, (unsigned)spec->rate);
  return s;
}

/* --- channel maps --------------------------------------------------------------- */

static const char *const position_names[PA_CHANNEL_POSITION_MAX] = {
  "mono", "front-left", "front-right", "front-center", "rear-center", "rear-left",
  "rear-right", "lfe", "front-left-of-center", "front-right-of-center", "side-left",
  "side-right",
  "aux0", "aux1", "aux2", "aux3", "aux4", "aux5", "aux6", "aux7", "aux8", "aux9", "aux10",
  "aux11", "aux12", "aux13", "aux14", "aux15", "aux16", "aux17", "aux18", "aux19", "aux20",
  "aux21", "aux22", "aux23", "aux24", "aux25", "aux26", "aux27", "aux28", "aux29", "aux30",
  "aux31",
  "top-center", "top-front-left", "top-front-right", "top-front-center", "top-rear-left",
  "top-rear-right", "top-rear-center"
};

static const char *const position_pretty[PA_CHANNEL_POSITION_MAX] = {
  "Mono", "Front Left", "Front Right", "Front Center", "Rear Center", "Rear Left", "Rear Right",
  "Low Frequency Emmiter", "Front Left-of-center", "Front Right-of-center", "Side Left",
  "Side Right",
  "Auxiliary 0", "Auxiliary 1", "Auxiliary 2", "Auxiliary 3", "Auxiliary 4", "Auxiliary 5",
  "Auxiliary 6", "Auxiliary 7", "Auxiliary 8", "Auxiliary 9", "Auxiliary 10", "Auxiliary 11",
  "Auxiliary 12", "Auxiliary 13", "Auxiliary 14", "Auxiliary 15", "Auxiliary 16",
  "Auxiliary 17", "Auxiliary 18", "Auxiliary 19", "Auxiliary 20", "Auxiliary 21",
  "Auxiliary 22", "Auxiliary 23", "Auxiliary 24", "Auxiliary 25", "Auxiliary 26",
  "Auxiliary 27", "Auxiliary 28", "Auxiliary 29", "Auxiliary 30", "Auxiliary 31",
  "Top Center", "Top Front Left", "Top Front Right", "Top Front Center", "Top Rear Left",
  "Top Rear Right", "Top Rear Center"
};

EXPORT const char *pa_channel_position_to_string(pa_channel_position_t pos)
{
  return pos >= 0 && pos < PA_CHANNEL_POSITION_MAX ? position_names[pos] : NULL;
}

EXPORT const char *pa_channel_position_to_pretty_string(pa_channel_position_t pos)
{
  return pos >= 0 && pos < PA_CHANNEL_POSITION_MAX ? position_pretty[pos] : NULL;
}

EXPORT pa_channel_position_t pa_channel_position_from_string(const char *p)
{
  static const struct { const char *n; pa_channel_position_t p; } aliases[] = {
    { "left", PA_CHANNEL_POSITION_FRONT_LEFT }, { "right", PA_CHANNEL_POSITION_FRONT_RIGHT },
    { "center", PA_CHANNEL_POSITION_FRONT_CENTER }, { "subwoofer", PA_CHANNEL_POSITION_LFE },
  };
  if (p == NULL)
    return PA_CHANNEL_POSITION_INVALID;
  for (int i = 0; i < PA_CHANNEL_POSITION_MAX; i++)
    if (strcmp(p, position_names[i]) == 0)
      return (pa_channel_position_t)i;
  for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; i++)
    if (strcmp(p, aliases[i].n) == 0)
      return aliases[i].p;
  return PA_CHANNEL_POSITION_INVALID;
}

EXPORT pa_channel_map *pa_channel_map_init(pa_channel_map *m)
{
  m->channels = 0;
  for (unsigned i = 0; i < PA_CHANNELS_MAX; i++)
    m->map[i] = PA_CHANNEL_POSITION_INVALID;
  return m;
}

EXPORT pa_channel_map *pa_channel_map_init_mono(pa_channel_map *m)
{
  pa_channel_map_init(m);
  m->channels = 1;
  m->map[0] = PA_CHANNEL_POSITION_MONO;
  return m;
}

EXPORT pa_channel_map *pa_channel_map_init_stereo(pa_channel_map *m)
{
  pa_channel_map_init(m);
  m->channels = 2;
  m->map[0] = PA_CHANNEL_POSITION_FRONT_LEFT;
  m->map[1] = PA_CHANNEL_POSITION_FRONT_RIGHT;
  return m;
}

EXPORT pa_channel_map *pa_channel_map_init_auto(pa_channel_map *m, unsigned channels,
                                                pa_channel_map_def_t def)
{
  enum { FL = PA_CHANNEL_POSITION_FRONT_LEFT, FR, FC, RC, RL, RR, LFE, FLC, FRC, SL, SR };
  static const int8_t waveex[8][8] = {
    { 0 }, { FL, FR }, { FL, FR, FC }, { FL, FR, RL, RR }, { FL, FR, FC, RL, RR },
    { FL, FR, FC, LFE, RL, RR }, { FL, FR, FC, LFE, RC, SL, SR },
    { FL, FR, FC, LFE, RL, RR, SL, SR }
  };
  static const int8_t aiff[8][8] = {
    { 0 }, { FL, FR }, { FL, FR, FC }, { FL, FC, FR, RC }, { FL, FR, RL, RR, FC },
    { FL, FLC, FC, FR, FRC, RC }, { FL, FR, FC, LFE, RC, SL, SR },
    { FL, FR, FC, LFE, RL, RR, SL, SR }
  };
  static const int8_t alsa[8][8] = {
    { 0 }, { FL, FR }, { FL, FR, LFE }, { FL, FR, RL, RR }, { FL, FR, RL, RR, FC },
    { FL, FR, RL, RR, FC, LFE }, { FL, FR, RL, RR, FC, LFE, RC },
    { FL, FR, RL, RR, FC, LFE, SL, SR }
  };
  pa_channel_map_init(m);
  if (channels == 0 || channels > PA_CHANNELS_MAX || def >= PA_CHANNEL_MAP_DEF_MAX)
    return NULL;
  m->channels = (uint8_t)channels;
  if (def == PA_CHANNEL_MAP_AUX || channels > 8) {
    if (def != PA_CHANNEL_MAP_AUX)
      return NULL;
    for (unsigned i = 0; i < channels; i++)
      m->map[i] = (pa_channel_position_t)(PA_CHANNEL_POSITION_AUX0 + i);
    return m;
  }
  if (channels == 1) {
    m->map[0] = PA_CHANNEL_POSITION_MONO;
    return m;
  }
  for (unsigned i = 0; i < channels; i++)
    m->map[i] = (pa_channel_position_t)(def == PA_CHANNEL_MAP_AIFF ? aiff : def == PA_CHANNEL_MAP_ALSA ? alsa : waveex)[channels - 1][i];
  return m;
}

EXPORT pa_channel_map *pa_channel_map_init_extend(pa_channel_map *m, unsigned channels,
                                                  pa_channel_map_def_t def)
{
  unsigned c;
  if (channels == 0 || channels > PA_CHANNELS_MAX)
    return NULL;
  for (c = channels; c > 0; c--)
    if (pa_channel_map_init_auto(m, c, def) != NULL)
      break;
  if (c == 0)
    pa_channel_map_init(m);
  for (unsigned i = 0; c < channels; c++, i++)
    m->map[c] = (pa_channel_position_t)(PA_CHANNEL_POSITION_AUX0 + i);
  m->channels = (uint8_t)channels;
  return m;
}

EXPORT int pa_channel_map_valid(const pa_channel_map *map)
{
  if (map == NULL || !pa_channels_valid(map->channels))
    return 0;
  for (unsigned i = 0; i < map->channels; i++)
    if (map->map[i] < 0 || map->map[i] >= PA_CHANNEL_POSITION_MAX)
      return 0;
  return 1;
}

EXPORT int pa_channel_map_compatible(const pa_channel_map *map, const pa_sample_spec *ss)
{
  return pa_channel_map_valid(map) && pa_sample_spec_valid(ss) && map->channels == ss->channels;
}

EXPORT int pa_channel_map_equal(const pa_channel_map *a, const pa_channel_map *b)
{
  if (a->channels != b->channels)
    return 0;
  for (unsigned i = 0; i < a->channels; i++)
    if (a->map[i] != b->map[i])
      return 0;
  return 1;
}

EXPORT pa_channel_position_mask_t pa_channel_map_mask(const pa_channel_map *map)
{
  pa_channel_position_mask_t m = 0;
  if (!pa_channel_map_valid(map))
    return 0;
  for (unsigned i = 0; i < map->channels; i++)
    m |= (pa_channel_position_mask_t)1 << map->map[i];
  return m;
}

EXPORT int pa_channel_map_has_position(const pa_channel_map *map, pa_channel_position_t p)
{
  return p >= 0 && p < PA_CHANNEL_POSITION_MAX &&
         (pa_channel_map_mask(map) & ((pa_channel_position_mask_t)1 << p)) != 0;
}

EXPORT int pa_channel_map_superset(const pa_channel_map *a, const pa_channel_map *b)
{
  pa_channel_position_mask_t am = pa_channel_map_mask(a), bm = pa_channel_map_mask(b);
  return (bm & ~am) == 0;
}

#define LEFT_MASK  ((1ull << PA_CHANNEL_POSITION_FRONT_LEFT) | (1ull << PA_CHANNEL_POSITION_REAR_LEFT) | \
                    (1ull << PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER) | (1ull << PA_CHANNEL_POSITION_SIDE_LEFT) | \
                    (1ull << PA_CHANNEL_POSITION_TOP_FRONT_LEFT) | (1ull << PA_CHANNEL_POSITION_TOP_REAR_LEFT))
#define RIGHT_MASK ((1ull << PA_CHANNEL_POSITION_FRONT_RIGHT) | (1ull << PA_CHANNEL_POSITION_REAR_RIGHT) | \
                    (1ull << PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER) | (1ull << PA_CHANNEL_POSITION_SIDE_RIGHT) | \
                    (1ull << PA_CHANNEL_POSITION_TOP_FRONT_RIGHT) | (1ull << PA_CHANNEL_POSITION_TOP_REAR_RIGHT))
#define FRONT_MASK ((1ull << PA_CHANNEL_POSITION_FRONT_LEFT) | (1ull << PA_CHANNEL_POSITION_FRONT_RIGHT) | \
                    (1ull << PA_CHANNEL_POSITION_FRONT_CENTER) | (1ull << PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER) | \
                    (1ull << PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER) | (1ull << PA_CHANNEL_POSITION_TOP_FRONT_LEFT) | \
                    (1ull << PA_CHANNEL_POSITION_TOP_FRONT_RIGHT) | (1ull << PA_CHANNEL_POSITION_TOP_FRONT_CENTER))
#define REAR_MASK  ((1ull << PA_CHANNEL_POSITION_REAR_LEFT) | (1ull << PA_CHANNEL_POSITION_REAR_RIGHT) | \
                    (1ull << PA_CHANNEL_POSITION_REAR_CENTER) | (1ull << PA_CHANNEL_POSITION_TOP_REAR_LEFT) | \
                    (1ull << PA_CHANNEL_POSITION_TOP_REAR_RIGHT) | (1ull << PA_CHANNEL_POSITION_TOP_REAR_CENTER))
#define LFE_MASK   (1ull << PA_CHANNEL_POSITION_LFE)

EXPORT int pa_channel_map_can_balance(const pa_channel_map *map)
{
  pa_channel_position_mask_t m = pa_channel_map_mask(map);
  return (m & LEFT_MASK) && (m & RIGHT_MASK);
}

EXPORT int pa_channel_map_can_fade(const pa_channel_map *map)
{
  pa_channel_position_mask_t m = pa_channel_map_mask(map);
  return (m & FRONT_MASK) && (m & REAR_MASK);
}

EXPORT int pa_channel_map_can_lfe_balance(const pa_channel_map *map)
{
  pa_channel_position_mask_t m = pa_channel_map_mask(map);
  return (m & LFE_MASK) && (m & ~LFE_MASK);
}

EXPORT char *pa_channel_map_snprint(char *s, size_t l, const pa_channel_map *map)
{
  size_t n = 0;
  if (!pa_channel_map_valid(map)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  s[0] = 0;
  for (unsigned i = 0; i < map->channels && n < l; i++)
    n += (size_t)snprintf(s + n, l - n, "%s%s", i ? "," : "", position_names[map->map[i]]);
  return s;
}

EXPORT pa_channel_map *pa_channel_map_parse(pa_channel_map *rmap, const char *s)
{
  pa_channel_map m;
  char buf[64];
  const char *p = s;
  static const struct { const char *n; unsigned c; pa_channel_map_def_t d; } named[] = {
    { "mono", 1, PA_CHANNEL_MAP_AIFF }, { "stereo", 2, PA_CHANNEL_MAP_AIFF },
    { "surround-21", 3, PA_CHANNEL_MAP_ALSA }, { "surround-40", 4, PA_CHANNEL_MAP_ALSA },
    { "surround-41", 5, PA_CHANNEL_MAP_WAVEEX }, { "surround-50", 5, PA_CHANNEL_MAP_ALSA },
    { "surround-51", 6, PA_CHANNEL_MAP_ALSA }, { "surround-71", 8, PA_CHANNEL_MAP_ALSA },
  };
  if (s == NULL)
    return NULL;
  for (size_t i = 0; i < sizeof named / sizeof named[0]; i++)
    if (strcmp(s, named[i].n) == 0)
      return pa_channel_map_init_auto(rmap, named[i].c, named[i].d) ? rmap : NULL;
  pa_channel_map_init(&m);
  while (*p) {
    size_t n = strcspn(p, ",");
    pa_channel_position_t pos;
    if (n >= sizeof buf || m.channels >= PA_CHANNELS_MAX)
      return NULL;
    memcpy(buf, p, n);
    buf[n] = 0;
    if ((pos = pa_channel_position_from_string(buf)) == PA_CHANNEL_POSITION_INVALID)
      return NULL;
    m.map[m.channels++] = pos;
    p += n;
    if (*p == ',')
      p++;
  }
  if (!pa_channel_map_valid(&m))
    return NULL;
  *rmap = m;
  return rmap;
}

EXPORT const char *pa_channel_map_to_name(const pa_channel_map *map)
{
  pa_channel_map t;
  if (!pa_channel_map_valid(map))
    return NULL;
  if (pa_channel_map_equal(map, pa_channel_map_init_mono(&t)))
    return "mono";
  if (pa_channel_map_equal(map, pa_channel_map_init_stereo(&t)))
    return "stereo";
  if (pa_channel_map_init_auto(&t, 6, PA_CHANNEL_MAP_ALSA) && pa_channel_map_equal(map, &t))
    return "surround-51";
  if (pa_channel_map_init_auto(&t, 8, PA_CHANNEL_MAP_ALSA) && pa_channel_map_equal(map, &t))
    return "surround-71";
  return NULL;
}

EXPORT const char *pa_channel_map_to_pretty_name(const pa_channel_map *map)
{
  const char *n = pa_channel_map_to_name(map);
  if (n == NULL)
    return NULL;
  if (strcmp(n, "mono") == 0) return "Mono";
  if (strcmp(n, "stereo") == 0) return "Stereo";
  if (strcmp(n, "surround-51") == 0) return "Surround 5.1";
  return "Surround 7.1";
}

/* --- volumes: the cubic scale, PA_VOLUME_NORM is 1.0 ------------------------------ */

EXPORT double pa_sw_volume_to_linear(pa_volume_t v)
{
  double f;
  if (v <= PA_VOLUME_MUTED)
    return 0.0;
  if (v == PA_VOLUME_NORM)
    return 1.0;
  f = (double)v / PA_VOLUME_NORM;
  return f * f * f;
}

EXPORT pa_volume_t pa_sw_volume_from_linear(double v)
{
  double r;
  if (v <= 0.0)
    return PA_VOLUME_MUTED;
  r = cbrt(v) * PA_VOLUME_NORM + 0.5;
  return r >= PA_VOLUME_MAX ? PA_VOLUME_MAX : (pa_volume_t)r;
}

EXPORT double pa_sw_volume_to_dB(pa_volume_t v)
{
  if (v <= PA_VOLUME_MUTED)
    return -INFINITY;
  return 20.0 * log10(pa_sw_volume_to_linear(v));
}

EXPORT pa_volume_t pa_sw_volume_from_dB(double f)
{
  if (isinf(f) && f < 0)
    return PA_VOLUME_MUTED;
  return pa_sw_volume_from_linear(pow(10.0, f / 20.0));
}

EXPORT pa_volume_t pa_sw_volume_multiply(pa_volume_t a, pa_volume_t b)
{
  uint64_t r = ((uint64_t)a * b + PA_VOLUME_NORM / 2) / PA_VOLUME_NORM;
  return r > PA_VOLUME_MAX ? PA_VOLUME_MAX : (pa_volume_t)r;
}

EXPORT pa_volume_t pa_sw_volume_divide(pa_volume_t a, pa_volume_t b)
{
  uint64_t r;
  if (b == PA_VOLUME_MUTED)
    return PA_VOLUME_MUTED;
  r = ((uint64_t)a * PA_VOLUME_NORM + b / 2) / b;
  return r > PA_VOLUME_MAX ? PA_VOLUME_MAX : (pa_volume_t)r;
}

static int volume_valid(pa_volume_t v)
{
  return v <= PA_VOLUME_MAX;
}

EXPORT pa_cvolume *pa_cvolume_init(pa_cvolume *a)
{
  a->channels = 0;
  for (unsigned i = 0; i < PA_CHANNELS_MAX; i++)
    a->values[i] = PA_VOLUME_INVALID;
  return a;
}

EXPORT pa_cvolume *pa_cvolume_set(pa_cvolume *a, unsigned channels, pa_volume_t v)
{
  if (channels > PA_CHANNELS_MAX)
    channels = PA_CHANNELS_MAX;
  a->channels = (uint8_t)channels;
  for (unsigned i = 0; i < channels; i++)
    a->values[i] = volume_valid(v) ? v : PA_VOLUME_MAX;
  return a;
}

EXPORT int pa_cvolume_valid(const pa_cvolume *v)
{
  if (v == NULL || !pa_channels_valid(v->channels))
    return 0;
  for (unsigned i = 0; i < v->channels; i++)
    if (!volume_valid(v->values[i]))
      return 0;
  return 1;
}

EXPORT int pa_cvolume_equal(const pa_cvolume *a, const pa_cvolume *b)
{
  if (a->channels != b->channels)
    return 0;
  for (unsigned i = 0; i < a->channels; i++)
    if (a->values[i] != b->values[i])
      return 0;
  return 1;
}

EXPORT int pa_cvolume_channels_equal_to(const pa_cvolume *a, pa_volume_t v)
{
  if (!pa_cvolume_valid(a))
    return 0;
  for (unsigned i = 0; i < a->channels; i++)
    if (a->values[i] != v)
      return 0;
  return 1;
}

static int in_mask(const pa_channel_map *cm, unsigned i, pa_channel_position_mask_t mask)
{
  if (cm == NULL || i >= cm->channels || cm->map[i] < 0)
    return 1;
  return (mask & ((pa_channel_position_mask_t)1 << cm->map[i])) != 0;
}

EXPORT pa_volume_t pa_cvolume_avg_mask(const pa_cvolume *a, const pa_channel_map *cm,
                                       pa_channel_position_mask_t mask)
{
  uint64_t sum = 0;
  unsigned n = 0;
  for (unsigned i = 0; i < a->channels; i++)
    if (in_mask(cm, i, mask)) {
      sum += a->values[i];
      n++;
    }
  return n ? (pa_volume_t)(sum / n) : PA_VOLUME_MUTED;
}

EXPORT pa_volume_t pa_cvolume_avg(const pa_cvolume *a)
{
  return pa_cvolume_avg_mask(a, NULL, ~(pa_channel_position_mask_t)0);
}

EXPORT pa_volume_t pa_cvolume_max_mask(const pa_cvolume *a, const pa_channel_map *cm,
                                       pa_channel_position_mask_t mask)
{
  pa_volume_t m = PA_VOLUME_MUTED;
  for (unsigned i = 0; i < a->channels; i++)
    if (in_mask(cm, i, mask) && a->values[i] > m)
      m = a->values[i];
  return m;
}

EXPORT pa_volume_t pa_cvolume_max(const pa_cvolume *a)
{
  return pa_cvolume_max_mask(a, NULL, ~(pa_channel_position_mask_t)0);
}

EXPORT pa_volume_t pa_cvolume_min_mask(const pa_cvolume *a, const pa_channel_map *cm,
                                       pa_channel_position_mask_t mask)
{
  pa_volume_t m = PA_VOLUME_MAX;
  int any = 0;
  for (unsigned i = 0; i < a->channels; i++)
    if (in_mask(cm, i, mask) && a->values[i] < m) {
      m = a->values[i];
      any = 1;
    }
  return any ? m : PA_VOLUME_MUTED;
}

EXPORT pa_volume_t pa_cvolume_min(const pa_cvolume *a)
{
  return pa_cvolume_min_mask(a, NULL, ~(pa_channel_position_mask_t)0);
}

EXPORT pa_cvolume *pa_cvolume_scale(pa_cvolume *v, pa_volume_t max)
{
  pa_volume_t t = pa_cvolume_max(v);
  if (t <= PA_VOLUME_MUTED)
    return pa_cvolume_set(v, v->channels, max);
  for (unsigned i = 0; i < v->channels; i++)
    v->values[i] = (pa_volume_t)((uint64_t)v->values[i] * max / t);
  return v;
}

EXPORT pa_cvolume *pa_cvolume_scale_mask(pa_cvolume *v, pa_volume_t max, const pa_channel_map *cm,
                                         pa_channel_position_mask_t mask)
{
  pa_volume_t t = pa_cvolume_max_mask(v, cm, mask);
  if (t <= PA_VOLUME_MUTED)
    return pa_cvolume_set(v, v->channels, max);
  for (unsigned i = 0; i < v->channels; i++) {
    uint64_t r = (uint64_t)v->values[i] * max / t;
    v->values[i] = r > PA_VOLUME_MAX ? PA_VOLUME_MAX : (pa_volume_t)r;
  }
  return v;
}

EXPORT pa_cvolume *pa_cvolume_inc_clamp(pa_cvolume *v, pa_volume_t inc, pa_volume_t limit)
{
  pa_volume_t m = pa_cvolume_max(v);
  m = (uint64_t)m + inc > limit ? limit : m + inc;
  return pa_cvolume_scale(v, m);
}

EXPORT pa_cvolume *pa_cvolume_inc(pa_cvolume *v, pa_volume_t inc)
{
  return pa_cvolume_inc_clamp(v, inc, PA_VOLUME_MAX);
}

EXPORT pa_cvolume *pa_cvolume_dec(pa_cvolume *v, pa_volume_t dec)
{
  pa_volume_t m = pa_cvolume_max(v);
  m = m > dec ? m - dec : PA_VOLUME_MUTED;
  return pa_cvolume_scale(v, m);
}

EXPORT pa_cvolume *pa_cvolume_merge(pa_cvolume *dest, const pa_cvolume *a, const pa_cvolume *b)
{
  unsigned n = a->channels < b->channels ? a->channels : b->channels;
  for (unsigned i = 0; i < n; i++)
    dest->values[i] = a->values[i] > b->values[i] ? a->values[i] : b->values[i];
  dest->channels = (uint8_t)n;
  return dest;
}

EXPORT int pa_cvolume_compatible(const pa_cvolume *v, const pa_sample_spec *ss)
{
  return pa_cvolume_valid(v) && pa_sample_spec_valid(ss) && v->channels == ss->channels;
}

EXPORT int pa_cvolume_compatible_with_channel_map(const pa_cvolume *v, const pa_channel_map *cm)
{
  return pa_cvolume_valid(v) && pa_channel_map_valid(cm) && v->channels == cm->channels;
}

static int is_left(pa_channel_position_t p) { return p >= 0 && p < 64 && (LEFT_MASK & (1ull << p)); }
static int is_right(pa_channel_position_t p) { return p >= 0 && p < 64 && (RIGHT_MASK & (1ull << p)); }
static int is_front(pa_channel_position_t p) { return p >= 0 && p < 64 && (FRONT_MASK & (1ull << p)); }
static int is_rear(pa_channel_position_t p) { return p >= 0 && p < 64 && (REAR_MASK & (1ull << p)); }
static int is_lfe(pa_channel_position_t p) { return p == PA_CHANNEL_POSITION_LFE; }
static int not_lfe(pa_channel_position_t p) { return p >= 0 && p != PA_CHANNEL_POSITION_LFE; }

static void avg_pair(const pa_cvolume *v, const pa_channel_map *map,
                     int (*a)(pa_channel_position_t), int (*b)(pa_channel_position_t),
                     pa_volume_t *va, pa_volume_t *vb)
{
  uint64_t sa = 0, sb = 0;
  unsigned na = 0, nb = 0;
  for (unsigned i = 0; i < v->channels && i < map->channels; i++) {
    if (a(map->map[i])) { sa += v->values[i]; na++; }
    else if (b(map->map[i])) { sb += v->values[i]; nb++; }
  }
  *va = na ? (pa_volume_t)(sa / na) : PA_VOLUME_NORM;
  *vb = nb ? (pa_volume_t)(sb / nb) : PA_VOLUME_NORM;
}

static float get_bal(const pa_cvolume *v, const pa_channel_map *map,
                     int (*a)(pa_channel_position_t), int (*b)(pa_channel_position_t))
{
  pa_volume_t l, r;
  if (v == NULL || map == NULL || v->channels != map->channels)
    return 0.0f;
  avg_pair(v, map, a, b, &l, &r);
  if (l == r)
    return 0.0f;
  if (l > r)
    return -1.0f + (float)r / (float)l;
  return 1.0f - (float)l / (float)r;
}

static pa_cvolume *set_bal(pa_cvolume *v, const pa_channel_map *map, float bal,
                           int (*a)(pa_channel_position_t), int (*b)(pa_channel_position_t))
{
  pa_volume_t l, r, m, nl, nr;
  if (v == NULL || map == NULL || v->channels != map->channels || bal < -1.0f || bal > 1.0f)
    return NULL;
  avg_pair(v, map, a, b, &l, &r);
  m = l > r ? l : r;
  if (bal <= 0) { nr = (pa_volume_t)((bal + 1.0f) * m); nl = m; }
  else { nl = (pa_volume_t)((1.0f - bal) * m); nr = m; }
  for (unsigned i = 0; i < v->channels; i++) {
    if (a(map->map[i]))
      v->values[i] = l ? (pa_volume_t)((uint64_t)v->values[i] * nl / l) : nl;
    else if (b(map->map[i]))
      v->values[i] = r ? (pa_volume_t)((uint64_t)v->values[i] * nr / r) : nr;
  }
  return v;
}

EXPORT float pa_cvolume_get_balance(const pa_cvolume *v, const pa_channel_map *map)
{ return get_bal(v, map, is_left, is_right); }
EXPORT pa_cvolume *pa_cvolume_set_balance(pa_cvolume *v, const pa_channel_map *map, float b)
{ return set_bal(v, map, b, is_left, is_right); }
EXPORT float pa_cvolume_get_fade(const pa_cvolume *v, const pa_channel_map *map)
{ return get_bal(v, map, is_rear, is_front); }
EXPORT pa_cvolume *pa_cvolume_set_fade(pa_cvolume *v, const pa_channel_map *map, float b)
{ return set_bal(v, map, b, is_rear, is_front); }
EXPORT float pa_cvolume_get_lfe_balance(const pa_cvolume *v, const pa_channel_map *map)
{ return get_bal(v, map, not_lfe, is_lfe); }
EXPORT pa_cvolume *pa_cvolume_set_lfe_balance(pa_cvolume *v, const pa_channel_map *map, float b)
{ return set_bal(v, map, b, not_lfe, is_lfe); }

EXPORT pa_volume_t pa_cvolume_get_position(const pa_cvolume *cv, const pa_channel_map *map,
                                           pa_channel_position_t t)
{
  pa_volume_t v = PA_VOLUME_MUTED;
  for (unsigned i = 0; i < cv->channels && i < map->channels; i++)
    if (map->map[i] == t && cv->values[i] > v)
      v = cv->values[i];
  return v;
}

EXPORT pa_cvolume *pa_cvolume_set_position(pa_cvolume *cv, const pa_channel_map *map,
                                           pa_channel_position_t t, pa_volume_t v)
{
  int good = 0;
  for (unsigned i = 0; i < cv->channels && i < map->channels; i++)
    if (map->map[i] == t) {
      cv->values[i] = v;
      good = 1;
    }
  return good ? cv : NULL;
}

EXPORT pa_cvolume *pa_cvolume_remap(pa_cvolume *v, const pa_channel_map *from,
                                    const pa_channel_map *to)
{
  pa_cvolume r;
  if (pa_channel_map_equal(from, to))
    return v;
  r.channels = to->channels;
  for (unsigned i = 0; i < to->channels; i++) {
    uint64_t sum = 0;
    unsigned n = 0;
    for (unsigned j = 0; j < from->channels; j++)
      if (from->map[j] == to->map[i] || (is_left(from->map[j]) && is_left(to->map[i])) ||
          (is_right(from->map[j]) && is_right(to->map[i]))) {
        sum += v->values[j];
        n++;
      }
    r.values[i] = n ? (pa_volume_t)(sum / n) : pa_cvolume_avg(v);
  }
  *v = r;
  return v;
}

EXPORT pa_cvolume *pa_sw_cvolume_multiply(pa_cvolume *dest, const pa_cvolume *a, const pa_cvolume *b)
{
  unsigned n = a->channels < b->channels ? a->channels : b->channels;
  for (unsigned i = 0; i < n; i++)
    dest->values[i] = pa_sw_volume_multiply(a->values[i], b->values[i]);
  dest->channels = (uint8_t)n;
  return dest;
}

EXPORT pa_cvolume *pa_sw_cvolume_multiply_scalar(pa_cvolume *dest, const pa_cvolume *a, pa_volume_t b)
{
  for (unsigned i = 0; i < a->channels; i++)
    dest->values[i] = pa_sw_volume_multiply(a->values[i], b);
  dest->channels = a->channels;
  return dest;
}

EXPORT pa_cvolume *pa_sw_cvolume_divide(pa_cvolume *dest, const pa_cvolume *a, const pa_cvolume *b)
{
  unsigned n = a->channels < b->channels ? a->channels : b->channels;
  for (unsigned i = 0; i < n; i++)
    dest->values[i] = pa_sw_volume_divide(a->values[i], b->values[i]);
  dest->channels = (uint8_t)n;
  return dest;
}

EXPORT pa_cvolume *pa_sw_cvolume_divide_scalar(pa_cvolume *dest, const pa_cvolume *a, pa_volume_t b)
{
  for (unsigned i = 0; i < a->channels; i++)
    dest->values[i] = pa_sw_volume_divide(a->values[i], b);
  dest->channels = a->channels;
  return dest;
}

EXPORT char *pa_volume_snprint(char *s, size_t l, pa_volume_t v)
{
  if (!volume_valid(v))
    snprintf(s, l, "(invalid)");
  else
    snprintf(s, l, "%3u%%", (unsigned)(((uint64_t)v * 100 + PA_VOLUME_NORM / 2) / PA_VOLUME_NORM));
  return s;
}

EXPORT char *pa_sw_volume_snprint_dB(char *s, size_t l, pa_volume_t v)
{
  double f;
  if (!volume_valid(v)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  f = pa_sw_volume_to_dB(v);
  if (isinf(f))
    snprintf(s, l, "-inf dB");
  else
    snprintf(s, l, "%0.2f dB", f);
  return s;
}

EXPORT char *pa_volume_snprint_verbose(char *s, size_t l, pa_volume_t v, int print_dB)
{
  char p[32], d[32];
  if (!volume_valid(v)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  pa_volume_snprint(p, sizeof p, v);
  if (print_dB)
    snprintf(s, l, "%u / %s / %s", (unsigned)v, p, pa_sw_volume_snprint_dB(d, sizeof d, v));
  else
    snprintf(s, l, "%u / %s", (unsigned)v, p);
  return s;
}

EXPORT char *pa_cvolume_snprint(char *s, size_t l, const pa_cvolume *c)
{
  size_t n = 0;
  char v[32];
  if (!pa_cvolume_valid(c)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  s[0] = 0;
  for (unsigned i = 0; i < c->channels && n < l; i++)
    n += (size_t)snprintf(s + n, l - n, "%s%u: %s", i ? " " : "", i,
                          pa_volume_snprint(v, sizeof v, c->values[i]));
  return s;
}

EXPORT char *pa_sw_cvolume_snprint_dB(char *s, size_t l, const pa_cvolume *c)
{
  size_t n = 0;
  char v[32];
  if (!pa_cvolume_valid(c)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  s[0] = 0;
  for (unsigned i = 0; i < c->channels && n < l; i++)
    n += (size_t)snprintf(s + n, l - n, "%s%u: %s", i ? " " : "", i,
                          pa_sw_volume_snprint_dB(v, sizeof v, c->values[i]));
  return s;
}

EXPORT char *pa_cvolume_snprint_verbose(char *s, size_t l, const pa_cvolume *c,
                                        const pa_channel_map *map, int print_dB)
{
  size_t n = 0;
  char v[64];
  if (!pa_cvolume_valid(c)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  s[0] = 0;
  for (unsigned i = 0; i < c->channels && n < l; i++) {
    const char *name = map != NULL && i < map->channels ? pa_channel_position_to_string(map->map[i]) : NULL;
    char num[8];
    snprintf(num, sizeof num, "%u", i);
    n += (size_t)snprintf(s + n, l - n, "%s%s: %s", i ? ",   " : "", name ? name : num,
                          pa_volume_snprint_verbose(v, sizeof v, c->values[i], print_dB));
  }
  return s;
}

/* --- direction ------------------------------------------------------------------ */

EXPORT int pa_direction_valid(int direction)
{
  return direction == 1 || direction == 2 || direction == 3;
}

EXPORT const char *pa_direction_to_string(int direction)
{
  switch (direction) {
  case 1: return "output";
  case 2: return "input";
  case 3: return "input/output";
  default: return "invalid";
  }
}

/* --- property lists: an ordered list of keys with byte values ----------------- */

typedef struct prop {
  struct prop *next;
  char        *key;
  void        *value;
  size_t       nbytes;
} prop_t;

struct pa_proplist {
  prop_t *first;
};

EXPORT pa_proplist *pa_proplist_new(void)
{
  return pa_xmalloc0(sizeof(pa_proplist));
}

EXPORT int pa_proplist_key_valid(const char *key)
{
  if (key == NULL || key[0] == 0 || strlen(key) > 256 || pa_ascii_valid(key) == NULL)
    return 0;
  return 1;
}

static prop_t **find(const pa_proplist *p, const char *key)
{
  prop_t **q = (prop_t **)&p->first;
  for (; *q != NULL; q = &(*q)->next)
    if (strcmp((*q)->key, key) == 0)
      return q;
  return NULL;
}

EXPORT int pa_proplist_set(pa_proplist *p, const char *key, const void *data, size_t nbytes)
{
  prop_t **q, *e;
  if (p == NULL || !pa_proplist_key_valid(key))
    return -1;
  if ((q = find(p, key)) != NULL) {
    e = *q;
    pa_xfree(e->value);
  } else {
    prop_t **end = &p->first;
    while (*end != NULL)
      end = &(*end)->next;
    e = pa_xmalloc0(sizeof *e);
    e->key = pa_xstrdup(key);
    *end = e;
  }
  e->value = pa_xmalloc(nbytes + 1);
  memcpy(e->value, data, nbytes);
  ((char *)e->value)[nbytes] = 0;
  e->nbytes = nbytes;
  return 0;
}

EXPORT int pa_proplist_sets(pa_proplist *p, const char *key, const char *value)
{
  if (value == NULL || pa_utf8_valid(value) == NULL)
    return -1;
  return pa_proplist_set(p, key, value, strlen(value) + 1);
}

EXPORT int pa_proplist_setp(pa_proplist *p, const char *pair)
{
  const char *eq = pair != NULL ? strchr(pair, '=') : NULL;
  char *k;
  int r;
  if (eq == NULL)
    return -1;
  k = pa_xstrndup(pair, (size_t)(eq - pair));
  r = pa_proplist_sets(p, k, eq + 1);
  pa_xfree(k);
  return r;
}

EXPORT int pa_proplist_setf(pa_proplist *p, const char *key, const char *format, ...)
{
  va_list ap;
  char   *s = NULL;
  int     r;
  va_start(ap, format);
  r = vasprintf(&s, format, ap);
  va_end(ap);
  if (r < 0)
    return -1;
  r = pa_proplist_sets(p, key, s);
  free(s);
  return r;
}

EXPORT int pa_proplist_get(const pa_proplist *p, const char *key, const void **data, size_t *nbytes)
{
  prop_t **q;
  if (p == NULL || key == NULL || (q = find(p, key)) == NULL)
    return -1;
  *data = (*q)->value;
  *nbytes = (*q)->nbytes;
  return 0;
}

EXPORT const char *pa_proplist_gets(const pa_proplist *p, const char *key)
{
  prop_t **q;
  if (p == NULL || key == NULL || (q = find(p, key)) == NULL)
    return NULL;
  if ((*q)->nbytes == 0 || ((char *)(*q)->value)[(*q)->nbytes - 1] != 0)
    return NULL;
  return (*q)->value;
}

EXPORT int pa_proplist_unset(pa_proplist *p, const char *key)
{
  prop_t **q, *e;
  if (p == NULL || !pa_proplist_key_valid(key))
    return -1;
  if ((q = find(p, key)) == NULL)
    return -2;
  e = *q;
  *q = e->next;
  pa_xfree(e->key);
  pa_xfree(e->value);
  pa_xfree(e);
  return 0;
}

EXPORT int pa_proplist_unset_many(pa_proplist *p, const char *const keys[])
{
  int n = 0;
  for (; *keys != NULL; keys++)
    if (pa_proplist_unset(p, *keys) == 0)
      n++;
  return n;
}

EXPORT void pa_proplist_clear(pa_proplist *p)
{
  while (p != NULL && p->first != NULL)
    pa_proplist_unset(p, p->first->key);
}

EXPORT void pa_proplist_free(pa_proplist *p)
{
  if (p == NULL)
    return;
  pa_proplist_clear(p);
  pa_xfree(p);
}

EXPORT int pa_proplist_contains(const pa_proplist *p, const char *key)
{
  return p != NULL && key != NULL && find(p, key) != NULL;
}

EXPORT unsigned pa_proplist_size(const pa_proplist *p)
{
  unsigned n = 0;
  for (prop_t *e = p ? p->first : NULL; e != NULL; e = e->next)
    n++;
  return n;
}

EXPORT int pa_proplist_isempty(const pa_proplist *p)
{
  return p == NULL || p->first == NULL;
}

EXPORT const char *pa_proplist_iterate(const pa_proplist *p, void **state)
{
  prop_t *e;
  if (p == NULL || state == NULL)
    return NULL;
  e = *state == NULL ? p->first : ((prop_t *)*state)->next;
  *state = e;
  return e != NULL ? e->key : NULL;
}

EXPORT void pa_proplist_update(pa_proplist *p, pa_update_mode_t mode, const pa_proplist *other)
{
  if (p == NULL || other == NULL)
    return;
  if (mode == PA_UPDATE_SET)
    pa_proplist_clear(p);
  for (prop_t *e = other->first; e != NULL; e = e->next)
    if (mode != PA_UPDATE_MERGE || !pa_proplist_contains(p, e->key))
      pa_proplist_set(p, e->key, e->value, e->nbytes);
}

EXPORT pa_proplist *pa_proplist_copy(const pa_proplist *p)
{
  pa_proplist *c = pa_proplist_new();
  pa_proplist_update(c, PA_UPDATE_REPLACE, p);
  return c;
}

EXPORT int pa_proplist_equal(const pa_proplist *a, const pa_proplist *b)
{
  if (pa_proplist_size(a) != pa_proplist_size(b))
    return 0;
  for (prop_t *e = a ? a->first : NULL; e != NULL; e = e->next) {
    const void *d;
    size_t n;
    if (pa_proplist_get(b, e->key, &d, &n) != 0 || n != e->nbytes || memcmp(d, e->value, n) != 0)
      return 0;
  }
  return 1;
}

EXPORT char *pa_proplist_to_string_sep(const pa_proplist *p, const char *sep)
{
  size_t cap = 64, len = 0;
  char *out = pa_xmalloc(cap);
  out[0] = 0;
  for (prop_t *e = p ? p->first : NULL; e != NULL; e = e->next) {
    const char *v = pa_proplist_gets(p, e->key);
    size_t need = strlen(e->key) + (v ? strlen(v) * 2 : e->nbytes * 2) + strlen(sep) + 16;
    if (len + need >= cap) {
      cap = (len + need) * 2;
      out = pa_xrealloc(out, cap);
    }
    if (len)
      len += (size_t)sprintf(out + len, "%s", sep);
    if (v != NULL) {
      len += (size_t)sprintf(out + len, "%s = \"", e->key);
      for (const char *c = v; *c; c++) {
        if (*c == '"' || *c == '\\')
          out[len++] = '\\';
        out[len++] = *c;
      }
      out[len++] = '"';
      out[len] = 0;
    } else {
      len += (size_t)sprintf(out + len, "%s = hex:", e->key);
      for (size_t i = 0; i < e->nbytes; i++)
        len += (size_t)sprintf(out + len, "%02x", ((unsigned char *)e->value)[i]);
    }
  }
  return out;
}

EXPORT char *pa_proplist_to_string(const pa_proplist *p)
{
  char *s = pa_proplist_to_string_sep(p, "\n"), *t;
  size_t n = strlen(s);
  t = pa_xmalloc(n + 2);
  memcpy(t, s, n);
  t[n] = n ? '\n' : 0;
  t[n + (n ? 1 : 0)] = 0;
  pa_xfree(s);
  return t;
}

/* key = "value" or key = 'value' or key = value, separated by spaces or
 * new lines (the inverse of pa_proplist_to_string for strings). */
EXPORT pa_proplist *pa_proplist_from_string(const char *str)
{
  pa_proplist *p = pa_proplist_new();
  const char  *s = str;
  if (s == NULL)
    return p;
  for (;;) {
    char key[260], *val;
    size_t k = 0, cap, n = 0;
    while (*s && (isspace((unsigned char)*s) || *s == ','))
      s++;
    if (*s == 0)
      break;
    while (*s && *s != '=' && !isspace((unsigned char)*s) && k < sizeof key - 1)
      key[k++] = *s++;
    key[k] = 0;
    while (isspace((unsigned char)*s))
      s++;
    if (*s != '=')
      goto bad;
    s++;
    while (isspace((unsigned char)*s))
      s++;
    cap = strlen(s) + 1;
    val = pa_xmalloc(cap);
    if (*s == '"' || *s == '\'') {
      char q = *s++;
      while (*s && *s != q) {
        if (*s == '\\' && s[1])
          s++;
        val[n++] = *s++;
      }
      if (*s != q) {
        pa_xfree(val);
        goto bad;
      }
      s++;
    } else {
      while (*s && !isspace((unsigned char)*s))
        val[n++] = *s++;
    }
    val[n] = 0;
    pa_proplist_sets(p, key, val);
    pa_xfree(val);
  }
  return p;
bad:
  pa_proplist_free(p);
  return NULL;
}

/* --- format descriptions: an encoding and properties, PCM's as JSON values --- */

static const char *const encoding_names[PA_ENCODING_MAX] = {
  "any", "pcm", "ac3-iec61937", "eac3-iec61937", "mpeg-iec61937", "dts-iec61937",
  "mpeg2-aac-iec61937", "truehd-iec61937", "dtshd-iec61937"
};

EXPORT const char *pa_encoding_to_string(pa_encoding_t e)
{
  return e >= 0 && e < PA_ENCODING_MAX ? encoding_names[e] : NULL;
}

EXPORT pa_encoding_t pa_encoding_from_string(const char *encoding)
{
  for (int i = 0; encoding != NULL && i < PA_ENCODING_MAX; i++)
    if (strcmp(encoding, encoding_names[i]) == 0)
      return (pa_encoding_t)i;
  return PA_ENCODING_INVALID;
}

EXPORT pa_format_info *pa_format_info_new(void)
{
  pa_format_info *f = pa_xmalloc0(sizeof *f);
  f->encoding = PA_ENCODING_INVALID;
  f->plist = pa_proplist_new();
  return f;
}

EXPORT pa_format_info *pa_format_info_copy(const pa_format_info *src)
{
  pa_format_info *f = pa_xmalloc0(sizeof *f);
  f->encoding = src->encoding;
  f->plist = src->plist != NULL ? pa_proplist_copy(src->plist) : pa_proplist_new();
  return f;
}

EXPORT void pa_format_info_free(pa_format_info *f)
{
  if (f == NULL)
    return;
  pa_proplist_free(f->plist);
  pa_xfree(f);
}

EXPORT void pa_format_info_free_string_array(char **values, int n_values)
{
  for (int i = 0; values != NULL && i < n_values; i++)
    pa_xfree(values[i]);
  pa_xfree(values);
}

EXPORT int pa_format_info_valid(const pa_format_info *f)
{
  return f != NULL && f->encoding >= 0 && f->encoding < PA_ENCODING_MAX && f->plist != NULL;
}

EXPORT int pa_format_info_is_pcm(const pa_format_info *f)
{
  return f->encoding == PA_ENCODING_PCM;
}

EXPORT pa_prop_type_t pa_format_info_get_prop_type(const pa_format_info *f, const char *key)
{
  const char *v = pa_proplist_gets(f->plist, key);
  if (v == NULL)
    return PA_PROP_TYPE_INVALID;
  while (isspace((unsigned char)*v))
    v++;
  if (*v == '"')
    return PA_PROP_TYPE_STRING;
  if (*v == '{')
    return PA_PROP_TYPE_INT_RANGE;
  if (*v == '[')
    return strchr(v, '"') != NULL ? PA_PROP_TYPE_STRING_ARRAY : PA_PROP_TYPE_INT_ARRAY;
  if (*v == '-' || isdigit((unsigned char)*v))
    return PA_PROP_TYPE_INT;
  return PA_PROP_TYPE_INVALID;
}

EXPORT int pa_format_info_get_prop_int(const pa_format_info *f, const char *key, int *v)
{
  const char *s = pa_proplist_gets(f->plist, key);
  char *e;
  long n;
  if (s == NULL || pa_format_info_get_prop_type(f, key) != PA_PROP_TYPE_INT)
    return -PA_ERR_NOENTITY;
  n = strtol(s, &e, 10);
  *v = (int)n;
  return 0;
}

EXPORT int pa_format_info_get_prop_int_range(const pa_format_info *f, const char *key, int *min, int *max)
{
  const char *s = pa_proplist_gets(f->plist, key), *a, *b;
  if (s == NULL || pa_format_info_get_prop_type(f, key) != PA_PROP_TYPE_INT_RANGE)
    return -PA_ERR_NOENTITY;
  a = strstr(s, "\"min\"");
  b = strstr(s, "\"max\"");
  if (a == NULL || b == NULL)
    return -PA_ERR_INVALID;
  *min = (int)strtol(strchr(a, ':') + 1, NULL, 10);
  *max = (int)strtol(strchr(b, ':') + 1, NULL, 10);
  return 0;
}

EXPORT int pa_format_info_get_prop_int_array(const pa_format_info *f, const char *key, int **values, int *n_values)
{
  const char *s = pa_proplist_gets(f->plist, key);
  int n = 0, cap = 8;
  if (s == NULL || pa_format_info_get_prop_type(f, key) != PA_PROP_TYPE_INT_ARRAY)
    return -PA_ERR_NOENTITY;
  *values = pa_xmalloc(sizeof(int) * (size_t)cap);
  s = strchr(s, '[') + 1;
  for (;;) {
    char *e;
    long v;
    while (isspace((unsigned char)*s) || *s == ',')
      s++;
    if (*s == ']' || *s == 0)
      break;
    v = strtol(s, &e, 10);
    if (e == s)
      break;
    if (n == cap)
      *values = pa_xrealloc(*values, sizeof(int) * (size_t)(cap *= 2));
    (*values)[n++] = (int)v;
    s = e;
  }
  *n_values = n;
  return 0;
}

static char *json_string(const char **sp)
{
  const char *s = *sp;
  size_t n = 0;
  char *out;
  if (*s != '"')
    return NULL;
  s++;
  out = pa_xmalloc(strlen(s) + 1);
  while (*s && *s != '"') {
    if (*s == '\\' && s[1])
      s++;
    out[n++] = *s++;
  }
  out[n] = 0;
  if (*s == '"')
    s++;
  *sp = s;
  return out;
}

EXPORT int pa_format_info_get_prop_string(const pa_format_info *f, const char *key, char **v)
{
  const char *s = pa_proplist_gets(f->plist, key);
  if (s == NULL || pa_format_info_get_prop_type(f, key) != PA_PROP_TYPE_STRING)
    return -PA_ERR_NOENTITY;
  while (isspace((unsigned char)*s))
    s++;
  *v = json_string(&s);
  return *v != NULL ? 0 : -PA_ERR_INVALID;
}

EXPORT int pa_format_info_get_prop_string_array(const pa_format_info *f, const char *key, char ***values, int *n_values)
{
  const char *s = pa_proplist_gets(f->plist, key);
  int n = 0, cap = 8;
  if (s == NULL || pa_format_info_get_prop_type(f, key) != PA_PROP_TYPE_STRING_ARRAY)
    return -PA_ERR_NOENTITY;
  *values = pa_xmalloc(sizeof(char *) * (size_t)cap);
  s = strchr(s, '[') + 1;
  for (;;) {
    char *v;
    while (isspace((unsigned char)*s) || *s == ',')
      s++;
    if ((v = json_string(&s)) == NULL)
      break;
    if (n == cap)
      *values = pa_xrealloc(*values, sizeof(char *) * (size_t)(cap *= 2));
    (*values)[n++] = v;
  }
  *n_values = n;
  return 0;
}

EXPORT void pa_format_info_set_prop_int(pa_format_info *f, const char *key, int value)
{
  pa_proplist_setf(f->plist, key, "%d", value);
}

EXPORT void pa_format_info_set_prop_int_array(pa_format_info *f, const char *key, const int *values, int n_values)
{
  char *s = pa_xmalloc((size_t)n_values * 14 + 4);
  size_t l = 0;
  l += (size_t)sprintf(s, "[ ");
  for (int i = 0; i < n_values; i++)
    l += (size_t)sprintf(s + l, "%s%d", i ? ", " : "", values[i]);
  sprintf(s + l, " ]");
  pa_proplist_sets(f->plist, key, s);
  pa_xfree(s);
}

EXPORT void pa_format_info_set_prop_int_range(pa_format_info *f, const char *key, int min, int max)
{
  pa_proplist_setf(f->plist, key, "{ \"min\": %d, \"max\": %d }", min, max);
}

EXPORT void pa_format_info_set_prop_string(pa_format_info *f, const char *key, const char *value)
{
  pa_proplist_setf(f->plist, key, "\"%s\"", value);
}

EXPORT void pa_format_info_set_prop_string_array(pa_format_info *f, const char *key, const char **values, int n_values)
{
  size_t cap = 8, l = 0;
  char *s;
  for (int i = 0; i < n_values; i++)
    cap += strlen(values[i]) + 4;
  s = pa_xmalloc(cap);
  l += (size_t)sprintf(s, "[ ");
  for (int i = 0; i < n_values; i++)
    l += (size_t)sprintf(s + l, "%s\"%s\"", i ? ", " : "", values[i]);
  sprintf(s + l, " ]");
  pa_proplist_sets(f->plist, key, s);
  pa_xfree(s);
}

EXPORT void pa_format_info_set_sample_format(pa_format_info *f, pa_sample_format_t sf)
{
  pa_format_info_set_prop_string(f, "format.sample_format", pa_sample_format_to_string(sf));
}

EXPORT void pa_format_info_set_rate(pa_format_info *f, int rate)
{
  pa_format_info_set_prop_int(f, "format.rate", rate);
}

EXPORT void pa_format_info_set_channels(pa_format_info *f, int channels)
{
  pa_format_info_set_prop_int(f, "format.channels", channels);
}

EXPORT void pa_format_info_set_channel_map(pa_format_info *f, const pa_channel_map *map)
{
  char s[512];
  pa_format_info_set_prop_string(f, "format.channel_map", pa_channel_map_snprint(s, sizeof s, map));
}

EXPORT int pa_format_info_get_sample_format(const pa_format_info *f, pa_sample_format_t *sf)
{
  char *s;
  pa_sample_format_t r;
  if (pa_format_info_get_prop_string(f, "format.sample_format", &s) != 0)
    return -PA_ERR_NOENTITY;
  r = pa_parse_sample_format(s);
  pa_xfree(s);
  if (r == PA_SAMPLE_INVALID)
    return -PA_ERR_INVALID;
  *sf = r;
  return 0;
}

EXPORT int pa_format_info_get_rate(const pa_format_info *f, uint32_t *rate)
{
  int r;
  if (pa_format_info_get_prop_int(f, "format.rate", &r) != 0 || !pa_sample_rate_valid((uint32_t)r))
    return -PA_ERR_INVALID;
  *rate = (uint32_t)r;
  return 0;
}

EXPORT int pa_format_info_get_channels(const pa_format_info *f, uint8_t *channels)
{
  int c;
  if (pa_format_info_get_prop_int(f, "format.channels", &c) != 0 || !pa_channels_valid((uint8_t)c))
    return -PA_ERR_INVALID;
  *channels = (uint8_t)c;
  return 0;
}

EXPORT int pa_format_info_get_channel_map(const pa_format_info *f, pa_channel_map *map)
{
  char *s;
  int r;
  if (pa_format_info_get_prop_string(f, "format.channel_map", &s) != 0)
    return -PA_ERR_NOENTITY;
  r = pa_channel_map_parse(map, s) != NULL ? 0 : -PA_ERR_INVALID;
  pa_xfree(s);
  return r;
}

EXPORT pa_format_info *pa_format_info_from_sample_spec(const pa_sample_spec *ss, const pa_channel_map *map)
{
  pa_format_info *f = pa_format_info_new();
  f->encoding = PA_ENCODING_PCM;
  pa_format_info_set_sample_format(f, ss->format);
  pa_format_info_set_rate(f, (int)ss->rate);
  pa_format_info_set_channels(f, ss->channels);
  if (map != NULL && pa_channel_map_valid(map))
    pa_format_info_set_channel_map(f, map);
  return f;
}

EXPORT int pa_format_info_to_sample_spec(const pa_format_info *f, pa_sample_spec *ss, pa_channel_map *map)
{
  if (!pa_format_info_is_pcm(f))
    return -PA_ERR_NOTSUPPORTED;
  if (pa_format_info_get_sample_format(f, &ss->format) != 0 ||
      pa_format_info_get_rate(f, &ss->rate) != 0 || pa_format_info_get_channels(f, &ss->channels) != 0)
    return -PA_ERR_INVALID;
  if (map != NULL) {
    pa_channel_map_init(map);
    if (pa_format_info_get_channel_map(f, map) != 0)
      pa_channel_map_init_auto(map, ss->channels, PA_CHANNEL_MAP_AIFF);
  }
  return 0;
}

EXPORT int pa_format_info_is_compatible(const pa_format_info *first, const pa_format_info *second)
{
  void *state = NULL;
  const char *key;
  if (first->encoding != second->encoding)
    return 0;
  while ((key = pa_proplist_iterate(first->plist, &state)) != NULL) {
    const char *a = pa_proplist_gets(first->plist, key), *b = pa_proplist_gets(second->plist, key);
    if (b != NULL && a != NULL && strcmp(a, b) != 0 &&
        pa_format_info_get_prop_type(second, key) != PA_PROP_TYPE_INT_RANGE &&
        pa_format_info_get_prop_type(second, key) != PA_PROP_TYPE_INT_ARRAY &&
        pa_format_info_get_prop_type(second, key) != PA_PROP_TYPE_STRING_ARRAY)
      return 0;
  }
  return 1;
}

EXPORT char *pa_format_info_snprint(char *s, size_t l, const pa_format_info *f)
{
  char *p;
  if (!pa_format_info_valid(f)) {
    snprintf(s, l, "(invalid)");
    return s;
  }
  p = pa_proplist_to_string_sep(f->plist, "  ");
  snprintf(s, l, "%s%s%s", pa_encoding_to_string(f->encoding), p[0] ? ", " : "", p);
  pa_xfree(p);
  return s;
}

EXPORT pa_format_info *pa_format_info_from_string(const char *str)
{
  pa_format_info *f;
  const char *comma;
  char *enc;
  if (str == NULL)
    return NULL;
  comma = strchr(str, ',');
  enc = comma ? pa_xstrndup(str, (size_t)(comma - str)) : pa_xstrdup(str);
  f = pa_format_info_new();
  f->encoding = pa_encoding_from_string(enc);
  pa_xfree(enc);
  if (f->encoding == PA_ENCODING_INVALID) {
    pa_format_info_free(f);
    return NULL;
  }
  if (comma != NULL) {
    pa_proplist *p = pa_proplist_from_string(comma + 1);
    if (p == NULL) {
      pa_format_info_free(f);
      return NULL;
    }
    pa_proplist_free(f->plist);
    f->plist = p;
  }
  return f;
}
