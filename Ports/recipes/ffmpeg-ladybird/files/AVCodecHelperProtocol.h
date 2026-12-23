/*
 * Copyright (c) 2026, the RiscOS-64 developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

// RISC OS 8: what the engine and ladybird-avcodec say to each other. ladybird-avcodec is the only program that links
// FFmpeg (as !Unix's shared libraries, LGPL); the engine is static and has none of FFmpeg's code, only its headers'
// numbers. Each decoder session and each resampler is one ladybird-avcodec process on one stream socket (fd 3 in the
// helper). Requests and replies are these structs, both ends AArch64, with their variable parts after them.
// Plain C: the helper is built without AK.

#pragma once

#include <stdint.h>

#define AVCH_PROTOCOL_VERSION 3
// /usr is !Boot.Resources.!Unix (UnixFS$/usr).
#define AVCH_HELPER_PATH "/usr/libexec/ladybird-avcodec"
#define AVCH_HELPER_FD 3
#define AVCH_MAX_CHANNELS 32

enum {
    AVCH_HELLO = 1,
    AVCH_DECODER_CREATE = 2,
    AVCH_DECODER_SEND_PACKET = 3,
    AVCH_DECODER_SEND_END_OF_STREAM = 4,
    AVCH_DECODER_RECEIVE_FRAME = 5,
    AVCH_DECODER_FLUSH = 6,
    // The frame buffer: memory (a memfd) both ends map, sent with SCM_RIGHTS on this request's header; its payload is
    // the uint64_t size. Frames are written there, so only their description crosses the socket.
    AVCH_DECODER_SET_FRAME_BUFFER = 7,
    // After AVCH_STATUS_NEEDS_FRAME_BUFFER and a bigger buffer: the frame that did not fit, written there.
    AVCH_DECODER_COPY_FRAME = 8,
    // Version 3: the header carries a socket (SCM_RIGHTS); the helper serves it on a thread of its own as if it were a
    // helper of its own (any op but HELLO), until it closes. One helper per engine process, one channel per session.
    AVCH_OPEN_CHANNEL = 9,
    AVCH_RESAMPLER_INIT = 20,
    AVCH_RESAMPLER_GET_DELAY = 21,
    AVCH_RESAMPLER_CONVERT = 22,
};

// Statuses that are not FFmpeg's AVERROR codes.
enum {
    AVCH_STATUS_DECODER_NOT_FOUND = -0x41564301,
    AVCH_STATUS_CONTEXT_ALLOCATION_FAILED = -0x41564302,
    AVCH_STATUS_CODEC_OPEN_FAILED = -0x41564303,
    AVCH_STATUS_OUT_OF_MEMORY = -0x41564304,
    AVCH_STATUS_EXTRADATA_FAILED = -0x41564305,
    AVCH_STATUS_CHANNEL_LAYOUT_FAILED = -0x41564306,
    AVCH_STATUS_BAD_REQUEST = -0x41564307,
    // RECEIVE_FRAME has a frame of value64 bytes, more than the frame buffer holds.
    AVCH_STATUS_NEEDS_FRAME_BUFFER = -0x41564308,
};

struct avch_request {
    uint32_t op;
    uint32_t length;
};

struct avch_reply {
    int32_t status;
    int32_t value;
    int64_t value64;
    uint32_t length;
    uint32_t reserved;
};

// AVChannelLayout without its pointer: a native order's mask, or a custom order's channel ids.
struct avch_channel_layout {
    int32_t order;
    int32_t channel_count;
    uint64_t mask;
    int32_t ids[AVCH_MAX_CHANNELS];
};

// HELLO's reply: value is the protocol version, value64 libavcodec's version; then int32_t AVCodecIDs that have a
// decoder.

struct avch_decoder_create {
    int32_t codec_id;
    int32_t media_type;
    uint32_t thread_count;
    uint8_t decodes_with_low_delay;
    uint8_t limits_pixel_count;
    uint8_t sets_sample_rate;
    uint8_t sets_channel_layout;
    int64_t max_pixel_count;
    uint32_t sample_rate;
    uint32_t extradata_size;
    struct avch_channel_layout channel_layout;
    // The extradata follows.
};

struct avch_packet {
    int64_t presentation_timestamp;
    int64_t decode_timestamp;
    uint32_t has_decode_timestamp;
    uint32_t data_size;
    uint32_t new_extradata_size;
    uint32_t reserved;
    // The data, then the new extradata, follow.
};

// RECEIVE_FRAME's (and COPY_FRAME's) reply when it has a frame. The planes are in the frame buffer from its start, back
// to back, each plane_sizes[n] bytes (audio: plane_count planes of plane_sizes[0] bytes).
struct avch_frame {
    int32_t is_audio;
    int32_t format;
    int32_t width;
    int32_t height;
    int64_t presentation_timestamp;
    int32_t line_sizes[4];
    uint32_t plane_sizes[4];
    int32_t color_primaries;
    int32_t color_trc;
    int32_t colorspace;
    int32_t color_range;
    int32_t frame_count;
    int32_t planar_format;
    int32_t is_planar;
    int32_t plane_count;
    int64_t sample_rate;
    struct avch_channel_layout channel_layout;
};

struct avch_resampler_init {
    struct avch_channel_layout output_layout;
    int32_t output_sample_rate;
    int32_t input_sample_rate;
    struct avch_channel_layout input_layout;
};

// CONVERT: float planes in and out. The input's planes follow (none when there is no input, to drain it); the
// reply's status is the frames converted, and the output's planes of that many frames follow it.
struct avch_resampler_convert {
    int32_t output_frame_capacity;
    int32_t input_frame_count;
    int32_t input_channel_count;
    int32_t has_input;
};
