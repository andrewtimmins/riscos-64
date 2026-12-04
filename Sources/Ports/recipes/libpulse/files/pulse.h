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

/* RiscOS-64's libpulse: the PulseAudio client interface implemented on
 * SoundStream, with no server (Doc.Plans.LinuxBinaries 6.2).  This header
 * is ours: the types, values and structure layouts a program compiled
 * against PulseAudio passes across the interface (interface facts from
 * the published API documentation), written here, not PulseAudio's.
 * Only what the library itself needs; it is not installed for programs. */

#ifndef RISCOS64_PULSE_H
#define RISCOS64_PULSE_H

#include <stddef.h>
#include <stdint.h>
#include <sys/time.h>

#define EXPORT __attribute__((visibility("default")))

typedef uint64_t pa_usec_t;
typedef uint32_t pa_volume_t;

#define PA_CHANNELS_MAX     32u
#define PA_RATE_MAX         (48000u * 8u)
#define PA_INVALID_INDEX    ((uint32_t)-1)
#define PA_USEC_PER_SEC     ((pa_usec_t)1000000)
#define PA_USEC_PER_MSEC    ((pa_usec_t)1000)
#define PA_NSEC_PER_USEC    ((uint64_t)1000)
#define PA_USEC_INVALID     ((pa_usec_t)-1)
#define PA_VOLUME_MUTED     ((pa_volume_t)0)
#define PA_VOLUME_NORM      ((pa_volume_t)0x10000u)
#define PA_VOLUME_MAX       ((pa_volume_t)(UINT32_MAX / 2))
#define PA_VOLUME_INVALID   ((pa_volume_t)UINT32_MAX)
#define PA_TIMEVAL_RTCLOCK  (1L << 30)        /* in tv_usec: the time is the monotonic clock's */

typedef enum {
  PA_SAMPLE_U8, PA_SAMPLE_ALAW, PA_SAMPLE_ULAW, PA_SAMPLE_S16LE, PA_SAMPLE_S16BE,
  PA_SAMPLE_FLOAT32LE, PA_SAMPLE_FLOAT32BE, PA_SAMPLE_S32LE, PA_SAMPLE_S32BE,
  PA_SAMPLE_S24LE, PA_SAMPLE_S24BE, PA_SAMPLE_S24_32LE, PA_SAMPLE_S24_32BE,
  PA_SAMPLE_MAX, PA_SAMPLE_INVALID = -1
} pa_sample_format_t;

typedef struct pa_sample_spec {
  pa_sample_format_t format;
  uint32_t           rate;
  uint8_t            channels;
} pa_sample_spec;

typedef enum {
  PA_CHANNEL_POSITION_INVALID = -1,
  PA_CHANNEL_POSITION_MONO = 0,
  PA_CHANNEL_POSITION_FRONT_LEFT, PA_CHANNEL_POSITION_FRONT_RIGHT, PA_CHANNEL_POSITION_FRONT_CENTER,
  PA_CHANNEL_POSITION_REAR_CENTER, PA_CHANNEL_POSITION_REAR_LEFT, PA_CHANNEL_POSITION_REAR_RIGHT,
  PA_CHANNEL_POSITION_LFE, PA_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER,
  PA_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER, PA_CHANNEL_POSITION_SIDE_LEFT,
  PA_CHANNEL_POSITION_SIDE_RIGHT,
  PA_CHANNEL_POSITION_AUX0,                                   /* AUX0..AUX31: 12..43 */
  PA_CHANNEL_POSITION_TOP_CENTER = 44,
  PA_CHANNEL_POSITION_TOP_FRONT_LEFT, PA_CHANNEL_POSITION_TOP_FRONT_RIGHT,
  PA_CHANNEL_POSITION_TOP_FRONT_CENTER, PA_CHANNEL_POSITION_TOP_REAR_LEFT,
  PA_CHANNEL_POSITION_TOP_REAR_RIGHT, PA_CHANNEL_POSITION_TOP_REAR_CENTER,
  PA_CHANNEL_POSITION_MAX
} pa_channel_position_t;

typedef uint64_t pa_channel_position_mask_t;

typedef enum {
  PA_CHANNEL_MAP_AIFF, PA_CHANNEL_MAP_ALSA, PA_CHANNEL_MAP_AUX, PA_CHANNEL_MAP_WAVEEX,
  PA_CHANNEL_MAP_OSS, PA_CHANNEL_MAP_DEF_MAX
} pa_channel_map_def_t;

typedef struct pa_channel_map {
  uint8_t               channels;
  pa_channel_position_t map[PA_CHANNELS_MAX];
} pa_channel_map;

typedef struct pa_cvolume {
  uint8_t     channels;
  pa_volume_t values[PA_CHANNELS_MAX];
} pa_cvolume;

typedef struct pa_buffer_attr {
  uint32_t maxlength, tlength, prebuf, minreq, fragsize;
} pa_buffer_attr;

typedef struct pa_timing_info {
  struct timeval timestamp;
  int            synchronized_clocks;
  pa_usec_t      sink_usec;
  pa_usec_t      source_usec;
  pa_usec_t      transport_usec;
  int            playing;
  int            write_index_corrupt;
  int64_t        write_index;
  int            read_index_corrupt;
  int64_t        read_index;
  pa_usec_t      configured_sink_usec;
  pa_usec_t      configured_source_usec;
  int64_t        since_underrun;
} pa_timing_info;

typedef struct pa_spawn_api {
  void (*prefork)(void);
  void (*postfork)(void);
  void (*atfork)(void);
} pa_spawn_api;

enum {
  PA_OK, PA_ERR_ACCESS, PA_ERR_COMMAND, PA_ERR_INVALID, PA_ERR_EXIST, PA_ERR_NOENTITY,
  PA_ERR_CONNECTIONREFUSED, PA_ERR_PROTOCOL, PA_ERR_TIMEOUT, PA_ERR_AUTHKEY, PA_ERR_INTERNAL,
  PA_ERR_CONNECTIONTERMINATED, PA_ERR_KILLED, PA_ERR_INVALIDSERVER, PA_ERR_MODINITFAILED,
  PA_ERR_BADSTATE, PA_ERR_NODATA, PA_ERR_VERSION, PA_ERR_TOOLARGE, PA_ERR_NOTSUPPORTED,
  PA_ERR_UNKNOWN, PA_ERR_NOEXTENSION, PA_ERR_OBSOLETE, PA_ERR_NOTIMPLEMENTED, PA_ERR_FORKED,
  PA_ERR_IO, PA_ERR_BUSY, PA_ERR_MAX
};

typedef enum {
  PA_CONTEXT_UNCONNECTED, PA_CONTEXT_CONNECTING, PA_CONTEXT_AUTHORIZING,
  PA_CONTEXT_SETTING_NAME, PA_CONTEXT_READY, PA_CONTEXT_FAILED, PA_CONTEXT_TERMINATED
} pa_context_state_t;

typedef enum {
  PA_STREAM_UNCONNECTED, PA_STREAM_CREATING, PA_STREAM_READY, PA_STREAM_FAILED,
  PA_STREAM_TERMINATED
} pa_stream_state_t;

typedef enum { PA_OPERATION_RUNNING, PA_OPERATION_DONE, PA_OPERATION_CANCELLED } pa_operation_state_t;

typedef enum {
  PA_STREAM_NODIRECTION, PA_STREAM_PLAYBACK, PA_STREAM_RECORD, PA_STREAM_UPLOAD
} pa_stream_direction_t;

typedef enum {
  PA_SEEK_RELATIVE, PA_SEEK_ABSOLUTE, PA_SEEK_RELATIVE_ON_READ, PA_SEEK_RELATIVE_END
} pa_seek_mode_t;

#define PA_STREAM_START_CORKED       0x0001u
#define PA_STREAM_AUTO_TIMING_UPDATE 0x0008u
#define PA_STREAM_ADJUST_LATENCY     0x2000u
#define PA_STREAM_START_MUTED        0x1000u

typedef enum {
  PA_SUBSCRIPTION_EVENT_SINK = 0, PA_SUBSCRIPTION_EVENT_SOURCE = 1,
  PA_SUBSCRIPTION_EVENT_SINK_INPUT = 2, PA_SUBSCRIPTION_EVENT_SOURCE_OUTPUT = 3,
  PA_SUBSCRIPTION_EVENT_SERVER = 7,
  PA_SUBSCRIPTION_EVENT_NEW = 0, PA_SUBSCRIPTION_EVENT_CHANGE = 0x10,
  PA_SUBSCRIPTION_EVENT_REMOVE = 0x20
} pa_subscription_event_type_t;

#define PA_SUBSCRIPTION_MASK_SINK       0x0001u
#define PA_SUBSCRIPTION_MASK_SINK_INPUT 0x0004u
#define PA_SUBSCRIPTION_MASK_SOURCE_OUTPUT 0x0008u
#define PA_SUBSCRIPTION_MASK_SERVER     0x0080u

typedef enum { PA_UPDATE_SET, PA_UPDATE_MERGE, PA_UPDATE_REPLACE } pa_update_mode_t;

typedef enum {
  PA_ENCODING_ANY, PA_ENCODING_PCM, PA_ENCODING_AC3_IEC61937, PA_ENCODING_EAC3_IEC61937,
  PA_ENCODING_MPEG_IEC61937, PA_ENCODING_DTS_IEC61937, PA_ENCODING_MPEG2_AAC_IEC61937,
  PA_ENCODING_TRUEHD_IEC61937, PA_ENCODING_DTSHD_IEC61937, PA_ENCODING_MAX,
  PA_ENCODING_INVALID = -1
} pa_encoding_t;

typedef enum {
  PA_PROP_TYPE_INT, PA_PROP_TYPE_INT_RANGE, PA_PROP_TYPE_INT_ARRAY, PA_PROP_TYPE_STRING,
  PA_PROP_TYPE_STRING_ARRAY, PA_PROP_TYPE_INVALID = -1
} pa_prop_type_t;

typedef struct pa_proplist pa_proplist;

typedef struct pa_format_info {
  pa_encoding_t encoding;
  pa_proplist  *plist;
} pa_format_info;

/* --- the main loop interface ---------------------------------------------------- */

typedef struct pa_mainloop_api pa_mainloop_api;
typedef struct pa_io_event     pa_io_event;
typedef struct pa_time_event   pa_time_event;
typedef struct pa_defer_event  pa_defer_event;

typedef enum {
  PA_IO_EVENT_NULL = 0, PA_IO_EVENT_INPUT = 1, PA_IO_EVENT_OUTPUT = 2, PA_IO_EVENT_HANGUP = 4,
  PA_IO_EVENT_ERROR = 8
} pa_io_event_flags_t;

typedef void (*pa_io_event_cb_t)(pa_mainloop_api *a, pa_io_event *e, int fd,
                                 pa_io_event_flags_t events, void *userdata);
typedef void (*pa_io_event_destroy_cb_t)(pa_mainloop_api *a, pa_io_event *e, void *userdata);
typedef void (*pa_time_event_cb_t)(pa_mainloop_api *a, pa_time_event *e, const struct timeval *tv,
                                   void *userdata);
typedef void (*pa_time_event_destroy_cb_t)(pa_mainloop_api *a, pa_time_event *e, void *userdata);
typedef void (*pa_defer_event_cb_t)(pa_mainloop_api *a, pa_defer_event *e, void *userdata);
typedef void (*pa_defer_event_destroy_cb_t)(pa_mainloop_api *a, pa_defer_event *e, void *userdata);

struct pa_mainloop_api {
  void *userdata;
  pa_io_event *(*io_new)(pa_mainloop_api *a, int fd, pa_io_event_flags_t events,
                         pa_io_event_cb_t cb, void *userdata);
  void (*io_enable)(pa_io_event *e, pa_io_event_flags_t events);
  void (*io_free)(pa_io_event *e);
  void (*io_set_destroy)(pa_io_event *e, pa_io_event_destroy_cb_t cb);
  pa_time_event *(*time_new)(pa_mainloop_api *a, const struct timeval *tv, pa_time_event_cb_t cb,
                             void *userdata);
  void (*time_restart)(pa_time_event *e, const struct timeval *tv);
  void (*time_free)(pa_time_event *e);
  void (*time_set_destroy)(pa_time_event *e, pa_time_event_destroy_cb_t cb);
  pa_defer_event *(*defer_new)(pa_mainloop_api *a, pa_defer_event_cb_t cb, void *userdata);
  void (*defer_enable)(pa_defer_event *e, int b);
  void (*defer_free)(pa_defer_event *e);
  void (*defer_set_destroy)(pa_defer_event *e, pa_defer_event_destroy_cb_t cb);
  void (*quit)(pa_mainloop_api *a, int retval);
};

/* --- context and stream (opaque to programs) ------------------------------------ */

typedef struct pa_context   pa_context;
typedef struct pa_stream    pa_stream;
typedef struct pa_operation pa_operation;

typedef void (*pa_free_cb_t)(void *p);
typedef void (*pa_context_notify_cb_t)(pa_context *c, void *userdata);
typedef void (*pa_context_success_cb_t)(pa_context *c, int success, void *userdata);
typedef void (*pa_context_index_cb_t)(pa_context *c, uint32_t idx, void *userdata);
typedef void (*pa_context_subscribe_cb_t)(pa_context *c, pa_subscription_event_type_t t,
                                          uint32_t idx, void *userdata);
typedef void (*pa_context_event_cb_t)(pa_context *c, const char *name, pa_proplist *p,
                                      void *userdata);
typedef void (*pa_operation_notify_cb_t)(pa_operation *o, void *userdata);
typedef void (*pa_stream_notify_cb_t)(pa_stream *s, void *userdata);
typedef void (*pa_stream_request_cb_t)(pa_stream *s, size_t nbytes, void *userdata);
typedef void (*pa_stream_success_cb_t)(pa_stream *s, int success, void *userdata);
typedef void (*pa_stream_event_cb_t)(pa_stream *s, const char *name, pa_proplist *pl,
                                     void *userdata);

/* --- introspection ------------------------------------------------------------- */

typedef struct pa_server_info {
  const char     *user_name;
  const char     *host_name;
  const char     *server_version;
  const char     *server_name;
  pa_sample_spec  sample_spec;
  const char     *default_sink_name;
  const char     *default_source_name;
  uint32_t        cookie;
  pa_channel_map  channel_map;
} pa_server_info;

typedef struct pa_sink_info {
  const char     *name;
  uint32_t        index;
  const char     *description;
  pa_sample_spec  sample_spec;
  pa_channel_map  channel_map;
  uint32_t        owner_module;
  pa_cvolume      volume;
  int             mute;
  uint32_t        monitor_source;
  const char     *monitor_source_name;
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
} pa_sink_info;

typedef struct pa_sink_input_info {
  uint32_t        index;
  const char     *name;
  uint32_t        owner_module;
  uint32_t        client;
  uint32_t        sink;
  pa_sample_spec  sample_spec;
  pa_channel_map  channel_map;
  pa_cvolume      volume;
  pa_usec_t       buffer_usec;
  pa_usec_t       sink_usec;
  const char     *resample_method;
  const char     *driver;
  int             mute;
  pa_proplist    *proplist;
  int             corked;
  int             has_volume;
  int             volume_writable;
  pa_format_info *format;
} pa_sink_input_info;

typedef struct pa_client_info {
  uint32_t     index;
  const char  *name;
  uint32_t     owner_module;
  const char  *driver;
  pa_proplist *proplist;
} pa_client_info;

typedef void (*pa_server_info_cb_t)(pa_context *c, const pa_server_info *i, void *userdata);
typedef void (*pa_sink_info_cb_t)(pa_context *c, const pa_sink_info *i, int eol, void *userdata);
typedef void (*pa_sink_input_info_cb_t)(pa_context *c, const pa_sink_input_info *i, int eol,
                                        void *userdata);
typedef void (*pa_client_info_cb_t)(pa_context *c, const pa_client_info *i, int eol,
                                    void *userdata);
/* Every other list (sources, cards, modules, samples, autoload, source
 * outputs) is empty here: its callback is only ever called with i NULL
 * and eol 1, so its structure is not needed. */
typedef void (*pa_list_cb_t)(pa_context *c, const void *i, int eol, void *userdata);

/* --- shared between the library's files ---------------------------------------- */

void       *pa_xmalloc(size_t n);
void       *pa_xmalloc0(size_t n);
void       *pa_xrealloc(void *p, size_t n);
char       *pa_xstrdup(const char *s);
void        pa_xfree(void *p);
pa_usec_t   pa_rtclock_now(void);
pa_proplist *pa_proplist_new(void);
pa_proplist *pa_proplist_copy(const pa_proplist *p);
void        pa_proplist_free(pa_proplist *p);
const char *pa_proplist_gets(const pa_proplist *p, const char *key);
int         pa_proplist_sets(pa_proplist *p, const char *key, const char *value);
void        pa_proplist_update(pa_proplist *p, pa_update_mode_t mode, const pa_proplist *other);
size_t      pa_frame_size(const pa_sample_spec *spec);
size_t      pa_sample_size(const pa_sample_spec *spec);
size_t      pa_sample_size_of_format(pa_sample_format_t f);
int         pa_sample_spec_valid(const pa_sample_spec *spec);
int         pa_channel_map_valid(const pa_channel_map *map);
pa_channel_map *pa_channel_map_init_auto(pa_channel_map *m, unsigned channels, pa_channel_map_def_t def);
pa_channel_map *pa_channel_map_init_stereo(pa_channel_map *m);
pa_channel_map *pa_channel_map_init_mono(pa_channel_map *m);
pa_cvolume *pa_cvolume_set(pa_cvolume *a, unsigned channels, pa_volume_t v);
int         pa_cvolume_valid(const pa_cvolume *v);
pa_volume_t pa_cvolume_max(const pa_cvolume *a);
double      pa_sw_volume_to_dB(pa_volume_t v);
pa_volume_t pa_sw_volume_from_dB(double f);
pa_format_info *pa_format_info_new(void);
pa_format_info *pa_format_info_from_sample_spec(const pa_sample_spec *ss, const pa_channel_map *map);
void        pa_format_info_free(pa_format_info *f);
char       *pa_get_binary_name(char *s, size_t l);
char       *pa_get_user_name(char *s, size_t l);
char       *pa_get_host_name(char *s, size_t l);

pa_context *pa_context_ref(pa_context *c);
void        pa_context_unref(pa_context *c);
pa_context_state_t pa_context_get_state(const pa_context *c);
pa_time_event *pa_context_rttime_new(const pa_context *c, pa_usec_t usec, pa_time_event_cb_t cb, void *userdata);
void        pa_context_rttime_restart(const pa_context *c, pa_time_event *e, pa_usec_t usec);
pa_stream  *pa_stream_ref(pa_stream *s);
void        pa_stream_unref(pa_stream *s);
pa_operation *pa_operation_ref(pa_operation *o);
void        pa_operation_unref(pa_operation *o);
void        pa_operation_cancel(pa_operation *o);
int         pa_proplist_unset_many(pa_proplist *p, const char *const keys[]);
struct timeval *pa_timeval_store(struct timeval *tv, pa_usec_t v);
struct timeval *pa_gettimeofday(struct timeval *tv);
double      pa_sw_volume_to_linear(pa_volume_t v);
int         pa_channel_map_compatible(const pa_channel_map *map, const pa_sample_spec *ss);
pa_channel_map *pa_channel_map_init_extend(pa_channel_map *m, unsigned channels, pa_channel_map_def_t def);
pa_usec_t   pa_bytes_to_usec(uint64_t length, const pa_sample_spec *spec);
size_t      pa_bytes_per_second(const pa_sample_spec *spec);
int         pa_format_info_is_pcm(const pa_format_info *f);
int         pa_format_info_to_sample_spec(const pa_format_info *f, pa_sample_spec *ss, pa_channel_map *map);
int         pa_format_info_get_sample_format(const pa_format_info *f, pa_sample_format_t *sf);
int         pa_format_info_get_rate(const pa_format_info *f, uint32_t *rate);
int         pa_format_info_get_channels(const pa_format_info *f, uint8_t *channels);
int         pa_format_info_get_channel_map(const pa_format_info *f, pa_channel_map *map);

/* riscos.c: the SWIs, and the library's own threads' hand-off to a main loop. */
int         pa__swi(long number, long r[8]);
uint32_t    pa__output_rate(void);                    /* SharedSound's, Hz; 0 if not playing */
int         pa__system_volume(pa_volume_t *v, int *mute);
int         pa__set_system_volume(pa_volume_t v, int mute, int set_volume, int set_mute);

/* context.c, for stream.c */
void         pa__context_set_error(pa_context *c, int error);
pa_mainloop_api *pa__context_api(pa_context *c);
pa_operation *pa__operation_new(pa_context *c, pa_stream *s, void *cb, void *userdata);
pa_operation *pa__stream_op(pa_context *c, pa_stream *s, void *cb, void *userdata, int error);
void         pa__operation_done(pa_operation *o);
int          pa__operation_running(pa_operation *o);
void        *pa__operation_callback(pa_operation *o, void **userdata);
void         pa__context_add_stream(pa_context *c, pa_stream *s);
void         pa__context_remove_stream(pa_context *c, pa_stream *s);
void         pa__context_wake(pa_context *c);   /* from any thread: run pending work in the loop */
pa_stream   *pa__context_streams(pa_context *c);
pa_stream   *pa__stream_next(pa_stream *s);
void         pa__stream_set_next(pa_stream *s, pa_stream *next);
void         pa__stream_dispatch(pa_stream *s); /* in the loop: deliver what the feeder asked */
void         pa__stream_context_gone(pa_stream *s);
int          pa__stream_sink_input_info(pa_stream *s, pa_sink_input_info *i);
uint32_t     pa__stream_index(pa_stream *s);
int          pa__stream_set_volume(pa_stream *s, const pa_cvolume *v, int mute, int set_volume, int set_mute);
const char  *pa__context_name(pa_context *c);
void         pa__context_notify_sink_input(pa_context *c, int what, uint32_t index);
void         pa__context_notify_source_output(pa_context *c, int what, uint32_t index);
long         pa__source_device(const char *name);

#endif
